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


class VenvTest(unittest.TestCase):
    """The conversion environment: the packages the converter imports."""

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.work = Path(tmp.name)
        self.commands = []

    def fake_run(self, cmd):
        cmd = [str(c) for c in cmd]
        self.commands.append(cmd)
        if cmd[1:3] == ["-m", "venv"]:
            Path(cmd[3]).mkdir(parents=True, exist_ok=True)

    def installs(self):
        return " ".join(" ".join(cmd) for cmd in self.commands if "install" in cmd)

    def test_the_converter_dependencies_are_installed(self):
        with mock.patch.object(conv, "run", self.fake_run):
            conv.venv_python(self.work)
        install = self.commands[-1]
        self.assertIn("install", install)
        installed = set(install[install.index("install") + 1:]) - {"-U"}
        self.assertEqual(installed, {"torch", "transformers", "huggingface_hub",
                                    "sentencepiece", "tqdm"})

    def test_the_marker_records_the_dependency_list(self):
        with mock.patch.object(conv, "run", self.fake_run):
            conv.venv_python(self.work)
        marker = (self.work / "venv" / ".deps-installed").read_text(encoding="utf-8")
        self.assertEqual(set(marker.split()), {"torch", "transformers", "huggingface_hub",
                                               "sentencepiece", "tqdm"})

    def test_a_venv_built_with_another_dependency_list_is_reinstalled(self):
        venv = self.work / "venv"
        venv.mkdir(parents=True)
        (venv / ".deps-installed").write_text("torch transformers huggingface_hub\n",
                                             encoding="utf-8")
        with mock.patch.object(conv, "run", self.fake_run):
            conv.venv_python(self.work)
        self.assertIn("sentencepiece", self.installs())

    def test_a_venv_with_the_current_dependency_list_is_reused(self):
        venv = self.work / "venv"
        venv.mkdir(parents=True)
        (venv / ".deps-installed").write_text("\n".join(conv.VENV_PACKAGES) + "\n",
                                             encoding="utf-8")
        with mock.patch.object(conv, "run", self.fake_run):
            conv.venv_python(self.work)
        self.assertEqual(self.commands, [])


class ConversionTest(unittest.TestCase):
    """The run itself: the artifacts it leaves behind and the fragment it writes."""

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.out = self.root / "out"
        self.fragment = self.root / "fragment.json"
        self.calls = []
        self.commands = []

    def run_conversion(self, *args, prepare=None):
        self.stdout = io.StringIO()
        self.stderr = io.StringIO()
        self.calls = []
        self.commands = []

        def fake_run(cmd):
            cmd = [str(c) for c in cmd]
            self.commands.append(cmd)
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

    def converter_calls(self):
        return [cmd for cmd in self.commands if "--outfile" in cmd]

    def quantize_calls(self):
        return [cmd for cmd in self.commands if cmd[0].endswith("llama-quantize")]

    def quantize_inputs(self):
        return [Path(cmd[1]).name for cmd in self.quantize_calls()]

    def test_the_f16_model_is_deleted_after_the_quantization(self):
        self.run_conversion("--quants", "q8_0")
        self.assertEqual(self.files(), ["Model-Q8_0.gguf"])
        self.assertNotIn("Model-f16.gguf", self.stdout.getvalue())

    def test_the_projector_quant_id_is_lowercased(self):
        self.run_conversion("--mmproj", "--mmproj-quant", "Q8_0", "--quants", "q8_0")
        doc = json.loads(self.fragment.read_text())
        self.assertEqual(doc["mmproj"]["id"], "q8_0")
        self.assertEqual(doc["mmproj"]["file"], "Model.mmproj-Q8_0.gguf")

    def test_the_projector_is_written_through_a_scratch_file(self):
        def prepare(out):
            (out / "Model.mmproj-Q8_0.gguf").write_bytes(b"stale")

        self.run_conversion("--mmproj", "--mmproj-quant", "q8_0", "--quants", "q8_0",
                            prepare=prepare)
        projector = [cmd for cmd in self.converter_calls() if "--mmproj" in cmd]
        scratch = Path(projector[0][projector[0].index("--outfile") + 1])
        self.assertEqual(scratch.name, "Model.mmproj-Q8_0.gguf.part")
        self.assertEqual((self.out / "Model.mmproj-Q8_0.gguf").read_bytes(), b"data")

    def test_the_converter_writes_the_quantized_projector_itself(self):
        self.run_conversion("--mmproj", "--mmproj-quant", "q8_0", "--quants", "q8_0")
        projector = [cmd for cmd in self.converter_calls() if "--mmproj" in cmd]
        self.assertEqual(len(projector), 1)
        self.assertEqual(projector[0][projector[0].index("--outtype") + 1], "q8_0")
        self.assertEqual(Path(projector[0][projector[0].index("--outfile") + 1]).name,
                         "Model.mmproj-Q8_0.gguf.part")
        self.assertEqual(self.quantize_inputs(), ["Model-f16.gguf.intermediate"])
        self.assertEqual(self.files(), ["Model-Q8_0.gguf", "Model.mmproj-Q8_0.gguf"])

    def test_the_one_pass_branch_removes_the_stale_f16_projector(self):
        def prepare(out):
            (out / "Model.mmproj-f16.gguf").write_bytes(b"stale")

        self.run_conversion("--mmproj", "--mmproj-quant", "q8_0", "--quants", "q8_0",
                            prepare=prepare)
        self.assertNotIn("Model.mmproj-f16.gguf", self.files())
        self.assertIn("Model.mmproj-Q8_0.gguf", self.files())

    def test_a_quant_the_converter_cannot_write_goes_through_the_quantizer(self):
        self.run_conversion("--mmproj", "--mmproj-quant", "q6_k", "--quants", "q8_0")
        projector = [cmd for cmd in self.converter_calls() if "--mmproj" in cmd]
        self.assertEqual(len(projector), 1)
        self.assertEqual(projector[0][projector[0].index("--outtype") + 1], "f16")
        self.assertIn("Model.mmproj-f16.gguf.intermediate", self.quantize_inputs())
        self.assertEqual(self.files(), ["Model-Q8_0.gguf", "Model.mmproj-Q6_K.gguf"])

    def test_the_ternary_projector_quants_go_through_the_quantizer(self):
        for quant in ("tq1_0", "tq2_0"):
            with self.subTest(quant=quant):
                self.run_conversion("--mmproj", "--mmproj-quant", quant, "--quants", "q8_0")
                projector = [cmd for cmd in self.converter_calls() if "--mmproj" in cmd]
                self.assertEqual(len(projector), 1)
                self.assertEqual(projector[0][projector[0].index("--outtype") + 1], "f16")
                self.assertIn("Model.mmproj-f16.gguf.intermediate", self.quantize_inputs())
                targets = [Path(cmd[2]).name for cmd in self.quantize_calls()]
                self.assertIn(f"Model.mmproj-{quant.upper()}.gguf.part", targets)
                doc = json.loads(self.fragment.read_text())
                self.assertEqual(doc["mmproj"]["id"], quant)

    def test_the_projector_stays_f16_without_a_quant(self):
        self.run_conversion("--mmproj", "--quants", "q8_0")
        projector = [cmd for cmd in self.converter_calls() if "--mmproj" in cmd]
        self.assertEqual(len(projector), 1)
        self.assertEqual(projector[0][projector[0].index("--outtype") + 1], "f16")
        self.assertEqual(self.quantize_inputs(), ["Model-f16.gguf.intermediate"])
        self.assertEqual(self.files(), ["Model-Q8_0.gguf", "Model.mmproj-f16.gguf"])
        doc = json.loads(self.fragment.read_text())
        self.assertEqual(doc["mmproj"]["id"], "f16")

    def test_the_model_quants_still_go_through_the_quantizer(self):
        self.run_conversion("--quants", "q8_0,q4_k_m")
        self.assertEqual(self.quantize_inputs(),
                         ["Model-f16.gguf.intermediate", "Model-f16.gguf.intermediate"])
        self.assertEqual([cmd[3] for cmd in self.quantize_calls()], ["Q8_0", "Q4_K_M"])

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

    def test_the_help_does_not_promise_an_f16_projector(self):
        result = subprocess.run([sys.executable, str(SCRIPT), "--help"],
                                capture_output=True, text=True)
        collapsed = " ".join(result.stdout.split())
        self.assertIn("--mmproj also convert the vision projector (f16 unless "
                      "--mmproj-quant names a quant)", collapsed)


class FailedRunTest(unittest.TestCase):
    """A run that fails leaves nothing publishable behind."""

    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.out = self.root / "out"
        self.fragment = self.root / "fragment.json"
        self.commands = []

    def files(self):
        if not self.out.is_dir():
            return []
        return sorted(path.name for path in self.out.iterdir())

    def converter_calls(self):
        return [cmd for cmd in self.commands if "--outfile" in cmd]

    def quantize_calls(self):
        return [cmd for cmd in self.commands if cmd[0].endswith("llama-quantize")]

    def run_conversion(self, *args, failing_quant=False, prepare=None):
        self.stdout = io.StringIO()
        self.stderr = io.StringIO()
        self.commands = []

        def fake_run(cmd):
            cmd = [str(c) for c in cmd]
            self.commands.append(cmd)
            if "--outfile" in cmd:
                target = Path(cmd[cmd.index("--outfile") + 1])
            else:
                target = Path(cmd[2])
            target.parent.mkdir(parents=True, exist_ok=True)
            if cmd[0].endswith("llama-quantize"):
                target.write_bytes(b"half a quant" if failing_quant else b"data")
                if failing_quant:
                    raise SystemExit("command failed (1): llama-quantize")
            else:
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

    def test_the_failed_command_is_the_quantizer(self):
        with self.assertRaises(SystemExit):
            self.run_conversion("--quants", "q8_0", failing_quant=True)
        self.assertTrue(self.converter_calls())
        self.assertTrue(self.quantize_calls())

    def test_a_failed_quantizer_leaves_no_file_under_the_published_name(self):
        with self.assertRaises(SystemExit):
            self.run_conversion("--quants", "q8_0", failing_quant=True)
        self.assertNotIn("Model-Q8_0.gguf", self.files())

    def test_a_failed_quantizer_leaves_no_intermediate_behind(self):
        with self.assertRaises(SystemExit):
            self.run_conversion("--quants", "q8_0", failing_quant=True)
        self.assertEqual(self.files(), [])

    def test_a_failed_quantizer_leaves_no_fragment(self):
        with self.assertRaises(SystemExit):
            self.run_conversion("--quants", "q8_0", failing_quant=True)
        self.assertFalse(self.fragment.exists())

    def test_a_failed_quantizer_does_not_touch_an_earlier_artifact(self):
        def prepare(out):
            (out / "Model-Q8_0.gguf").write_bytes(b"good")

        with self.assertRaises(SystemExit):
            self.run_conversion("--quants", "q8_0", failing_quant=True, prepare=prepare)
        self.assertEqual((self.out / "Model-Q8_0.gguf").read_bytes(), b"good")

    def test_a_failed_run_leaves_the_files_of_an_earlier_run_alone(self):
        def prepare(out):
            (out / "Model.mmproj-f16.gguf").write_bytes(b"published projector")
            (out / "Model-F16.gguf").write_bytes(b"published f16")

        with self.assertRaises(SystemExit):
            self.run_conversion("--mmproj", "--mmproj-quant", "q6_k", "--quants", "q8_0",
                                failing_quant=True, prepare=prepare)
        self.assertEqual(self.files(), ["Model-F16.gguf", "Model.mmproj-f16.gguf"])
        self.assertEqual((self.out / "Model.mmproj-f16.gguf").read_bytes(), b"published projector")
        self.assertEqual((self.out / "Model-F16.gguf").read_bytes(), b"published f16")

    def test_a_failed_run_leaves_no_stale_projector(self):
        def prepare(out):
            (out / "Model.mmproj-f16.gguf").write_bytes(b"stale")

        with self.assertRaises(SystemExit):
            self.run_conversion("--mmproj", "--mmproj-quant", "q8_0", "--quants", "q8_0",
                                failing_quant=True, prepare=prepare)
        self.assertNotIn("Model.mmproj-f16.gguf", self.files())

    def test_an_empty_quant_list_is_refused(self):
        with self.assertRaises(SystemExit) as raised:
            self.run_conversion("--quants", "")
        self.assertNotEqual(raised.exception.code, 0)
        self.assertIn("--quants", self.stderr.getvalue())

    def test_an_empty_quant_list_is_refused_before_the_conversion_starts(self):
        with self.assertRaises(SystemExit):
            self.run_conversion("--quants", ",")
        self.assertEqual(self.commands, [])
        self.assertEqual(self.files(), [])


if __name__ == "__main__":
    unittest.main()
