#!/usr/bin/env python3
"""The layout pass over the orientation corpus: the block count per page.

The app's «Разметить страницу» action asks the layout role for the boxes of a
page. This stand sends the page the way the app sends it — squashed to
1036×1036, with the role's system message, the role's request parameters and
the server's `--special` flag — and counts the blocks the way the MinerU layout
parser counts them (`<|box_start|> x1 y1 x2 y2 <|box_end|> <|ref_start|>label
<|ref_end|>`, `src/parsers/MinerULayoutParser.cpp`).

    python3 layout-blocks.py --model mineru
    python3 layout-blocks.py --model mineru-community --pages 3
"""
import argparse
import base64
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

# The app squashes the page to a square before the layout pass: MinerU's and
# TeleOCR's layout passes are calibrated on square 1036×1036 inputs
# (src/app/LayoutController.cpp).
PAGE_SIZE = 1036

RUNTIME = pathlib.Path(
    os.environ.get("GLADOCR_RUNTIME",
                   pathlib.Path.home() / "Library/Application Support/GladOCR/GladOCR/runtime"))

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


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--model", default="mineru", help="the id of the entry in models.json")
    ap.add_argument("--port", type=int, default=18941)
    ap.add_argument("--threads", type=int, default=8)
    ap.add_argument("--max-tokens", type=int, default=4096)
    ap.add_argument("--pages", type=int, default=0,
                    help="measure only the first N pages (0 — every page)")
    ap.add_argument("--out", default="", help="write the counts to this JSON file")
    args = ap.parse_args()

    entries = {entry["id"]: entry for entry in json.loads(MODELS.read_text(encoding="utf-8"))}
    entry = entries.get(args.model)
    if entry is None:
        sys.exit(f"no model {args.model} in models.json")
    model = resolve(entry["model"])
    mmproj = resolve(entry["mmproj"]) if entry.get("mmproj") else None

    pages = sorted(CORPUS.glob("*.png"))
    if args.pages:
        pages = pages[:args.pages]
    if not pages:
        sys.exit(f"no pages in {CORPUS}")

    binary = server_binary()
    process, base = start_server(binary, model, mmproj, args.model, args.port, args.threads)
    counts = {}
    try:
        for page in pages:
            reply = ask(base, args.model, page_data_url(page), args.max_tokens)
            blocks = BLOCK.findall(reply)
            counts[page.name] = {"blocks": len(blocks),
                                  "labels": sorted({label for _, _, _, _, label, _ in blocks})}
            print(f"{page.name}: {len(blocks)} blocks", flush=True)
            (WORK / f"layout-{args.model}-{page.stem}.txt").write_text(reply, encoding="utf-8")
    finally:
        process.terminate()
        process.wait(timeout=30)

    if args.out:
        pathlib.Path(args.out).write_text(json.dumps(counts, indent=2, ensure_ascii=False) + "\n",
                                           encoding="utf-8")
    print(json.dumps(counts, indent=2, ensure_ascii=False))


if __name__ == "__main__":
    main()
