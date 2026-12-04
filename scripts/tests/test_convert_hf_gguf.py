#!/usr/bin/env python3
"""The naming and the profile fragment of the conversion script.

The script's file names are what the model profile carries, so a change in
the naming is a change in the profile: the two are pinned by a test.
"""
import importlib.util
import json
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "convert-hf-gguf.py"
SPEC = importlib.util.spec_from_file_location("convert_hf_gguf", SCRIPT)
conv = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(conv)


class NamingTest(unittest.TestCase):
    def test_quant_file_carries_the_separator(self):
        self.assertEqual(
            conv.quant_file_name("MinerU2.5-Pro-2605-1.2B", "q8_0"),
            "MinerU2.5-Pro-2605-1.2B-Q8_0.gguf")
        self.assertEqual(
            conv.quant_file_name("MinerU2.5-Pro-2605-1.2B", "q8_0", "."),
            "MinerU2.5-Pro-2605-1.2B.Q8_0.gguf")

    def test_projector_file_carries_its_quant(self):
        self.assertEqual(
            conv.mmproj_file_name("MinerU2.5-Pro-2605-1.2B", "q8_0"),
            "MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf")
        self.assertEqual(
            conv.mmproj_file_name("MinerU2.5-Pro-2605-1.2B"),
            "MinerU2.5-Pro-2605-1.2B.mmproj-f16.gguf")


class FragmentTest(unittest.TestCase):
    def test_fragment_carries_the_ids_the_files_and_the_digests(self):
        import hashlib
        import tempfile

        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            model = root / "MinerU2.5-Pro-2605-1.2B.Q8_0.gguf"
            model.write_bytes(b"model")
            projector = root / "MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf"
            projector.write_bytes(b"projector")
            doc = json.loads(conv.fragment([("q8_0", model)], ("q8_0", projector)))

        self.assertEqual(doc["quants"][0]["id"], "q8_0")
        self.assertEqual(doc["quants"][0]["file"], "MinerU2.5-Pro-2605-1.2B.Q8_0.gguf")
        self.assertEqual(
            doc["quants"][0]["sha256"],
            hashlib.sha256(b"model").hexdigest())
        self.assertEqual(doc["quants"][0]["sizeBytes"], 5)
        self.assertEqual(doc["mmproj"]["id"], "q8_0")
        self.assertEqual(doc["mmproj"]["file"], "MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf")
        self.assertEqual(
            doc["mmproj"]["sha256"],
            hashlib.sha256(b"projector").hexdigest())

    def test_fragment_without_a_projector_has_no_projector_block(self):
        doc = json.loads(conv.fragment([]))
        self.assertNotIn("mmproj", doc)


if __name__ == "__main__":
    unittest.main()
