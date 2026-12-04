#!/usr/bin/env python3
"""Pin the revision and the digests of the shipped model profiles.

A profile that names no revision takes the head of the repository at install
time, and a profile that names no digest is checked against the digest the
repository publishes — the bytes match whatever the repository holds now, and
a replaced file passes the check. The pinning writes the commit and the
digest of every file the profile installs into the profile, so the artifact
the app installs is the one the profile names.

Usage:
  scripts/pin-model-artifacts.py                 # every profile
  scripts/pin-model-artifacts.py mineru glm-ocr  # only these
  scripts/pin-model-artifacts.py --check         # report, write nothing
"""
import argparse
import json
import sys
import urllib.request
from pathlib import Path

PROFILE_DIR = Path(__file__).resolve().parents[1] / "resources" / "profiles" / "models"
API = "https://huggingface.co/api/models"


def fetch(url):
    request = urllib.request.Request(url, headers={"User-Agent": "GladOCR-pinning"})
    with urllib.request.urlopen(request, timeout=60) as response:
        return json.loads(response.read().decode("utf-8"))


def head_sha(repo):
    return fetch(f"{API}/{repo}").get("sha", "")


def tree(repo, revision):
    return fetch(f"{API}/{repo}/tree/{revision}?recursive=true")


def pin_profile(data, revision, entries):
    files = data.get("files", {})
    by_leaf = {entry["path"].split("/")[-1]: entry for entry in entries
               if (entry.get("lfs") or {}).get("oid")}
    changed = False
    missing = []

    if not files.get("revision"):
        files["revision"] = revision
        changed = True

    for quant in files.get("quants", []):
        if quant.get("sha256"):
            continue
        leaf = quant.get("file", "").split("/")[-1]
        entry = by_leaf.get(leaf)
        if entry is None:
            missing.append(leaf)
            continue
        quant["sha256"] = entry["lfs"]["oid"]
        changed = True

    for module in ("mmproj", "mtp"):
        block = files.get(module)
        if not block or not block.get("file"):
            continue
        if block.get("sha256"):
            continue
        leaf = block["file"].split("/")[-1]
        entry = by_leaf.get(leaf)
        if entry is None:
            missing.append(leaf)
            continue
        block["sha256"] = entry["lfs"]["oid"]
        changed = True

    return changed, missing


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("profiles", nargs="*", help="profile ids (default: every profile with files)")
    parser.add_argument("--check", action="store_true", help="report what is unpinned, write nothing")
    args = parser.parse_args()

    failures = []
    for path in sorted(PROFILE_DIR.glob("*.json")):
        data = json.loads(path.read_text(encoding="utf-8"))
        profile_id = data.get("id", path.stem)
        if args.profiles and profile_id not in args.profiles:
            continue
        files = data.get("files", {})
        repo = files.get("repo")
        if not repo:
            continue

        revision = files.get("revision")
        if not revision:
            try:
                revision = head_sha(repo)
            except OSError as error:  # urllib's HTTPError and URLError, the socket timeouts
                failures.append(f"{profile_id}: could not resolve the head of {repo}: {error}")
                continue
            if not revision:
                failures.append(f"{profile_id}: could not resolve the head of {repo}")
                continue

        try:
            entries = tree(repo, revision)
        except OSError as error:
            failures.append(f"{profile_id}: could not read the tree of {repo} at {revision}: {error}")
            continue

        changed, missing = pin_profile(data, revision, entries)
        for name in missing:
            failures.append(f"{profile_id}: the repository holds no {name}")

        if args.check:
            print(f"{profile_id}: {repo} @ {revision}{' (unpinned)' if changed else ''}")
        elif missing:
            print(f"{profile_id}: {repo} @ {revision} (not written)")
        else:
            path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
            print(f"{profile_id}: {repo} @ {revision} (written)")

    for failure in failures:
        print(failure, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
