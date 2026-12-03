#!/usr/bin/env python3
"""Score the decision pairs of a project against a running MiniCPM-OCR-Jev server.

The pairs come from `tests/decision_pair_dump.cpp` (the crop and the candidate
render of every block, with their geometry); this script asks the model for
P(consistent) on each pair and writes the scores next to the geometry, so a
score can be read against the picture that produced it.

    decision_pair_dump --project corpus.gladocr --out pairs
    score_pairs.py --pairs pairs --out pairs/scores.json [--variants base,upstream]

The server is the one the app runs: `llama-server` with the Jev GGUF and its
mmproj, answering on /v1/systemone. `--url` points the script at it; the
managed runtime's own port is in the app's log window.
"""
from __future__ import annotations

import argparse
import base64
import json
import os
import time
import urllib.request


def data_url(path: str) -> str:
    with open(path, "rb") as handle:
        return "data:image/png;base64," + base64.b64encode(handle.read()).decode("ascii")


def score(url: str, crop: str, render: str, text: str, model: str, timeout: int) -> dict:
    body = {
        "model": model,
        "state": text,
        "images": [data_url(crop), data_url(render)],
        "questions": {"match": {"type": "noul"}},
    }
    request = urllib.request.Request(
        url, data=json.dumps(body).encode(), headers={"Content-Type": "application/json"}
    )
    started = time.time()
    try:
        with urllib.request.urlopen(request, timeout=timeout) as response:
            payload = json.load(response)
    except Exception as error:  # noqa: BLE001 - a lost pair must not end the run
        return {"p": None, "seconds": round(time.time() - started, 1), "error": str(error)}
    answer = payload.get("answers", {}).get("match")
    if isinstance(answer, dict):
        probability = answer.get("noul", answer.get("probability"))
    elif isinstance(answer, (int, float)):
        probability = answer
    else:
        probability = None
    return {"p": probability, "seconds": round(time.time() - started, 1)}


def write_json(path: str, rows: list) -> None:
    # The file is written whole and renamed: a run that is cut short leaves the
    # previous results readable instead of a half-written file.
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8") as handle:
        json.dump(rows, handle, indent=1)
    os.replace(tmp, path)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pairs", required=True, help="the directory decision_pair_dump wrote")
    parser.add_argument("--out", default="", help="the file to write (default: <pairs>/scores.json)")
    parser.add_argument("--url", default="http://127.0.0.1:8081/v1/systemone")
    parser.add_argument("--model", default="gladocr-decision")
    parser.add_argument("--variants", default="base", help="comma-separated render variants to score")
    parser.add_argument("--text", default="state", choices=("state", "display"), help="the text to send: the block's own text or the canonical text the picture paints")
    parser.add_argument("--only", default="", help="comma-separated block keys to score (default: every block)")
    parser.add_argument("--timeout", type=int, default=1800)
    args = parser.parse_args()

    manifest = json.load(open(os.path.join(args.pairs, "decision_pairs.json"), encoding="utf-8"))
    variants = [name.strip() for name in args.variants.split(",") if name.strip()]
    only = {name.strip() for name in args.only.split(",") if name.strip()}
    out_path = args.out or os.path.join(args.pairs, "scores.json")
    results = []
    done = {}

    # A run that was cut short keeps its results: the pairs already scored are
    # read back and only the missing ones are asked for again.
    if os.path.exists(out_path):
        for row in json.load(open(out_path, encoding="utf-8")):
            results.append(row)
            done[row["key"]] = row

    for block in manifest["blocks"]:
        if only and block["key"] not in only:
            continue
        row = done.get(block["key"]) or {"key": block["key"], "label": block["label"], "scores": {}}
        if block["key"] not in done:
            results.append(row)
        crop = os.path.join(args.pairs, block["key"] + "_crop.png")
        for variant in variants:
            # A pair that came back without a score is not done: the server
            # was down, the request failed — it is asked again.
            if row["scores"].get(variant, {}).get("p") is not None:
                continue
            entry = block.get("renders", {}).get(variant)
            if not entry:
                continue
            render = os.path.join(args.pairs, entry["file"])
            outcome = score(args.url, crop, render, block.get(args.text, block["state"]), args.model, args.timeout)
            row["scores"][variant] = outcome
            print("%-8s %-14s %-10s p=%-10s %.0fs" % (
                block["key"], block["label"], variant,
                ("%.5f" % outcome["p"]) if outcome.get("p") is not None else "None",
                outcome["seconds"]), flush=True)
        write_json(out_path, results)

    print("written", out_path)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
