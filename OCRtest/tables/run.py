#!/usr/bin/env python3
"""Table recognition stand: the same table crops through several models.

The stand asks one question: does Granite Vision 5.0 read a table better than
the models the app already has? The corpus is the table pages of the
orientation fixture — scanned Russian physics tables with merged header cells
and formulas inside the cells, the case a plain document parser struggles
with.

    python3 run.py                      # run every model over the tables
    python3 run.py --model granite-vision-5.0-4b
    python3 run.py --table dimensionless-numbers

The replies are cached per (model, table), so a re-run is cheap and a
resumed run continues where it stopped.
"""
import argparse
import base64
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
SET = HERE / "tables.json"
MODELS = HERE / "models.json"
CACHE = HERE / "work" / "cache"
REPLIES = HERE / "work" / "replies"

RUNTIME = pathlib.Path(
    os.environ.get("GLADOCR_RUNTIME",
                   pathlib.Path.home() / "Library/Application Support/GladOCR/GladOCR/runtime"))


def resolve(path):
    path = pathlib.Path(path).expanduser()
    return path if path.is_absolute() else REPO / path


def server_binary():
    for path in sorted(RUNTIME.glob("llama.cpp-*/llama-b*/llama-server")):
        return path
    found = shutil.which("llama-server")
    if not found:
        sys.exit("No llama-server found: set GLADOCR_RUNTIME to the build directory")
    return pathlib.Path(found)


def start_server(binary, model, mmproj, alias, port, threads=8, extra=None):
    # The GPU of this machine cannot host the models (Metal is out of memory),
    # so the stand runs on the CPU: the buffers llama.cpp reserves are the
    # same, and the replies are the same.
    args = [str(binary), "--model", str(model), "--host", "127.0.0.1", "--port", str(port),
            "--alias", alias, "--ctx-size", "16384", "--parallel", "1", "--cache-reuse", "0",
            "--no-context-shift", "--no-warmup", "--flash-attn", "on",
            "--device", "none", "--n-gpu-layers", "0", "--threads", str(threads)]
    if mmproj:
        args += ["--mmproj", str(mmproj)]
    if extra:
        args += extra
    log = open(HERE / "work" / f"server-{alias}.log", "w")
    process = subprocess.Popen(args, stdout=log, stderr=subprocess.STDOUT)
    base = f"http://127.0.0.1:{port}"
    for _ in range(600):
        if process.poll() is not None:
            sys.exit(f"The server died: see work/server-{alias}.log")
        try:
            with urllib.request.urlopen(base + "/v1/models", timeout=2):
                return process, base
        except Exception:
            time.sleep(1)
    process.terminate()
    sys.exit(f"The server did not come up: see work/server-{alias}.log")


def data_url(path):
    return "data:image/png;base64," + base64.b64encode(pathlib.Path(path).read_bytes()).decode()


def ask(base, alias, image, prompt, max_tokens):
    body = {
        "model": alias,
        "messages": [{"role": "user", "content": [{"type": "image_url", "image_url": {"url": image}},
                                                  {"type": "text", "text": prompt}]}],
        "temperature": 0.0,
        "stream": False,
        "max_tokens": max_tokens,
    }
    request = urllib.request.Request(base + "/v1/chat/completions",
                                     data=json.dumps(body).encode(),
                                     headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(request, timeout=7200) as response:
        payload = json.load(response)
    return payload["choices"][0]["message"]["content"]


DASHES = {"−": "-", "–": "-", "—": "-", "‐": "-", "‑": "-"}


def normalize(text):
    """The text as it is compared.

    The scans carry their own hyphenation — the word is broken across the
    lines of the printed page — and a model that reproduces it faithfully is
    not wrong. The hyphens and the spaces therefore go away on both sides:
    the comparison asks whether the text is there, not how it was wrapped.
    """
    for dash, plain in DASHES.items():
        text = text.replace(dash, plain)
    text = re.sub(r"\s+", "", text)
    return text.replace("-", "").lower()


def score(reply, cells):
    """The share of the expected cell texts the reply carries."""
    haystack = normalize(reply)
    found = [cell for cell in cells if normalize(cell) in haystack]
    missing = [cell for cell in cells if normalize(cell) not in haystack]
    return found, missing


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--model", default="", help="only this model (the id of the entry in models.json)")
    ap.add_argument("--table", default="", help="only this table (the id of the entry in tables.json)")
    ap.add_argument("--port", type=int, default=18931)
    ap.add_argument("--threads", type=int, default=8)
    ap.add_argument("--fresh", action="store_true", help="ignore the cached replies")
    args = ap.parse_args()

    (HERE / "work").mkdir(exist_ok=True)
    CACHE.mkdir(parents=True, exist_ok=True)
    REPLIES.mkdir(parents=True, exist_ok=True)

    tables = json.loads(SET.read_text())["tables"]
    models = json.loads(MODELS.read_text())
    binary = server_binary()
    report = []

    for entry in models:
        if args.model and entry["id"] != args.model:
            continue
        model = resolve(entry["model"])
        mmproj = resolve(entry["mmproj"]) if entry.get("mmproj") else None
        if not model.is_file():
            print("skip", entry["id"], "— the file is missing:", model)
            continue

        extra = []
        if entry.get("jinja"):
            extra.append("--jinja")
        if entry.get("special"):
            extra.append("--special")
        process, base = start_server(binary, model, mmproj, entry["id"], args.port,
                                     args.threads, extra or None)
        rows = []
        try:
            for table in tables:
                if args.table and table["id"] != args.table:
                    continue
                crop_path = HERE / table["crop"]
                cache = CACHE / f"{entry['id']}-{table['id']}.txt"
                started = time.time()
                if cache.is_file() and not args.fresh:
                    reply = cache.read_text()
                    seconds = 0.0
                else:
                    reply = ask(base, entry["id"], data_url(crop_path), entry["prompt"],
                                max_tokens=entry.get("maxOutput", 8192))
                    seconds = time.time() - started
                    cache.write_text(reply)
                    (REPLIES / f"{entry['id']}-{table['id']}.txt").write_text(reply)
                found, missing = score(reply, table["cells"])
                rows.append({"table": table["id"], "found": found, "missing": missing,
                             "share": len(found) / len(table["cells"]) if table["cells"] else 0.0,
                             "seconds": seconds, "reply": reply})
                print(f"{entry['id']} {table['id']}: {rows[-1]['share'] * 100:.0f}% "
                      f"({seconds:.0f}s)", flush=True)
        finally:
            process.terminate()
            process.wait(timeout=60)
        report.append({"model": entry["id"], "title": entry.get("title", entry["id"]),
                       "prompt": entry["prompt"], "rows": rows})

    write_report(report, tables)


def write_report(report, tables):
    names = [t["id"] for t in tables]
    lines = ["# Table recognition — the results", ""]
    lines.append("The share of the expected cell texts each model carried, per table.")
    lines.append("The cells were read by hand from the crops; the models saw the crop and the")
    lines.append("table prompt of the app. Every model ran on the CPU, one crop at a time.")
    lines.append("")
    lines.append("| Model | " + " | ".join(names) + " | mean |")
    lines.append("| --- | " + " | ".join("---" for _ in names) + " | --- |")
    for entry in report:
        shares = []
        cells = []
        for name in names:
            row = next((r for r in entry["rows"] if r["table"] == name), None)
            shares.append(row["share"] if row else 0.0)
            cells.append(f"{row['share'] * 100:.0f}%" if row else "—")
        mean = sum(shares) / len(shares) if shares else 0.0
        lines.append(f"| {entry['title']} | " + " | ".join(cells) + f" | {mean * 100:.0f}% |")
    lines.append("")
    for entry in report:
        lines.append(f"## {entry['title']}")
        lines.append("")
        lines.append(f"The prompt: `{entry['prompt'].strip()}`")
        lines.append("")
        for row in entry["rows"]:
            lines.append(f"### {row['table']} — {row['share'] * 100:.0f}%")
            lines.append("")
            if row["missing"]:
                lines.append("Missing: " + ", ".join(row["missing"]))
                lines.append("")
            lines.append("```")
            lines.append(row["reply"][:4000])
            lines.append("```")
            lines.append("")
    artifact = HERE / "artifact.md"
    if artifact.is_file():
        lines.append(artifact.read_text(encoding="utf-8").rstrip())
        lines.append("")
    (HERE / "report.md").write_text("\n".join(lines))
    print("written to", HERE / "report.md")


if __name__ == "__main__":
    main()
