#!/usr/bin/env python3
"""The naming and the profile fragment of the conversion script.

The script's file names are what the model profile carries, so a change in
the naming is a change in the profile: the two are pinned by a test.
"""
import contextlib
import importlib.util
import io
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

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


class ConversionTest(unittest.TestCase):
    """The run itself: the artifacts it leaves behind and the fragment it writes."""

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.out = self.root / "out"
        self.fragment = self.root / "fragment.json"
        self.calls = []

    def run_conversion(self, *args, prepare=None):
        self.stdout = io.StringIO()
        self.stderr = io.StringIO()

        def fake_run(cmd):
            cmd = [str(c) for c in cmd]
            if "--outfile" in cmd:
                target = Path(cmd[cmd.index("--outfile") + 1])
            else:
                target = Path(cmd[2])
            self.calls.append((target.name, target.exists()))
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(b"data")

        self.out.mkdir(parents=True, exist_ok=True)
        if prepare is not None:
            prepare(self.out)

        argv = ["convert-hf-gguf.py", "ORG/REPO", "--name", "Model",
                "--out", str(self.out), "--fragment-out", str(self.fragment), *args]
        with mock.patch.object(conv, "run", fake_run), \
             mock.patch.object(conv, "venv_python", lambda work: Path("/fake/python")), \
             mock.patch.object(conv, "download", lambda *a: None), \
             mock.patch.object(conv, "ensure_llamacpp",
                               lambda work, ref, override: Path("/fake/llamacpp")), \
             mock.patch.object(conv, "ensure_quantize",
                               lambda llamacpp: Path("/fake/llamacpp/llama-quantize")), \
             mock.patch.object(sys, "argv", argv), \
             contextlib.redirect_stdout(self.stdout), \
             contextlib.redirect_stderr(self.stderr):
            conv.main()

    def files(self):
        return sorted(path.name for path in self.out.iterdir())

    def test_the_f16_model_is_deleted_after_the_quantization(self):
        self.run_conversion("--quants", "q8_0")
        self.assertEqual(self.files(), ["Model-Q8_0.gguf"])
        self.assertNotIn("Model-f16.gguf", self.stdout.getvalue())

    def test_the_projector_quant_id_is_lowercased(self):
        self.run_conversion("--mmproj", "--mmproj-quant", "Q8_0", "--quants", "q8_0")
        doc = json.loads(self.fragment.read_text())
        self.assertEqual(doc["mmproj"]["id"], "q8_0")
        self.assertEqual(doc["mmproj"]["file"], "Model.mmproj-Q8_0.gguf")

    def test_the_projector_target_is_unlinked_before_the_write(self):
        def prepare(out):
            (out / "Model.mmproj-Q8_0.gguf").write_bytes(b"stale")

        self.run_conversion("--mmproj", "--mmproj-quant", "q8_0", "--quants", "q8_0",
                            prepare=prepare)
        stale = [existed for name, existed in self.calls if name == "Model.mmproj-Q8_0.gguf"]
        self.assertEqual(stale, [False])

    def test_f16_is_rejected_for_the_projector_quant(self):
        for quant in ("f16", "F16"):
            with self.subTest(quant=quant):
                with self.assertRaises(SystemExit):
                    self.run_conversion("--mmproj", "--mmproj-quant", quant)
                self.assertIn("--mmproj-quant", self.stderr.getvalue())

    def test_the_help_names_the_publishable_separator(self):
        result = subprocess.run([sys.executable, str(SCRIPT), "--help"],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0)
        self.assertIn("the published names need", result.stdout)
        self.assertIn("--file-separator .", conv.__doc__)


if __name__ == "__main__":
    unittest.main()
