#!/usr/bin/env python3
"""The decision thresholds for a corpus, from the scores of its blocks.

The profile ships measured thresholds (ADR 184), but a threshold is a property
of the corpus: the model is confident about the text it was trained on and
uncertain about the rest, so the same number means different things in an
English article and in a Russian one. This reads the scored pairs of a project
and the verdicts the remedy legs left on it, and reports the threshold per
block type where the caught errors outweigh the false alarms.

    decision_pair_dump --project corpus.gladocr --out pairs
    score_pairs.py --pairs pairs --out pairs/scores.json --variants twin
    thresholds.py --pairs pairs --scores pairs/scores.json --project corpus.gladocr

A block the remedy leg confirmed (it left the text alone) carries the right
text; a block the remedy leg changed carries a wrong one. The threshold is
the point where the wrong blocks above it equal the right blocks below it —
one caught error for at most one false alarm (the rule of ADR 184).
"""
from __future__ import annotations

import argparse
import json
import os


def load_project(path: str) -> dict:
    if path.endswith(".gladocr"):
        import zipfile

        with zipfile.ZipFile(path) as archive:
            for name in archive.namelist():
                if name.endswith("project.json"):
                    return json.loads(archive.read(name))
        raise SystemExit("no project.json inside " + path)
    return json.load(open(path, encoding="utf-8"))


def truth_of(project: dict) -> dict:
    """The block's key -> (label, right text?) from the remedy legs' verdicts."""
    verdicts = {}
    for pi, page in enumerate(project["pages"]):
        for bi, box in enumerate(page["boxes"]):
            key = "p%db%d" % (pi, bi)
            fix = box.get("fixStatus")
            right = None
            if fix in (1, 4):  # the remedy leg confirmed the text
                right = True
            elif fix in (2, 3, 5, 6):  # the remedy leg changed it
                right = False
            verdicts[key] = (box.get("label"), right)
    return verdicts


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pairs", required=True, help="the directory decision_pair_dump wrote")
    parser.add_argument("--scores", default="", help="the file score_pairs.py wrote (default: <pairs>/scores.json)")
    parser.add_argument("--project", required=True, help="the .gladocr project or its project.json")
    parser.add_argument("--variant", default="", help="the render variant to use (default: the only one scored)")
    args = parser.parse_args()

    scores_path = args.scores or os.path.join(args.pairs, "scores.json")
    rows = json.load(open(scores_path, encoding="utf-8"))
    verdicts = truth_of(load_project(args.project))

    by_type: dict[str, list[tuple[float, bool]]] = {}
    for row in rows:
        key = row["key"]
        if key not in verdicts:
            continue
        label, right = verdicts[key]
        if right is None:
            continue
        if args.variant:
            outcome = row["scores"].get(args.variant, {})
        else:
            scored = [o for o in row["scores"].values() if o.get("p") is not None]
            if not scored:
                continue
            outcome = scored[0]
        probability = outcome.get("p")
        if probability is None:
            continue
        by_type.setdefault(label or "text", []).append((probability, right))

    for label in sorted(by_type):
        pairs = sorted(by_type[label])
        rights = [p for p, right in pairs if right]
        wrongs = [p for p, right in pairs if not right]
        if not rights or not wrongs:
            print("%-14s n=%-4d right %-4d wrong %-4d — nothing to separate" % (
                label, len(pairs), len(rights), len(wrongs)))
            continue
        # The threshold: the right blocks below it are the false alarms, the
        # wrong blocks above it are the missed errors.
        best = None
        for index in range(len(pairs) + 1):
            threshold = pairs[index][0] if index < len(pairs) else pairs[-1][0] + 1e-9
            false_alarms = sum(1 for p, right in pairs if right and p < threshold)
            missed = sum(1 for p, right in pairs if not right and p >= threshold)
            if missed <= false_alarms and (best is None or threshold < best[0]):
                best = (threshold, false_alarms, missed)
        print("%-14s n=%-4d right %-4d wrong %-4d  right p: %.3f..%.3f  wrong p: %.3f..%.3f" % (
            label, len(pairs), len(rights), len(wrongs),
            min(rights), max(rights), min(wrongs), max(wrongs)))
        if best:
            print("%-14s   threshold %.4f → false alarms %d, missed errors %d" % ("", best[0], best[1], best[2]))
        else:
            print("%-14s   no threshold keeps the false alarms under the missed errors" % "")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
