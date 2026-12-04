#!/usr/bin/env python3
"""The pinning of the model profiles.

A profile that names no digest lets the repository decide what the user
downloads; the pinning writes the commit and the digest of every file the
profile installs into the profile itself.
"""
import importlib.util
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "pin-model-artifacts.py"
SPEC = importlib.util.spec_from_file_location("pin_model_artifacts", SCRIPT)
pin = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(pin)

PROFILE = {
    "files": {
        "repo": "unsloth/Qwen3.5-4B-MTP-GGUF",
        "revision": "",
        "quants": [
            {"id": "q8_0", "file": "Qwen3.5-4B-Q8_0.gguf", "sha256": "", "sizeBytes": 4610580800},
        ],
        "mmproj": {"id": "f16", "file": "mmproj-F16.gguf", "sha256": "", "sizeBytes": 672423488},
    }
}

TREE = [
    {"path": "Qwen3.5-4B-Q8_0.gguf", "size": 4610580800, "lfs": {"oid": "a" * 64}},
    {"path": "mmproj-F16.gguf", "size": 672423488, "lfs": {"oid": "b" * 64}},
    {"path": "README.md", "size": 10, "lfs": {}},
]


class PinTest(unittest.TestCase):
    def test_the_revision_and_the_digests_are_filled(self):
        changed, missing = pin.pin_profile(PROFILE, "c" * 40, TREE)
        self.assertTrue(changed)
        self.assertEqual(missing, [])
        self.assertEqual(PROFILE["files"]["revision"], "c" * 40)
        self.assertEqual(PROFILE["files"]["quants"][0]["sha256"], "a" * 64)
        self.assertEqual(PROFILE["files"]["mmproj"]["sha256"], "b" * 64)

    def test_an_existing_pin_is_kept(self):
        data = {"files": {"repo": "r/r", "revision": "d" * 40,
                          "quants": [{"id": "q8_0", "file": "m.gguf", "sha256": "e" * 64, "sizeBytes": 1}]}}
        changed, missing = pin.pin_profile(data, "c" * 40, TREE)
        self.assertFalse(changed)
        self.assertEqual(missing, [])
        self.assertEqual(data["files"]["revision"], "d" * 40)
        self.assertEqual(data["files"]["quants"][0]["sha256"], "e" * 64)

    def test_a_file_the_repository_does_not_hold_is_reported(self):
        data = {"files": {"repo": "r/r", "revision": "",
                          "quants": [{"id": "q8_0", "file": "missing.gguf", "sha256": "", "sizeBytes": 1}]}}
        changed, missing = pin.pin_profile(data, "c" * 40, TREE)
        self.assertEqual(missing, ["missing.gguf"])


if __name__ == "__main__":
    unittest.main()
