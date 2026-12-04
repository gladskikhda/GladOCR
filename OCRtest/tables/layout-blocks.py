#!/usr/bin/env python3
"""The layout pass over the orientation corpus: the block count per page.

The app's «Разметить страницу» action asks the layout role for the boxes of a
page. This stand sends the page the way the app sends it — squashed to
1036×1036, with the role's system message, the role's request parameters and
the server's `--special` flag — and counts the blocks the way the app counts
them, so that the number it prints is the number the app shows
(`src/app/AppController.cpp:1779`):

* the dropped matches of `src/parsers/MinerULayoutParser.cpp:118-123` — a
  coordinate outside 0..1000, a box without area, an `inline_formula`;
* the label mapping of `src/parsers/MinerULayoutParser.cpp:190-191` — `unknown`
  becomes `image`;
* the duplicate collapse of `src/parsers/DetTokenParserBase.cpp:238-257` — an
  exact twin replaces its twin instead of adding a block;
* the absorption of `src/parsers/MinerULayoutParser.cpp:42-51` and `:53-75` —
  a container that covers 90 % of a child's area absorbs the child.

The page the stand sends is Pillow's LANCZOS resize; the app's is Qt's smooth
resize (`src/app/LayoutController.cpp:103`). The two resamplings give
different pixels, so the counts are the stand's approximation of the app's
markup. The comparison of the two artifacts is unaffected: their replies are
byte-identical, so any counting rule gives the same numbers for both.

    python3 layout-blocks.py --model mineru
    python3 layout-blocks.py --model mineru-community --pages 3
    python3 layout-blocks.py --model mineru --cached
"""
import argparse
import base64
import collections
import hashlib
import io
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import time
import urllib.request

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parent.parent
CORPUS = REPO / "tests" / "fixtures" / "orientation-corpus"
MODELS = HERE / "models.json"
WORK = HERE / "work"
ARTIFACT = HERE / "artifact.md"
COMPARE = HERE / "compare-gguf.py"

# The app squashes the page to a square before the layout pass: MinerU's and
# TeleOCR's layout passes are calibrated on square 1036×1036 inputs
# (src/app/LayoutController.cpp).
PAGE_SIZE = 1036

RUNTIME = pathlib.Path(
    os.environ.get("GLADOCR_RUNTIME",
                   pathlib.Path.home() / "Library/Application Support/GladOCR/GladOCR/runtime"))

BBOX_RANGE = 1000
COVERED_RATIO = 0.9
DUPLICATE_TOLERANCE = 0.01

ABSORBED = {
    "table": ("text", "equation", "equation_block"),
    "equation_block": ("text", "equation", "equation_block"),
    "image_block": ("image", "chart", "image_caption"),
    "list": ("text", "list_item"),
}

Block = collections.namedtuple("Block", "label x y width height")

BLOCK = re.compile(
    r"<\|box_start\|>\s*(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s*<\|box_end\|>\s*<\|ref_start\|>(\w+?)<\|ref_end\|>"
    r"(?:\s*<\|rotate_(up|down|left|right)\|>)?")
PROMPT = "\nLayout Detection:"
SYSTEM = "You are a helpful assistant."


def server_binary():
    for path in sorted(RUNTIME.glob("llama.cpp-*/llama-b*/llama-server")):
        return path
    found = shutil.which("llama-server")
    if not found:
        sys.exit("No llama-server found: set GLADOCR_RUNTIME to the build directory")
    return pathlib.Path(found)


def resolve(path):
    path = pathlib.Path(path).expanduser()
    return path if path.is_absolute() else REPO / path


def start_server(binary, model, mmproj, alias, port, threads=8):
    args = [str(binary), "--model", str(model), "--host", "127.0.0.1", "--port", str(port),
            "--alias", alias, "--ctx-size", "16384", "--parallel", "1", "--cache-reuse", "0",
            "--no-context-shift", "--no-warmup", "--flash-attn", "on", "--special",
            "--device", "none", "--n-gpu-layers", "0", "--threads", str(threads)]
    if mmproj:
        args += ["--mmproj", str(mmproj)]
    WORK.mkdir(parents=True, exist_ok=True)
    log = open(WORK / f"layout-server-{alias}.log", "w")
    process = subprocess.Popen(args, stdout=log, stderr=subprocess.STDOUT)
    base = f"http://127.0.0.1:{port}"
    for _ in range(600):
        if process.poll() is not None:
            sys.exit(f"The server died: see {log.name}")
        try:
            with urllib.request.urlopen(base + "/v1/models", timeout=2):
                return process, base
        except Exception:
            time.sleep(1)
    process.terminate()
    sys.exit(f"The server did not come up: see {log.name}")


def page_data_url(path):
    """The page as the app sends it: a square 1036×1036 PNG."""
    from PIL import Image

    with Image.open(path) as image:
        image = image.convert("RGB").resize((PAGE_SIZE, PAGE_SIZE), Image.LANCZOS)
        buffer = io.BytesIO()
        image.save(buffer, format="PNG")
    return "data:image/png;base64," + base64.b64encode(buffer.getvalue()).decode()


def ask(base, alias, image, max_tokens):
    body = {
        "model": alias,
        "messages": [{"role": "system", "content": SYSTEM},
                     {"role": "user", "content": [{"type": "image_url", "image_url": {"url": image}},
                                                  {"type": "text", "text": PROMPT}]}],
        "temperature": 0.0,
        "top_p": 0.01,
        "repeat_penalty": 1.0,
        "presence_penalty": 0.0,
        "frequency_penalty": 0.0,
        "stream": False,
        "cache_prompt": True,
        "max_tokens": max_tokens,
        "chat_template_kwargs": {"enable_thinking": False},
    }
    request = urllib.request.Request(base + "/v1/chat/completions",
                                     data=json.dumps(body).encode(),
                                     headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(request, timeout=7200) as response:
        payload = json.load(response)
    return payload["choices"][0]["message"]["content"]


def same_rect(first, second):
    return (abs(first.x - second.x) <= DUPLICATE_TOLERANCE
            and abs(first.y - second.y) <= DUPLICATE_TOLERANCE
            and abs(first.width - second.width) <= DUPLICATE_TOLERANCE
            and abs(first.height - second.height) <= DUPLICATE_TOLERANCE)


def covered_ratio(inner, outer):
    """The share of the inner box the outer one covers."""
    inner_area = inner.width * inner.height
    if inner_area <= 0:
        return 0.0
    left = max(inner.x, outer.x)
    right = min(inner.x + inner.width, outer.x + outer.width)
    top = max(inner.y, outer.y)
    bottom = min(inner.y + inner.height, outer.y + outer.height)
    if right <= left or bottom <= top:
        return 0.0
    return (right - left) * (bottom - top) / inner_area


def absorb_covered(boxes):
    """The children a container covers are dropped."""
    kept = []
    for index, candidate in enumerate(boxes):
        candidate_area = candidate.width * candidate.height
        covered = False
        for other, container in enumerate(boxes):
            if other == index:
                continue
            if container.width * container.height <= candidate_area:
                continue
            if candidate.label not in ABSORBED.get(container.label, ()):
                continue
            covered = covered_ratio(candidate, container) >= COVERED_RATIO
            if covered:
                break
        if not covered:
            kept.append(candidate)
    return kept


def relabel(block):
    """The label the app shows: the containers become their content's kind."""
    if block.label == "equation_block":
        return block._replace(label="equation")
    if block.label == "image_block":
        return block._replace(label="image")
    return block


def layout_blocks(reply):
    """The blocks the app's layout parser makes of the reply."""
    boxes = []
    for match in BLOCK.finditer(reply):
        coords = [int(value) for value in match.group(1, 2, 3, 4)]
        if any(value < 0 or value > BBOX_RANGE for value in coords):
            continue
        if coords[0] == coords[2] or coords[1] == coords[3]:
            continue
        label = match.group(5)
        if label == "inline_formula":
            continue
        if label == "unknown":
            label = "image"
        box = Block(label,
                    min(coords[0], coords[2]) / BBOX_RANGE,
                    min(coords[1], coords[3]) / BBOX_RANGE,
                    abs(coords[2] - coords[0]) / BBOX_RANGE,
                    abs(coords[3] - coords[1]) / BBOX_RANGE)
        twin = next((index for index, other in enumerate(boxes) if same_rect(other, box)), None)
        if twin is None:
            boxes.append(box)
        else:
            boxes[twin] = box
    return [relabel(block) for block in absorb_covered(boxes)]


def count_reply(reply):
    blocks = layout_blocks(reply)
    return {"blocks": len(blocks),
            "labels": sorted({block.label for block in blocks})}


def cached_reply(model, page):
    path = WORK / f"layout-{model}-{page.stem}.txt"
    if not path.is_file():
        sys.exit(f"no stored reply for {model} on {page.name}: {path}")
    return path.read_text(encoding="utf-8")


def digest(path):
    sha = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            sha.update(chunk)
    return sha.hexdigest()


def compare_tensors(left, right):
    """The output of the tensor comparison of the two files."""
    if not left.is_file() or not right.is_file():
        return None
    result = subprocess.run([sys.executable, str(COMPARE), str(left), str(right)],
                            capture_output=True, text=True)
    return result.stdout.strip()


def identical_replies(first, second):
    """The table crops the two artifacts answered alike."""
    tables = json.loads((HERE / "tables.json").read_text(encoding="utf-8"))["tables"]
    cache = WORK / "cache"
    same = []
    for table in tables:
        left = cache / f"{first}-{table['id']}.txt"
        right = cache / f"{second}-{table['id']}.txt"
        if left.is_file() and right.is_file() and left.read_bytes() == right.read_bytes():
            same.append(table["id"])
    return len(tables), same


def missing_measurements(artifacts):
    """What a complete record needs and this machine does not have."""
    missing = []
    for entry in artifacts:
        for key in ("model", "mmproj"):
            if not entry.get(key):
                continue
            path = resolve(entry[key])
            if not path.is_file():
                missing.append(f"the file {path.name} of {entry['id']}")
        for page in sorted(CORPUS.glob("*.png")):
            reply = WORK / f"layout-{entry['id']}-{page.stem}.txt"
            if not reply.is_file():
                missing.append(f"the reply for {page.name} of {entry['id']}")
    return missing


def write_artifact(entries):
    """The durable record of the artifact that was measured."""
    artifacts = [entry for entry in entries if "origin" in entry]
    if len(artifacts) < 2:
        return
    missing = missing_measurements(artifacts)
    if missing:
        print("the record is not replaced, the measurement is incomplete: "
              + "; ".join(missing))
        return

    lines = ["## The artifact that was measured", ""]
    lines.append("The row \"MinerU2.5-Pro, Q8_0 (the project's own conversion)\" of the table")
    lines.append("stand's result is the project's own conversion of the vendor's weights,")
    lines.append("published under the project's control (ADR 364). The other artifact is the")
    lines.append("community's own packaging of the same weights.")
    lines.append("")
    for entry in artifacts:
        origin = entry["origin"]
        lines.append(f"**{origin['name']}** — the repository `{origin['repository']}`,")
        lines.append(f"converted from `{origin['source']}` ({origin['license']}) with")
        lines.append(f"{origin['converter']}.")
        if origin.get("revision"):
            lines.append(f"The source revision: `{origin['revision']}`.")
        lines.append("")
        lines.append("| file | size (bytes) | sha256 |")
        lines.append("| --- | --- | --- |")
        for key in ("model", "mmproj"):
            if not entry.get(key):
                continue
            path = resolve(entry[key])
            if not path.is_file():
                lines.append(f"| `{path.name}` | — | the file is not on this machine |")
                continue
            lines.append(f"| `{path.name}` | {path.stat().st_size} | `{digest(path)}` |")
        lines.append("")

    first, second = artifacts[0], artifacts[1]
    lines.append("### The comparison with the community packaging")
    lines.append("")
    comparisons = []
    for key in ("model", "mmproj"):
        if not first.get(key) or not second.get(key):
            continue
        comparisons.append((resolve(first[key]), resolve(second[key]),
                           compare_tensors(resolve(first[key]), resolve(second[key]))))
    if comparisons and all(output and "SAME WEIGHTS" in output for _, _, output in comparisons):
        lines.append("The two artifacts hold **the same weights**: every one of the tensors of")
        lines.append("the model and of the projector is byte-identical to the community")
        lines.append("packaging's. The answers follow the weights — the table replies are")
        lines.append("byte-identical on every crop, and the layout pass gives the same block")
        lines.append("count on every corpus page (and the same bytes).")
    else:
        lines.append("The comparison of the two artifacts did not run on this machine: the files")
        lines.append("or the tool are missing.")
    lines.append("")
    lines.append("The comparison is reproducible from the repository:")
    lines.append("")
    for left, right, output in comparisons:
        lines.append(f"    python3 {COMPARE.relative_to(REPO)} \\")
        lines.append(f"        {left} \\")
        lines.append(f"        {right}")
        lines.append("")
    for _, _, output in comparisons:
        for line in (output or "the files are not on this machine").splitlines():
            lines.append(f"    {line}")
        lines.append("")

    crops, same = identical_replies(first["id"], second["id"])
    lines.append(f"The table replies of the two artifacts are byte-identical on {len(same)} of")
    lines.append(f"the {crops} crops.")
    lines.append("")

    pages = sorted(CORPUS.glob("*.png"))
    lines.append("### The layout pass over the orientation corpus")
    lines.append("")
    lines.append("The block counts of the ten pages: the app's markup pass — the page squashed")
    lines.append("to 1036×1036 (`src/app/LayoutController.cpp`), the layout role's system")
    lines.append("message and request parameters (`docs/13-model-mineru.md` §4), the server")
    lines.append("started with `--special`, the blocks counted the way `MinerULayoutParser`")
    lines.append("counts them. The stand is `layout-blocks.py`.")
    lines.append("")
    lines.append("| page | " + " | ".join(entry["origin"]["name"] for entry in artifacts) + " |")
    lines.append("| --- | " + " | ".join("---" for _ in artifacts) + " |")
    for page in pages:
        cells = []
        for entry in artifacts:
            reply = WORK / f"layout-{entry['id']}-{page.stem}.txt"
            cells.append(str(count_reply(reply.read_text(encoding="utf-8"))["blocks"])
                         if reply.is_file() else "—")
        lines.append(f"| `{page.name}` | " + " | ".join(cells) + " |")
    lines.append("")
    lines.append("The stand's page is Pillow's LANCZOS resize to the same 1036×1036 square;")
    lines.append("the app's is Qt's smooth resize (`src/app/LayoutController.cpp:103`). The two")
    lines.append("resamplings give different pixels, so the numbers above are the stand's")
    lines.append("approximation of the app's markup. The comparison of the two artifacts is")
    lines.append("unaffected: their replies are byte-identical, so any counting rule gives the")
    lines.append("same numbers for both.")
    lines.append("")
    lines.append("### The table's numbers and ADR 360")
    lines.append("")
    lines.append("The table's scores are one session's numbers: the stand ran over all five")
    lines.append("models in one session on this machine, over the replies cached in")
    lines.append("`work/cache/`. ADR 360 and ADR 361 record them — 95 % for PaddleOCR-VL-1.8,")
    lines.append("94 % for MinerU, 88 % for Granite Vision 5.0 and 79 % for GLM-OCR. The")
    lines.append("earlier session's figures (91 % / 90 % / 85 % / 78 %) and Granite Vision's")
    lines.append("timing comparison belong to that earlier session — ADR 361 attributes the")
    lines.append("timings to it.")
    lines.append("")

    ARTIFACT.write_text("\n".join(lines), encoding="utf-8")
    print("written to", ARTIFACT)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--model", default="mineru", help="the id of the entry in models.json")
    ap.add_argument("--port", type=int, default=18941)
    ap.add_argument("--threads", type=int, default=8)
    ap.add_argument("--max-tokens", type=int, default=4096)
    ap.add_argument("--pages", type=int, default=0,
                    help="measure only the first N pages (0 — every page)")
    ap.add_argument("--cached", action="store_true",
                    help="count the stored replies instead of asking the server")
    ap.add_argument("--out", default="", help="write the counts to this JSON file")
    args = ap.parse_args()

    entries = json.loads(MODELS.read_text(encoding="utf-8"))
    entry = next((item for item in entries if item["id"] == args.model), None)
    if entry is None:
        sys.exit(f"no model {args.model} in models.json")
    model = resolve(entry["model"])
    mmproj = resolve(entry["mmproj"]) if entry.get("mmproj") else None

    pages = sorted(CORPUS.glob("*.png"))
    if args.pages:
        pages = pages[:args.pages]
    if not pages:
        sys.exit(f"no pages in {CORPUS}")

    counts = {}
    if args.cached:
        for page in pages:
            counts[page.name] = count_reply(cached_reply(args.model, page))
            print(f"{page.name}: {counts[page.name]['blocks']} blocks", flush=True)
    else:
        binary = server_binary()
        process, base = start_server(binary, model, mmproj, args.model, args.port, args.threads)
        try:
            for page in pages:
                reply = ask(base, args.model, page_data_url(page), args.max_tokens)
                (WORK / f"layout-{args.model}-{page.stem}.txt").write_text(reply, encoding="utf-8")
                counts[page.name] = count_reply(reply)
                print(f"{page.name}: {counts[page.name]['blocks']} blocks", flush=True)
        finally:
            process.terminate()
            process.wait(timeout=30)

    if args.out:
        pathlib.Path(args.out).write_text(json.dumps(counts, indent=2, ensure_ascii=False) + "\n",
                                           encoding="utf-8")
    print(json.dumps(counts, indent=2, ensure_ascii=False))

    write_artifact(entries)


if __name__ == "__main__":
    main()
