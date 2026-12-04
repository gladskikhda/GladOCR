# Model Artifact Provenance Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The release installs MinerU from an artifact the project converted and published itself, and every shipped model profile pins the revision and the digest of every file it installs.

**Architecture:** The conversion pipeline already exists (`scripts/convert-hf-gguf.py`); the work is to extend it with a quantized projector and a configurable file naming, run it for the vendor's MinerU weights, publish the result under the project's own Hub repository, and point the profile at it with pinned digests. The install path needs no change — `ModelInstallTransaction::expectedShaFor` already prefers a profile's digest over the repository's LFS oid. The provenance of an artifact (source weights, converter, publisher) travels in the profile and reaches the models window.

**Tech Stack:** Python 3 (maintainer scripts, stdlib only), CMake/Qt 6/C++ (the app), Hugging Face Hub REST API, llama.cpp (`convert_hf_to_gguf.py` + `llama-quantize`).

**Design:** `docs/superpowers/specs/2026-12-04-model-artifact-provenance-design.md` (English) and `…-design.ru.md` (Russian). Every task below implements a section of it.

## Global Constraints

- The design spec is the authority: `docs/superpowers/specs/2026-12-04-model-artifact-provenance-design.md`.
- **The source weights**: `opendatalab/MinerU2.5-Pro-2605-1.2B`, revision `08aaea840498d49ce16247b6263196cf02814885`, Apache-2.0. `model.safetensors` sha256 `abf8681ca63b8dec7b67de257af47b821f179442f72998d0696ae2ed9232a5f0` (2 312 126 640 B); `tokenizer.json` sha256 `dceac5fc54a795ee7570d17902b47bd05412dc2afa62bdf325c3f97fcb5b87fe` (11 423 550 B). A digest that does not match is a hard stop, not a warning.
- **The published repository**: `gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF` — one string in `resources/profiles/models/mineru.json`; a different account changes that one line. The account is the Hub user `gladskikh` (Dmitrii Gladskikh); the id this plan first named, `gladskikhda/…`, is the project's **GitHub** organization and does not exist on the Hub (the API answers 404 for the user, and the creation answers 403 for the namespace).
- **The converter**: llama.cpp `b4000` (the profile's `minBuild`), so the artifact loads on every runtime the profile admits. If the converter at `b4000` cannot read this 2026 checkpoint, the tag moves up and `minBuild` moves with it; the tag used is recorded in the provenance block.
- **The published set**: the five quants `q8_0`, `q6_k`, `q5_k_m`, `q4_k_m`, `q3_k_m` and one projector `q8_0`. The file names are `MinerU2.5-Pro-2605-1.2B.<QUANT>.gguf` and `MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf` — the profile keeps the names it has today.
- **Nothing changes in the app**: the runtime, the four tasks, the parsers, the roles and the launch flags stay as they are. MinerU keeps `layout` (default) and `blockRecognition` (default), the parser stays `mineru-layout`, and `--special` stays in the launch layer.
- **Everything the work writes stays inside the repository.** The conversion work goes to `tmp/convert-mineru/` (the repo's `tmp/` is the staging area) and the pinning script rewrites the profiles in place. The one exception is the app's own install (Task 9): it downloads the model into the app's models directory, which is where the app keeps its models.
- **Build and test**: `cmake --build build -j 8` and `ctest --test-dir build`; `scripts/check.sh` is the full gate (it runs the format check and `qmllint` too).
- **C++ comments**: only where the code cannot be understood from the surrounding context — never a restatement of the code (AGENTS.md rule 7).
- **QML**: sizes come from `Theme.*`; no hardcoded font or icon sizes (AGENTS.md rule 6).
- **Documents are bilingual**: the English file first, the `.ru.md` mirror second. The new ADR is **364**.
- The model profiles are machine-rewritten from now on (Task 5): the rewrite uses `json.dumps(indent=2, ensure_ascii=False)` plus a trailing newline. That formatting change is expected in the same diff as the pinned values: the arrays keep one element per line, indented — the element is not put on the array's line.

---

### Task 1: The conversion script quantizes the projector and names the files

The script converts a checkpoint, quantizes it and prints the profile fragment. Two things are missing: the projector comes out in f16 only (the profile needs a Q8_0 projector, or the download grows by 700 MB), and the file names do not match the ones the profile carries (`name-QUANT.gguf` and `mmproj-name-f16.gguf` against `name.QUANT.gguf` and `name.mmproj-QUANT.gguf`).

**Files:**
- Modify: `scripts/convert-hf-gguf.py`
- Create: `scripts/tests/test_convert_hf_gguf.py`

**Interfaces:**
- Consumes: nothing (the first task).
- Produces:
  - `quant_file_name(name: str, quant: str, separator: str = "-") -> str`
  - `mmproj_file_name(name: str, quant: str | None = None) -> str`
  - `fragment(quants: list[tuple[str, Path]], mmproj: tuple[str, Path] | None = None) -> str`
  - CLI: `--file-separator SEP` (default `-`), `--mmproj-quant QUANT` (default empty = the projector stays f16)

- [ ] **Step 1: Write the failing test**

Create `scripts/tests/test_convert_hf_gguf.py`:

```python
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
```

- [ ] **Step 2: Run the test to verify it fails**

Run: `python3 -m unittest discover -s scripts/tests -v`
Expected: FAIL with `AttributeError: module 'convert_hf_gguf' has no attribute 'quant_file_name'`.

- [ ] **Step 3: Implement the naming and the fragment**

In `scripts/convert-hf-gguf.py`, replace the `quantize()` and `fragment()` functions and add the two naming helpers:

```python
def quant_file_name(name, quant, separator="-"):
    return f"{name}{separator}{quant.upper()}.gguf"


def mmproj_file_name(name, quant=None):
    if not quant:
        return f"{name}.mmproj-f16.gguf"
    return f"{name}.mmproj-{quant.upper()}.gguf"


def produce(target, command):
    """Write `target` through a scratch file: the name it is published under appears only when the command succeeds."""
    scratch = target.with_name(target.name + ".part")
    if scratch.exists():
        scratch.unlink()
    try:
        run(command(scratch))
        scratch.replace(target)
    finally:
        if scratch.exists():
            scratch.unlink()


def intermediate(path):
    """The name an intermediate carries: no published artifact carries it, so a failed run may remove it."""
    return path.with_name(path.name + ".intermediate")


def discard_intermediates(out, name):
    """The intermediates of a failed run: they are no artifacts and must not be published."""
    for path in (intermediate(out / f"{name}-f16.gguf"),
                 intermediate(out / mmproj_file_name(name))):
        if path.exists():
            path.unlink()


def quantize(quantize_bin, model_f16, quants, out, name, separator="-"):
    files = []
    for quant in quants:
        target = out / quant_file_name(name, quant, separator)
        produce(target, lambda scratch, quant=quant: [str(quantize_bin), str(model_f16),
                                                      str(scratch), quant.upper()])
        files.append((quant, target))
    return files


def fragment(quants, mmproj=None):
    doc = {"quants": [{"id": q, "file": p.name, "sha256": digest(p), "sizeBytes": p.stat().st_size}
                      for q, p in quants]}
    if mmproj is not None:
        quant_id, path = mmproj
        doc["mmproj"] = {"id": quant_id, "file": path.name, "sha256": digest(path),
                         "sizeBytes": path.stat().st_size,
                         "_note": "Mandatory: without the projector the model sees no image."}
    return json.dumps(doc, indent=2, ensure_ascii=False)
```

Every artifact is written through a scratch file and renamed onto its
published name only when the command succeeds: a failed step leaves no file
under the published name and no partial file under any name, and the
artifacts of an earlier successful run stay untouched. The intermediates — the
f16 model and, when a projector quant is asked for, the f16 projector it is
quantized from — carry a name no published artifact can carry, so a failed
run removes the files it made and nothing else: a glob over the output
directory publishes artifacts only.

The projector is quantized by the **converter** (`--outtype q8_0`), not by
`llama-quantize`: the vision patch-embedding tensor is 14×14 and llama.cpp's
quantizer refuses it ("tensor cols 14 x 14 are not divisible by 32, required
for q8_0"), while the converter keeps that tensor in F32 and quantizes the
rest. So `convert()` writes the projector in one pass, and the f16 projector
it supersedes goes away:

```python
def convert(py, llamacpp, model_dir, out, name, with_mmproj, draft_dir, mmproj_quant=""):
    script = llamacpp / "convert_hf_to_gguf.py"
    made = {}
    model_f16 = intermediate(out / f"{name}-f16.gguf")
    produce(model_f16, lambda scratch: [str(py), str(script), "--outfile", str(scratch),
                                        "--outtype", "f16", str(model_dir)])
    made["model_f16"] = model_f16
    if with_mmproj:
        if mmproj_quant.lower() in CONVERTER_QUANTS:
            target = out / mmproj_file_name(name, mmproj_quant)
            produce(target, lambda scratch: [str(py), str(script), "--outfile", str(scratch),
                                             "--outtype", mmproj_quant.lower(),
                                             "--mmproj", str(model_dir)])
            stale = out / mmproj_file_name(name)
            if stale.exists():
                stale.unlink()
            made["mmproj"] = (mmproj_quant.lower(), target)
        else:
            mmproj = out / mmproj_file_name(name)
            if mmproj_quant:
                mmproj = intermediate(mmproj)
            produce(mmproj, lambda scratch: [str(py), str(script), "--outfile", str(scratch),
                                             "--outtype", "f16", "--mmproj", str(model_dir)])
            made["mmproj_f16"] = mmproj
    if draft_dir:
        draft = out / f"{name}-draft-bf16.gguf"
        produce(draft, lambda scratch: [str(py), str(script), "--outfile", str(scratch),
                                        "--outtype", "bf16", "--target-model-dir", str(model_dir),
                                        str(model_dir / draft_dir)])
        made["draft"] = draft
    return made
```

In `main()`, add the two options and wire them:

```python
    parser.add_argument("--file-separator", default="-",
                        help="separator between the model name and the quant token (default -)")
    parser.add_argument("--mmproj-quant", default="",
                        help="quantize the projector to this quant (default: keep it f16)")
    parser.add_argument("--fragment-out", default="",
                        help="write the profile fragment to this file")
```

```python
    requested = [quant.strip() for quant in args.quants.split(",") if quant.strip()]
    if not requested:
        parser.error("--quants is empty: a run must produce at least one quant")

    try:
        made = convert(py, llamacpp, model_dir, out, name, args.mmproj, args.draft,
                       args.mmproj_quant)
        quant_bin = ensure_quantize(llamacpp)
        quants = quantize(quant_bin, made["model_f16"], requested, out, name,
                          args.file_separator)
        made["model_f16"].unlink()

        mmproj = None
        if "mmproj" in made:
            mmproj = made["mmproj"]
        elif "mmproj_f16" in made:
            if args.mmproj_quant:
                target = out / mmproj_file_name(name, args.mmproj_quant)
                produce(target, lambda scratch: [str(quant_bin), str(made["mmproj_f16"]),
                                                 str(scratch), args.mmproj_quant.upper()])
                made["mmproj_f16"].unlink()
                mmproj = (args.mmproj_quant.lower(), target)
            else:
                mmproj = ("f16", made["mmproj_f16"])
    except (Exception, SystemExit):
        discard_intermediates(out, name)
        raise
```

and the final print:

```python
    text = fragment(quants, mmproj)
    print("\nProfile fragment (merge into resources/profiles/models/<id>.json → files):")
    print(text)
    if args.fragment_out:
        Path(args.fragment_out).write_text(text + "\n", encoding="utf-8")
```

- [ ] **Step 4: Run the test to verify it passes**

Run: `python3 -m unittest discover -s scripts/tests -v`
Expected: PASS (29 tests in the conversion script's file; 33 over `scripts/tests`).

- [ ] **Step 5: Commit**

```bash
git add scripts/convert-hf-gguf.py scripts/tests/test_convert_hf_gguf.py
git commit -m "feat: the conversion script quantizes the projector"
```

---

### Task 2: The conversion of MinerU

The weights are the vendor's, the quantizer is llama.cpp's, the digests are the profile's. This task produces the artifact and the numbers Task 4 writes into the profile.

**Files:**
- Create (build output, not committed): `tmp/convert-mineru/out/*`, `tmp/convert-mineru/fragment.json`, `tmp/convert-mineru/second-run/`

**Interfaces:**
- Consumes: the script from Task 1 (`--file-separator`, `--mmproj-quant`).
- Produces: the six published files with their digests (`tmp/convert-mineru/fragment.json`), the converter tag that worked, and the determinism verdict.

- [ ] **Step 1: Run the conversion**

```sh
scripts/convert-hf-gguf.py opendatalab/MinerU2.5-Pro-2605-1.2B \
  --revision 08aaea840498d49ce16247b6263196cf02814885 \
  --mmproj --mmproj-quant q8_0 \
  --quants q8_0,q6_k,q5_k_m,q4_k_m,q3_k_m \
  --name MinerU2.5-Pro-2605-1.2B \
  --file-separator . \
  --llamacpp-ref b4000 \
  --work tmp/convert-mineru \
  --out tmp/convert-mineru/out
```

Expected: six files in `tmp/convert-mineru/out/` — `MinerU2.5-Pro-2605-1.2B.Q8_0.gguf`, `…Q6_K.gguf`, `…Q5_K_M.gguf`, `…Q4_K_M.gguf`, `…Q3_K_M.gguf` and `MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf` — and the profile fragment on stdout.

If the converter at `b4000` fails on this checkpoint (an unsupported config field, a missing tensor), run the same command with the next tag (`b4100`, `b4200`, …) until it succeeds, and **raise `minBuild` in `resources/profiles/models/mineru.json` to that tag** — the profile's `minBuild` must not promise a runtime older than the converter. Record the tag that worked; Task 4 writes it into the provenance block.

- [ ] **Step 2: Check the source weights' digests**

The script's download verifies the files against the digests the repository publishes; this step confirms them against the values the vendor published for this revision:

```sh
python3 - <<'PY'
import hashlib, pathlib
expected = {
    "model.safetensors": "abf8681ca63b8dec7b67de257af47b821f179442f72998d0696ae2ed9232a5f0",
    "tokenizer.json": "dceac5fc54a795ee7570d17902b47bd05412dc2afa62bdf325c3f97fcb5b87fe",
}
root = pathlib.Path("tmp/convert-mineru/model")
for name, want in expected.items():
    h = hashlib.sha256()
    with (root / name).open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    got = h.hexdigest()
    print(name, got, "OK" if got == want else "MISMATCH")
    if got != want:
        raise SystemExit(f"{name} does not match the published digest")
PY
```

Expected: `model.safetensors … OK`, `tokenizer.json … OK`. A mismatch stops the task: the work directory is deleted and the conversion is not published.

- [ ] **Step 3: Save the fragment**

The rerun is cheap: the script caches the download and the venv, and every
conversion re-runs.

```sh
scripts/convert-hf-gguf.py opendatalab/MinerU2.5-Pro-2605-1.2B \
  --revision 08aaea840498d49ce16247b6263196cf02814885 \
  --mmproj --mmproj-quant q8_0 \
  --quants q8_0,q6_k,q5_k_m,q4_k_m,q3_k_m \
  --name MinerU2.5-Pro-2605-1.2B \
  --file-separator . \
  --llamacpp-ref b4000 \
  --work tmp/convert-mineru \
  --out tmp/convert-mineru/out \
  --fragment-out tmp/convert-mineru/fragment.json
```

The fragment's `quants` and `mmproj` blocks carry the ids, the file names, the sha256 and the sizes that Task 4 writes into the profile.

- [ ] **Step 4: Check that the conversion is reproducible**

```sh
scripts/convert-hf-gguf.py opendatalab/MinerU2.5-Pro-2605-1.2B \
  --revision 08aaea840498d49ce16247b6263196cf02814885 \
  --mmproj --mmproj-quant q8_0 \
  --quants q8_0 \
  --name MinerU2.5-Pro-2605-1.2B \
  --file-separator . \
  --llamacpp-ref b4000 \
  --work tmp/convert-mineru-second \
  --out tmp/convert-mineru-second/out \
  --fragment-out tmp/convert-mineru-second/fragment.json
diff <(python3 -c "import json;d=json.load(open('tmp/convert-mineru/fragment.json'));print(d['quants'][0]['sha256'])") \
     <(python3 -c "import json;d=json.load(open('tmp/convert-mineru-second/fragment.json'));print(d['quants'][0]['sha256'])")
```

Expected: no output — the two runs agree on the Q8_0 digest. If they differ, the artifact is still pinned by its digest (Task 4), and the reproducibility claim in the docs is "this recipe plus these digests" — note that in the task's report to the reviewer.

- [ ] **Step 5: Report the numbers**

Report to the reviewer: the six file names with their sizes and digests, the converter tag that worked, the determinism verdict, and whether `minBuild` had to rise.

---

### Task 3: The publication

**Files:**
- Create (outside the repository): the Hub repository `gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF` with the six files.

**Interfaces:**
- Consumes: the six files from Task 2.
- Produces: the commit sha of the published artifacts and the digests the Hub publishes for them — both go into the profile in Task 4.

- [ ] **Step 1: Create the repository**

```sh
hf repos create gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF --repo-type model --private
```

`--private` first: the repository becomes public in Step 5, after the digests are checked. (On a hub that has no private repositories, drop the flag.)

- [ ] **Step 2: Upload the six files in one commit**

```sh
cd tmp/convert-mineru/out
hf upload gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF "*.gguf"
```

The CLI takes one path with wildcards, not six paths, and the path in the repository is the file's path relative to the directory the command runs in — so the command runs in the directory that holds the six files and they land at the repository's root. One commit: the profile pins one revision, and a commit that holds all six files is what the revision names.

- [ ] **Step 3: Read the commit sha and the published digests**

```sh
curl -s https://huggingface.co/api/models/gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF \
  | python3 -c "import json,sys;print(json.load(sys.stdin)['sha'])"
```

Expected: a 40-character commit sha. The same sha goes into `files.revision` in Task 4.

- [ ] **Step 4: Check that the published digests are the ones of Task 2**

```sh
curl -s "https://huggingface.co/api/models/gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF/tree/main?recursive=true" \
  | python3 -c "
import json, sys
tree = json.load(sys.stdin)
for f in tree:
    lfs = f.get('lfs') or {}
    print(f\"{f.get('path'):48s} {f.get('size'):>12} {lfs.get('oid', '-')}\")
"
```

Expected: six `.gguf` files whose LFS oids equal the sha256 values of `tmp/convert-mineru/fragment.json`. A mismatch means the upload changed the bytes — stop and re-upload.

- [ ] **Step 5: Make the repository public**

```sh
hf repos settings gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF --public --type model
```

Set the visibility to public. The app downloads without a token, so a private repository would need the user's Hub token for the install — that is a decision for the maintainer, not a default.

- [ ] **Step 6: Report**

Report the commit sha and the six digests to the reviewer.

---

### Task 4: The MinerU profile points at our own artifact

**Files:**
- Modify: `resources/profiles/models/mineru.json`
- Modify: `tests/test_model_preset_catalog.cpp`

**Interfaces:**
- Consumes: the commit sha and the digests from Task 3, the fragment from Task 2.
- Produces: `ModelProfiles::Profile::files` with `repo`, `revision`, and a `sha256` per file — the shape every later task (the pinning rule, the provenance, the docs) builds on.

- [ ] **Step 1: Write the failing test**

Add the slot to `tests/test_model_preset_catalog.cpp`:

```cpp
    void mineruPinsItsOwnArtifact();
```

and the implementation:

```cpp
void TestModelPresetCatalog::mineruPinsItsOwnArtifact()
{
    const ModelProfiles::Profile *profile = ModelProfiles::findBuiltIn("mineru");
    QVERIFY(profile);
    QCOMPARE(profile->files.repo, QStringLiteral("gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF"));
    QCOMPARE(profile->files.revision.size(), 40);
    QVERIFY(!profile->files.quants.isEmpty());
    for (const ModelProfiles::Quant &quant : profile->files.quants) {
        QVERIFY2(!quant.sha256.isEmpty(), qPrintable(quant.file));
        QCOMPARE(quant.sha256.size(), 64);
        QVERIFY(quant.sizeBytes > 0);
    }
    QCOMPARE(profile->files.mmproj.id, QStringLiteral("q8_0"));
    QCOMPARE(profile->files.mmproj.sha256.size(), 64);
    QVERIFY(profile->files.mmproj.sizeBytes > 0);
}
```

- [ ] **Step 2: Run the test to verify it fails**

Run: `cmake --build build -j 8 --target test_model_preset_catalog && ctest --test-dir build -R test_model_preset_catalog --output-on-failure`
Expected: FAIL — `files.revision` is empty and no quant carries a digest.

- [ ] **Step 3: Write the profile**

The values come from the fragment of Task 2 and the commit sha of Task 3 — read them, do not type them from memory:

```sh
python3 -c "
import json
d = json.load(open('tmp/convert-mineru/fragment.json'))
print(json.dumps(d['quants'], indent=2))
print(json.dumps(d['mmproj'], indent=2))
"
```

In `resources/profiles/models/mineru.json`, replace the `files` block with those values and the commit sha of Task 3:

```json
  "files": {
    "repo": "gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF",
    "revision": "<the commit sha of Task 3>",
    "quants": [
      {
        "id": "q8_0",
        "file": "MinerU2.5-Pro-2605-1.2B.Q8_0.gguf",
        "sha256": "<the digest of the fragment>",
        "sizeBytes": 531066976
      }
    ],
    "mmproj": {
      "id": "q8_0",
      "file": "MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf",
      "sha256": "<the digest of the fragment>",
      "sizeBytes": 709409600
    }
  },
```

Every quant of the profile carries its own entry — the five ids of the fragment (`q8_0`, `q6_k`, `q5_k_m`, `q4_k_m`, `q3_k_m`) with the file names, digests and sizes the fragment carries. The sizes are the ones **our** conversion produced; they may differ from the numbers the profile had before.

The profile's `minBuild` rises with the converter: the artifact was converted with the
llama.cpp tag of Task 2 (`b8100` — the first tag whose `llama-quantize` knows the `clip`
architecture of a multimodal projector), and a profile must not promise a runtime older
than the converter that produced its artifact. The profile's `minBuild` becomes that tag.

The profile also carries the provenance of the artifact — the weights it was converted
from, the converter and the repository that publishes the result:

```json
  "provenance": {
    "source": {
      "repo": "opendatalab/MinerU2.5-Pro-2605-1.2B",
      "revision": "08aaea840498d49ce16247b6263196cf02814885",
      "license": "Apache-2.0",
      "weightsSha256": "abf8681ca63b8dec7b67de257af47b821f179442f72998d0696ae2ed9232a5f0"
    },
    "converter": {
      "tool": "llama.cpp",
      "ref": "<the tag that worked, Task 2>",
      "script": "scripts/convert-hf-gguf.py"
    },    "published": {
      "repo": "gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF",
      "revision": "<the commit sha of Task 3>"
    }
  },
```

The `published` block names the same repository and revision as `files` — the profile's
artifact and its provenance must not drift apart. Extend the test of step 1 with the
shipped profile:

```cpp
    QCOMPARE(profile->provenance.sourceRepo, QStringLiteral("opendatalab/MinerU2.5-Pro-2605-1.2B"));
    QCOMPARE(profile->provenance.sourceRevision.size(), 40);
    QCOMPARE(profile->provenance.sourceLicense, QStringLiteral("Apache-2.0"));
    QCOMPARE(profile->provenance.sourceWeightsSha256.size(), 64);
    QCOMPARE(profile->provenance.converterTool, QStringLiteral("llama.cpp"));
    QVERIFY(!profile->provenance.converterRef.isEmpty());
    QCOMPARE(profile->provenance.publishedRepo, profile->files.repo);
    QCOMPARE(profile->provenance.publishedRevision, profile->files.revision);
```

- [ ] **Step 4: Run the test to verify it passes**

Run: `cmake --build build -j 8 --target test_model_preset_catalog && ctest --test-dir build -R test_model_preset_catalog --output-on-failure`
Expected: PASS.

- [ ] **Step 5: Run the whole suite**

Run: `cmake --build build -j 8 && ctest --test-dir build --output-on-failure`
Expected: all tests pass. The install path reads `files.revision` as the pinned commit and the profile's digest as the expected one — no code change was needed for that.

- [ ] **Step 6: Commit**

```bash
git add resources/profiles/models/mineru.json tests/test_model_preset_catalog.cpp
git commit -m "feat: MinerU installs the artifact the project converted"
```

---

### Task 5: Every shipped profile pins its artifact

The other eight profiles pin nothing: the revision is empty and the digests are empty, so the installer checks the file against the repository's own LFS oid — the bytes match whatever the repository holds now, and a replaced file passes. The rule is the same for a model the project converts and a model a community packs: the profile names the commit and the digest of every file it installs.

**Files:**
- Create: `scripts/pin-model-artifacts.py`
- Create: `scripts/tests/test_pin_model_artifacts.py`
- Modify: `resources/profiles/models/*.json` (the eight other profiles)
- Modify: `tests/test_model_preset_catalog.cpp`

**Interfaces:**
- Consumes: the Hub API — `https://huggingface.co/api/models/{repo}` (the head sha) and `https://huggingface.co/api/models/{repo}/tree/{sha}?recursive=true` (the files and their LFS oids).
- Produces:
  - `pin_profile(data: dict, revision: str, entries: list[dict]) -> tuple[bool, list[str]]` — fills the empty pins of one profile, returns whether it changed anything and the files the repository does not hold. The tree entries are the API's objects: `{"path": …, "size": …, "lfs": {"oid": …}}`. The revision is the one the profile names; the head is consulted only when the profile names none, so a digest can never belong to a commit the profile does not pin.

- [ ] **Step 1: Write the failing test**

Create `scripts/tests/test_pin_model_artifacts.py`:

```python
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
```

- [ ] **Step 2: Run the test to verify it fails**

Run: `python3 -m unittest discover -s scripts/tests -v`
Expected: FAIL — `scripts/pin-model-artifacts.py` does not exist.

- [ ] **Step 3: Implement the script**

Create `scripts/pin-model-artifacts.py`:

```python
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
        leaf = quant.get("file", "").split("/")[-1]
        if quant.get("sha256"):
            continue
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
        leaf = block["file"].split("/")[-1]
        if block.get("sha256"):
            continue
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

        head = head_sha(repo)
        if not head:
            failures.append(f"{profile_id}: could not resolve the head of {repo}")
            continue
        revision = files.get("revision") or head
        missing = pin_profile(data, revision, tree(repo, revision))[1]
        for name in missing:
            failures.append(f"{profile_id}: the repository holds no {name}")

        if not args.check:
            path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        print(f"{profile_id}: {repo} @ {head}{'' if args.check else ' (written)'}")

    for failure in failures:
        print(failure, file=sys.stderr)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
```

- [ ] **Step 4: Run the test to verify it passes**

Run: `python3 -m unittest discover -s scripts/tests -v`
Expected: PASS (33 tests over `scripts/tests`: 29 in the conversion script's file, 4 in the pinning tool's).

- [ ] **Step 5: Pin the profiles**

```sh
scripts/pin-model-artifacts.py --check
```

Expected: the report of what is unpinned and no file written. Then:

```sh
scripts/pin-model-artifacts.py
```

Expected: every profile with files reports its repository and the head sha; no failures.

The MinerU profile is pinned here as well, against the repository it names today — the
brief's own test (step 7) asks every shipped profile to pin its artifact, and a profile
that names no digest is the one hole that test must close. Task 4 replaces the MinerU
values with the project's own repository and the digests of the published artifact; the
pin written here is the interim state, and it is already better than an unpinned
profile: the artifact is frozen and verified.

- [ ] **Step 6: Check the diff**

```sh
git diff --stat resources/profiles/models/
git diff resources/profiles/models/
```

Expected: the diff shows the `revision` and the `sha256` values, plus the machine-written format of the profiles (one array element per line, indented). Nothing else may change.

- [ ] **Step 7: Write the failing test for the whole catalog**

Add the slot to `tests/test_model_preset_catalog.cpp`:

```cpp
    void everyShippedProfilePinsItsArtifact();
```

and the implementation:

```cpp
void TestModelPresetCatalog::everyShippedProfilePinsItsArtifact()
{
    for (const ModelProfiles::Profile &profile : ModelProfiles::instance()) {
        if (profile.files.repo.isEmpty())
            continue;
        QVERIFY2(!profile.files.revision.isEmpty(), qPrintable(profile.id));
        QCOMPARE(profile.files.revision.size(), 40);
        QVERIFY(!profile.files.quants.isEmpty());
        for (const ModelProfiles::Quant &quant : profile.files.quants) {
            QVERIFY2(!quant.sha256.isEmpty(), qPrintable(profile.id + ": " + quant.file));
            QCOMPARE(quant.sha256.size(), 64);
        }
        if (!profile.files.mmproj.file.isEmpty())
            QCOMPARE(profile.files.mmproj.sha256.size(), 64);
        if (!profile.files.mtp.file.isEmpty())
            QCOMPARE(profile.files.mtp.sha256.size(), 64);
    }
}
```

- [ ] **Step 8: Run the test to verify it passes**

Run: `cmake --build build -j 8 --target test_model_preset_catalog && ctest --test-dir build -R test_model_preset_catalog --output-on-failure`
Expected: PASS. (It fails if Task 5's step 5 missed a profile — that is the point of the test.)

- [ ] **Step 9: Run the whole suite**

Run: `cmake --build build -j 8 && ctest --test-dir build --output-on-failure`
Expected: all tests pass.

- [ ] **Step 10: Commit**

```bash
git add scripts/pin-model-artifacts.py scripts/tests/test_pin_model_artifacts.py resources/profiles/models/ tests/test_model_preset_catalog.cpp
git commit -m "feat: every shipped profile pins its artifact"
```

---

### Task 6: The provenance reaches the models window

A user who picks a model should see where the file comes from: the vendor's weights, the license, and that the artifact is the project's own conversion. The provenance travels in the profile and reaches the list of models.

**Files:**
- Modify: `src/core/ModelProfiles.h`
- Modify: `src/core/ModelProfiles.cpp`
- Modify: `src/runtime/ModelQuantModel.h`
- Modify: `src/runtime/ModelQuantModel.cpp`
- Modify: `src/qml/Common/TaskModelsTable.qml`
- Modify: `resources/profiles/models/mineru.json`
- Modify: `tests/test_model_preset_catalog.cpp`

**Interfaces:**
- Consumes: the profile's `provenance` block (the shape of the design spec §6).
- Produces:
  - `ModelProfiles::Provenance` with the fields `sourceRepo`, `sourceRevision`, `sourceLicense`, `sourceWeightsSha256`, `converterTool`, `converterRef`, `converterScript`, `publishedRepo`, `publishedRevision`; `Profile::provenance` holds it.
  - `static QString ModelProfiles::provenanceLine(const Profile &profile);` — the one-line text the list shows, empty when the profile carries no provenance.
  - `ModelQuantModel::Row::provenance` and the role `ModelQuantModel::ProvenanceRole` (the role name `"provenance"`).

- [ ] **Step 1: Write the failing test**

Add the slot to `tests/test_model_preset_catalog.cpp`:

```cpp
    void provenanceLineNamesTheSourceAndTheConverter();
```

and the implementation:

```cpp
void TestModelPresetCatalog::provenanceLineNamesTheSourceAndTheConverter()
{
    ModelProfiles::Profile profile;
    profile.provenance.sourceRepo = QStringLiteral("opendatalab/MinerU2.5-Pro-2605-1.2B");
    profile.provenance.sourceLicense = QStringLiteral("Apache-2.0");
    profile.provenance.converterTool = QStringLiteral("llama.cpp");
    profile.provenance.converterRef = QStringLiteral("b4000");

    const QString line = ModelProfiles::provenanceLine(profile);
    QVERIFY(line.contains(QStringLiteral("opendatalab/MinerU2.5-Pro-2605-1.2B")));
    QVERIFY(line.contains(QStringLiteral("Apache-2.0")));
    QVERIFY(line.contains(QStringLiteral("llama.cpp")));
    QVERIFY(line.contains(QStringLiteral("b4000")));

    ModelProfiles::Profile bare;
    QVERIFY(ModelProfiles::provenanceLine(bare).isEmpty());
}
```

The shipped profile's own provenance block arrives with the artifact (Task 4): until the
artifact is published, the profile names a repository the project did not convert, and a
provenance block claiming otherwise would be a false statement in a release document.

- [ ] **Step 2: Run the test to verify it fails**

Run: `cmake --build build -j 8 --target test_model_preset_catalog && ctest --test-dir build -R test_model_preset_catalog --output-on-failure`
Expected: FAIL — `Profile` has no `provenance` field (the compiler stops first).

- [ ] **Step 3: Add the struct to the schema**

In `src/core/ModelProfiles.h`, above `struct Profile`:

```cpp
    // Where an artifact comes from: the weights it was converted from, the
    // tool that converted them and the repository that publishes the result.
    // A profile without it says nothing about its artifact.
    struct Provenance {
        QString sourceRepo;
        QString sourceRevision;
        QString sourceLicense;
        QString sourceWeightsSha256;
        QString converterTool;
        QString converterRef;
        QString converterScript;
        QString publishedRepo;
        QString publishedRevision;

        bool isEmpty() const { return sourceRepo.isEmpty() && converterTool.isEmpty(); }
    };
```

and in `struct Profile`:

```cpp
        Provenance provenance;
```

- [ ] **Step 4: Parse it**

In `src/core/ModelProfiles.cpp`, in the function that reads a profile, after the `files` block:

```cpp
    const QJsonObject provenance = object.value(QStringLiteral("provenance")).toObject();
    const QJsonObject source = provenance.value(QStringLiteral("source")).toObject();
    const QJsonObject converter = provenance.value(QStringLiteral("converter")).toObject();
    const QJsonObject published = provenance.value(QStringLiteral("published")).toObject();
    profile.provenance.sourceRepo = source.value(QStringLiteral("repo")).toString();
    profile.provenance.sourceRevision = source.value(QStringLiteral("revision")).toString();
    profile.provenance.sourceLicense = source.value(QStringLiteral("license")).toString();
    profile.provenance.sourceWeightsSha256 = source.value(QStringLiteral("weightsSha256")).toString();
    profile.provenance.converterTool = converter.value(QStringLiteral("tool")).toString();
    profile.provenance.converterRef = converter.value(QStringLiteral("ref")).toString();
    profile.provenance.converterScript = converter.value(QStringLiteral("script")).toString();
    profile.provenance.publishedRepo = published.value(QStringLiteral("repo")).toString();
    profile.provenance.publishedRevision = published.value(QStringLiteral("revision")).toString();
```

- [ ] **Step 5: Add the one-line text**

In `src/core/ModelProfiles.h`, next to the other static helpers:

```cpp
    // The line the model list shows under the model's name: where the weights
    // come from, under which license, and that the artifact is the project's
    // own conversion. Empty when the profile says nothing about its origin.
    static QString provenanceLine(const Profile &profile);
```

and in `src/core/ModelProfiles.cpp`:

```cpp
QString ModelProfiles::provenanceLine(const Profile &profile)
{
    const Provenance &p = profile.provenance;
    if (p.isEmpty())
        return QString();

    QStringList parts;
    if (!p.sourceRepo.isEmpty()) {
        parts << (p.sourceLicense.isEmpty() ? p.sourceRepo
                                             : QStringLiteral("%1 (%2)").arg(p.sourceRepo, p.sourceLicense));
    }
    if (!p.converterTool.isEmpty()) {
        parts << QObject::tr("converted by the project: %1 %2").arg(p.converterTool, p.converterRef);
    }
    return parts.join(QStringLiteral(" · "));
}
```

(`QObject::tr` — the context the shipped catalog `resources/i18n/gladocr_ru.ts` carries; the
string needs a Russian entry there, or the models window shows English. `QStringList` needs
`#include <QStringList>`.)

- [ ] **Step 6: Leave the profile alone for now**

The shipped profile's own `provenance` block arrives with the artifact: the block names
the converter and the published repository, and neither exists until Task 2 and Task 3
have run. Writing it now would put a claim about the project's own conversion into a
profile that names a repository the project did not convert.

Task 4 writes the block and the assertions that read it.

- [ ] **Step 7: Run the test to verify it passes**

Run: `cmake --build build -j 8 --target test_model_preset_catalog && ctest --test-dir build -R test_model_preset_catalog --output-on-failure`
Expected: PASS.

- [ ] **Step 8: Carry the provenance into the model list**

In `src/runtime/ModelQuantModel.h`, add to `struct Row`:

```cpp
        QString provenance;  ///< where the artifact comes from; empty when the profile says nothing
```

and to the roles:

```cpp
        ProvenanceRole,
```

with the role name in `roleNames()`:

```cpp
        {ProvenanceRole, "provenance"},
```

and in `data()`:

```cpp
    case ProvenanceRole:
        return row->provenance;
```

In `src/runtime/ModelQuantModel.cpp`, where the row is built from a profile, add:

```cpp
            row.provenance = ModelProfiles::provenanceLine(profile);
```

- [ ] **Step 9: Show the line under the model's name**

In `src/qml/Common/TaskModelsTable.qml`, the model dropdown (`modelBox`) is a plain `LLOComboBox` with the shared single-line delegate. Give it a two-line delegate that shows the provenance under the title:

```qml
                    delegate: ItemDelegate {
                        id: modelEntry

                        required property int index
                        required property var modelData

                        font: Theme.button
                        width: ListView.view.width
                        implicitHeight: modelEntry.content.implicitHeight + Theme.spacingSmall * 2
                        padding: 0
                        leftPadding: Theme.spacing
                        rightPadding: Theme.spacing

                        highlighted: modelBox.highlightedIndex === index
                        hoverEnabled: modelBox.hoverEnabled

                        background: Rectangle {
                            color: modelEntry.highlighted ? Theme.selected
                                                          : (modelEntry.hovered ? Theme.surfaceSunken : "transparent")
                        }

                        contentItem: Column {
                            id: modelEntryContent
                            spacing: 0

                            LLOLabel {
                                width: parent.width
                                elide: Text.ElideRight
                                wrapMode: Text.NoWrap
                                font.pixelSize: Theme.bodySmallSize
                                text: modelEntry.modelData.title
                                color: Theme.textPrimary
                            }
                            LLOLabel {
                                width: parent.width
                                visible: modelEntry.modelData.provenance !== undefined
                                         && modelEntry.modelData.provenance.length > 0
                                elide: Text.ElideRight
                                wrapMode: Text.NoWrap
                                font.pixelSize: Theme.footnoteSize
                                text: modelEntry.modelData.provenance
                                color: Theme.textMuted
                            }
                        }
                    }
```

A model whose profile says nothing about its origin shows the title alone — the line appears only where there is something to say.

- [ ] **Step 10: Run the QML checks**

Run: `scripts/check.sh`
Expected: `qmllint` clean and every test green. (`scripts/check.sh` runs the format check as well — a formatting slip in the QML or the C++ is a failure of this step.)

- [ ] **Step 11: Commit**

```bash
git add src/core/ModelProfiles.h src/core/ModelProfiles.cpp src/runtime/ModelQuantModel.h src/runtime/ModelQuantModel.cpp src/qml/Common/TaskModelsTable.qml resources/profiles/models/mineru.json tests/test_model_preset_catalog.cpp
git commit -m "feat: the models window says where an artifact comes from"
```

---

### Task 7: The measurement stands on our own artifact

The numbers in the manuals were measured on the community artifact. The project's artifact is the same model in another container — that is a claim to check, not to assume.

**Files:**
- Modify: `OCRtest/tables/models.json`
- Modify: `OCRtest/tables/report.md`
- Create (outside the repository, not committed): the stand's work directory.

**Interfaces:**
- Consumes: the six files of Task 2 (`tmp/convert-mineru/out/`) and the stand's own corpus (`tests/fixtures/orientation-corpus/`, ten pages).
- Produces: the table score of our artifact and the layout block counts per corpus page.

- [ ] **Step 1: Point the stand at our artifact**

In `OCRtest/tables/models.json`, the `mineru` entry's `model` and `mmproj` become the files of Task 2:

```json
  {
    "id": "mineru",
    "title": "MinerU2.5-Pro, Q8_0 (the project's own conversion)",
    "model": "tmp/convert-mineru/out/MinerU2.5-Pro-2605-1.2B.Q8_0.gguf",
    "mmproj": "tmp/convert-mineru/out/MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf",
    "prompt": "\nTable Recognition:",
    "special": true,
    "maxOutput": 8192
  },
```

- [ ] **Step 2: Cut the crops**

Run: `python3 OCRtest/tables/crops.py`
Expected: `OCRtest/tables/tables.json` with the eight crops. (The crops are cut from the orientation fixture, which is in the repository.)

- [ ] **Step 3: Run the stand on our artifact**

The stand needs a `llama-server`; `GLADOCR_RUNTIME` points at it:

```sh
GLADOCR_RUNTIME=<path to llama-server> python3 OCRtest/tables/run.py --model mineru --fresh
```

Expected: `OCRtest/tables/report.md` with the share of the expected cell texts our artifact carries. The recorded number for the community artifact is **94 %** (ADR 360).

If the machine has no usable GPU, the stand runs on the CPU (`--device none --n-gpu-layers 0`), as it did when the numbers were taken — slower, the same replies.

- [ ] **Step 4: Compare the two artifacts**

Run the stand twice — once with our artifact (step 3) and once with the community artifact (the paths the profile had before Task 4, if the files are still on disk) — and compare the reports. The verdict is the number of the expected cell texts each carries, over the same 137 texts.

Expected: the same number. A lower number means the conversion lost something, and the task does not finish: the recipe (the converter tag, the quant set) is the thing to change, and the measurement is repeated.

- [ ] **Step 5: Measure the layout pass on the corpus**

The layout pass is what the conversion touches first. Run the app's markup pass over the ten pages of `tests/fixtures/orientation-corpus/` with our artifact and with the community artifact, and write down the number of blocks per page:

| page | community artifact | our artifact |
| --- | --- | --- |
| 0_0_eq_easy.png | … | … |
| 1_1_text_2_columns.png | … | … |
| 2_2_eq_hard.png | … | … |
| 3_3_eq_medium.png | … | … |
| 4_4_eq_hard2.png | … | … |
| 5_5_eq_insane.png | … | … |
| 6_6_eq_table_easy.png | … | … |
| 7_7_eq_table_hard.png | … | … |
| 8_8_eq_table_insane.png | … | … |
| 9_9_tables.png | … | … |

The layout pass is the app's «Разметить страницу» action (the page toolbar, ADR 149–150): open the corpus pages in the app, mark them up, and read the block count from the page. The numbers go into the table of the report; the table stand's `report.md` carries the recognition side.

- [ ] **Step 6: Write the verdict into the stand's report**

In `OCRtest/tables/report.md`, add a section naming the artifact that was measured, its digests and the numbers — the table score and the block counts of step 5. The report is the stand's result; a number that lives only in a chat message is lost.

- [ ] **Step 7: Commit**

```bash
git add OCRtest/tables/models.json OCRtest/tables/report.md
git commit -m "docs: the table stand measures the project's own MinerU artifact"
```

---

### Task 8: The documents

**Files:**
- Modify: `docs/07-glossary.md` and `docs/07-glossary.ru.md`
- Modify: `docs/13-model-mineru.md` and `docs/13-model-mineru.ru.md`
- Modify: `docs/19-testing.md` and `docs/19-testing.ru.md`
- Modify: `THIRD_PARTY_NOTICES.md`
- Modify: `licenses/` (the vendor's Apache-2.0 for the weights)
- Modify: `src/runtime/ModelInstallTransaction.cpp` (the stale ADR reference)

**Interfaces:**
- Consumes: everything the earlier tasks produced.
- Produces: ADR 364 and the manuals that name the new artifact.

- [ ] **Step 1: Write ADR 364**

In `docs/07-glossary.md`, in the theme that holds the model-catalog decisions (next to ADR 360–363):

```
- **364.** The release publishes its own conversion: a shipped model's weights
  come from the vendor and the GGUF comes from the project's own conversion of
  them, published under the project's control and pinned by revision and
  digest in the profile. MinerU is the first: the vendor
  (`opendatalab/MinerU2.5-Pro-2605-1.2B`, Apache-2.0) ships no GGUF, so the
  project converts the weights with llama.cpp (`convert_hf_to_gguf.py` and
  `llama-quantize`, the tag recorded in the profile's `provenance`) and
  publishes the result in `gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF`. Every
  shipped profile pins the revision and the sha256 of every file it installs
  — the community-packaged models included: a profile that names no digest is
  checked against the digest the repository publishes, which proves the bytes
  match what the repository holds now and nothing more (ADR 272). The
  provenance of an artifact travels in the profile and the models window
  shows it. PP-DocLayoutV4 was examined for the same job and left out: it is
  a detector, not a language model, so it has no GGUF, and its official ONNX
  would need a second runtime in the app — a question about quality, not
  about provenance.
```

and the same entry in `docs/07-glossary.ru.md` in Russian.

- [ ] **Step 2: Rewrite the MinerU manual's files section**

In `docs/13-model-mineru.md` §2, replace the table of files with ours: the six file names, their sizes and their digests (from `tmp/convert-mineru/fragment.json`), the repository they come from (`gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF`, pinned to its commit), and the source the weights come from (`opendatalab/MinerU2.5-Pro-2605-1.2B`, Apache-2.0, the sha256 of the weights). The paragraph about the third-party packaging goes away; what replaces it is the converter and its tag.

The mirror `docs/13-model-mineru.ru.md` gets the same change in Russian.

- [ ] **Step 3: Note the new test in the testing map**

In `docs/19-testing.md`, the model-catalog section: the new slots of `test_model_preset_catalog` (`everyShippedProfilePinsItsArtifact`, `provenanceLineNamesTheSourceAndTheConverter`, `mineruPinsItsOwnArtifact`) join the list of what that target checks. The mirror gets the same.

- [ ] **Step 4: Name the conversion tooling in the notices**

In `THIRD_PARTY_NOTICES.md`, a section for the tooling behind the shipped artifact: llama.cpp (the converter and the quantizer, MIT), PyTorch (the conversion environment, BSD-3-Clause) and Transformers / huggingface_hub (Apache-2.0). The notice names what the project used to produce the artifact, not what the app links against.

- [ ] **Step 5: Put the vendor's license next to the others**

In `licenses/`, add the vendor's Apache-2.0 for the MinerU weights (the text file plus a short note naming the repository and the revision the conversion used). Follow the naming of the licenses already there.

- [ ] **Step 6: Correct the stale ADR reference in the install path**

`src/runtime/ModelInstallTransaction.cpp` (`enqueueFile`) cites «ADR 212» for the digest rule. That number was merged away: the rule for the models is ADR 272 and the rule for the runtime downloads is ADR 236. Fix the comment.

- [ ] **Step 7: Check the README's index**

If `README.md` indexes the documents by name, check that nothing there still names the community repository for MinerU.

- [ ] **Step 8: Commit**

```bash
git add docs/07-glossary.md docs/07-glossary.ru.md docs/13-model-mineru.md docs/13-model-mineru.ru.md docs/19-testing.md docs/19-testing.ru.md THIRD_PARTY_NOTICES.md licenses/ src/runtime/ModelInstallTransaction.cpp
git commit -m "docs: the release publishes its own conversion"
```

---

### Task 9: The full verification

**Files:**
- No file of its own — the gate over the tree.

**Interfaces:**
- Consumes: every task above.
- Produces: a green tree.

- [ ] **Step 1: Run the whole gate**

Run: `scripts/check.sh`
Expected: the configure, the build, `ctest`, the clang-format check and `qmllint` all pass.

- [ ] **Step 2: Check that the tree is clean and the pins are there**

```sh
git status --short
python3 - <<'PY'
import json, pathlib
for path in sorted(pathlib.Path("resources/profiles/models").glob("*.json")):
    data = json.loads(path.read_text())
    files = data.get("files", {})
    if not files.get("repo"):
        continue
    pinned = [q.get("file") for q in files.get("quants", []) if not q.get("sha256")]
    print(path.stem, files["repo"], files.get("revision", ""), "unpinned:", pinned)
PY
```

Expected: a clean tree and no unpinned file.

- [ ] **Step 3: Install our artifact through the app's own path**

Install the model in the app (Settings → Models → the layout task → the Q8_0 quant) and let the app download it from our repository. This writes into the app's models directory — the app's own place for the models it runs. Expected: the download verifies the pinned digest, the model appears in the downloaded list, and the layout task runs with it. A refusal with a named reason means the digest does not match — the published file and the profile's digest must be compared.

  **Outcome (2026-12-04): the GUI click itself was not performed** — the app has no command line, so the install is the GUI's action and it is the maintainer's to make. What was verified instead, against the live Hub:

  - the repository is public and anonymously readable (the model API answers without a token, `private: false`, `gated: false`);
  - the URL the installer builds (`https://huggingface.co/{repo}/resolve/{revision}/{file}`) answers **302** to the CDN, and the `x-linked-size` of all six files equals the profile's `sizeBytes`;
  - the Hub's published LFS oid equals the profile's sha256 for all six files;
  - an anonymous download of `MinerU2.5-Pro-2605-1.2B.Q3_K_M.gguf` over the pinned revision `b8c38720a740748af5f03dd60c7f5977c34f7817` produced exactly the pinned sha256 `9577cc20a0530fa6c66b2a81af466ae77878488ae9e9eb17add7b67e02070dd6`;
  - the install path still verifies: `ModelInstallTransaction::expectedShaFor` prefers the profile's digest over the repository's oid, and `req.requireSha256 = true` (ADR 272).

  What remains for the maintainer: in Settings → Models → the layout task → the Q8_0 quant, let the app download the artifact and run a layout pass with it.

- [ ] **Step 4: Commit anything that is left**

```bash
git add -A
git commit -m "chore: the last of the provenance work"
```

Only when the tree carries something; an empty commit is not made.
