# Model artifact provenance: the release converts its own weights

> Design of the pipeline that produces MinerU's GGUF artifacts under the
> project's own control, of the pinning rule for every model profile, and of
> the provenance record the app carries. Russian version:
> `docs/superpowers/specs/2026-12-04-model-artifact-provenance-design.ru.md`.

## 1. The problem

**MinerU2.5-Pro-2605-1.2B** is the default model of two of the app's four
tasks (`layout` and `blockRecognition`, ADR 252) — the model the whole
two-step pipeline starts with. Its weights are published by the vendor
(`opendatalab/MinerU2.5-Pro-2605-1.2B`, Apache-2.0), but **no GGUF**: the
vendor ships safetensors only. Every GGUF of that model on the Hub is a
third-party conversion, and the app installs
`mradermacher/MinerU2.5-Pro-2605-1.2B-GGUF`.

For a release build that is not acceptable: the artifact the users download is
produced by a party the project neither controls nor audits.

The profile pins nothing either. Across the whole catalog today:

- **no profile pins a revision** — `files.revision` is empty everywhere, which
  means "pin the repository head at install time" (`core/ModelProfiles.h`);
- **only one profile pins any digest** — `minicpm-jev` has a sha256 for one
  quant and for its projector; the other eight profiles have none.

The installer is strict about a *missing* digest — a file nobody published a
hash for is refused (ADR 272, generalizing ADR 236) — but the digest it falls
back to is the repository's own LFS oid. That proves "the bytes match what the
repository holds now"; it does not freeze the artifact. A replaced file passes
the check with its new bytes.

## 2. What was examined and rejected

**PP-DocLayoutV4** (PaddlePaddle, Apache-2.0) was examined as the layout
model of the release. It is a **detector**, not a language model: an RT-DETR
(`PPDocLayoutV4ForObjectDetection` — HGNetV2 backbone, hybrid encoder, 6-layer
transformer decoder), with 25 categories, quadrilateral boxes, an explicit
reading order (D²RO) and a page-deformation head. No GGUF exists and none can
exist: GGUF and llama.cpp carry language models, not DETR graphs. The
official artifacts are the PaddlePaddle weights, an **official ONNX**
(`PaddlePaddle/PP-DocLayoutV4_onnx`, 136 864 450 B) and safetensors; running
them inside the app would need a **second runtime** (ONNX Runtime) beside
llama.cpp, plus the RT-DETR pre/post-processing and the reading-order decoding
in C++. That is a subsystem, not a model addition — and it answers the
quality question, not the provenance one. Out of scope here (§11).

**Pin the community artifact as it is** is the cheap alternative: fill in
`revision` and `sha256` for the profile. It freezes the bytes — a replaced
file is refused — but the third-party conversion stays in the release chain.

## 3. The decision

1. The project converts the vendor's weights itself and publishes the result
   under its own control; the release installs from that repository.
2. Every model profile pins a commit revision and a sha256 for every file it
   installs — the community-packaged models included.
3. The provenance of an artifact (source weights, converter, publisher) is
   recorded in the profile and shown in the Models window.

The pipeline already exists: `scripts/convert-hf-gguf.py` downloads a
checkpoint, converts it with llama.cpp, quantizes it and prints the profile
fragment with the digests. HunyuanOCR-1.5 was the first model through it and
was cut before shipping, so MinerU is the first shipped user of the script.

## 4. The conversion

### 4.1 The source

| file | sha256 | size |
| --- | --- | --- |
| `model.safetensors` | `abf8681ca63b8dec7b67de257af47b821f179442f72998d0696ae2ed9232a5f0` | 2 312 126 640 |
| `tokenizer.json` | `dceac5fc54a795ee7570d17902b47bd05412dc2afa62bdf325c3f97fcb5b87fe` | 11 423 550 |

Repository `opendatalab/MinerU2.5-Pro-2605-1.2B`, revision
`08aaea840498d49ce16247b6263196cf02814885` (2026-10-08), Apache-2.0.
Architecture `Qwen2VLForConditionalGeneration` (text 24 layers / hidden 896;
vision depth 32 / embed 1280).

### 4.2 The recipe

```sh
scripts/convert-hf-gguf.py opendatalab/MinerU2.5-Pro-2605-1.2B \
  --revision 08aaea840498d49ce16247b6263196cf02814885 \
  --mmproj --mmproj-quant q8_0 \
  --quants q8_0,q6_k,q5_k_m,q4_k_m,q3_k_m \
  --name MinerU2.5-Pro-2605-1.2B \
  --llamacpp-ref b4000
```

- **The converter tag** is llama.cpp **b4000** — the profile's `minBuild`, so a
  GGUF converted there loads on every runtime the profile admits. If the
  converter at b4000 cannot read this 2026 checkpoint, the tag moves up and
  `minBuild` moves with it; whichever tag is used is written into the
  provenance block (§6). (The tag that worked is **b8100**: b4000 has neither
  `Qwen2VLForConditionalGeneration` nor any `mmproj` support, and the first tag
  whose `llama-quantize` knows the `clip` architecture of a projector is b8100.
  The profile's `minBuild` follows it there.)
- **`--mmproj-quant` is new**: the script today converts the projector to f16
  only, and the profile's projector is `…mmproj-Q8_0.gguf` — the download size
  must not grow by 700 MB. The projector is quantized by the **converter**
  (`--outtype q8_0 --mmproj`), not by `llama-quantize`: the vision
  patch-embedding tensor is 14×14 and the quantizer refuses it ("tensor cols 14
  x 14 are not divisible by 32"), while the converter keeps such a tensor in
  F32 and quantizes the rest.
- **The output names stay the same** (`MinerU2.5-Pro-2605-1.2B.Q8_0.gguf`,
  `MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf`, …): the launch flags, the memory
  estimate (ADR 191) and the manual keep their numbers.
- The script prints the profile fragment; the digests are copied from that
  output into the profile and never typed by hand.

### 4.3 Determinism

Two runs of the same recipe must produce the same bytes. The quantizer is
deterministic; the f16 conversion depends on the converter's version, which is
why the tag is pinned. The check is part of the work: convert twice, compare
the digests, record the result. If the bytes differ between runs, the
reproducibility claim becomes "this recipe plus these recorded digests" — the
artifact is still pinned by its digest, and the recipe is what a later
re-conversion starts from.

## 5. Publication

- **Repository**: `gladskikhda/MinerU2.5-Pro-2605-1.2B-GGUF` on the Hub, one
  commit. The name mirrors the upstream packaging so the mapping is obvious.
  The id is one string in the profile — a different account changes one line.
- **Files**: the five quants and the projector, ≈ 2.7 GB in total.
- The profile pins the commit sha in `files.revision` and the digest of every
  file in its `sha256` field.

The install path needs no change: `ModelInstallTransaction::expectedShaFor`
prefers the profile's digest over the repository's LFS oid, and
`DownloadTask::verifySha256` refuses a file that does not match (ADR 272).

## 6. The profile

`resources/profiles/models/mineru.json`:

```json
"files": {
  "repo": "gladskikhda/MinerU2.5-Pro-2605-1.2B-GGUF",
  "revision": "<commit sha of the published artifacts>",
  "quants": [
    { "id": "q8_0", "file": "MinerU2.5-Pro-2605-1.2B.Q8_0.gguf",
      "sha256": "<digest>", "sizeBytes": 531066976 }
  ],
  "mmproj": {
    "id": "q8_0", "file": "MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf",
    "sha256": "<digest>", "sizeBytes": 709409600
  }
}
```

plus a new block:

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
    "ref": "b4000",
    "script": "scripts/convert-hf-gguf.py"
  },
  "published": {
    "repo": "gladskikhda/MinerU2.5-Pro-2605-1.2B-GGUF",
    "revision": "<commit sha of the published artifacts>"
  }
}
```

The sizes and digests are the ones **our** conversion produces; they may
differ from the numbers in the profile today (another converter build), and the
profile takes ours.

The angle-bracket values above are the outputs of the conversion (§4): the
profile is written from the script's fragment, never by hand.

## 7. The pinning rule for the rest of the catalog

Every profile fills `files.revision` (the commit sha of the repository the
files come from) and the `sha256` of every file it installs. The digest comes
from the repository's own LFS oid — for an LFS file that oid *is* the sha256 of
the file's bytes, which is exactly what the installer falls back to when the
profile is silent (`ModelInstallTransaction::expectedShaFor`). Pinning it in the
profile is what freezes the artifact; the revision is what freezes the
repository state.

Affected: `gemma-4-e4b`, `gemma-4-12b`, `gemma-4-26b-a4b`, `glm-ocr`,
`mineru`, `minicpm-jev`, `paddleocr-vl-1.8`, `qwen3.5-4b`, `qwen3.5-9b`.

Their repositories stay as they are — this is a pin, not a conversion.

## 8. What the user sees

The Models window (`src/qml/Settings/ModelsSection.qml`) gains a provenance
line under the model's name: where the weights come from, under which license,
and that the artifact is the project's own conversion. The pin itself is
invisible — an artifact that does not match its digest is refused by the
installer with the reason named.

## 9. Verification

- **The stands.** The measured numbers in `docs/13-model-mineru.md` and
  ADR 360 come from the community artifact. The new artifact must be measured
  again: the eq_hard corpus (layout + recognition), the table stand (eight
  Russian tables), the orientation corpus. The numbers are confirmed or
  corrected — in the manual and in the ADR.
- **The same model.** The conversion must not change what the model sees: the
  tokenizer, the chat template and the special tokens come from the same
  checkpoint, and the projector holds the same weights in another container.
- **A test that keeps the rule.** A profile test asserts that every shipped
  profile pins a digest for every file it installs. The loader already reads
  the field; the test is what stops the next profile from arriving without
  one.
- A stale reference to the old ADR number appears in
  `ModelInstallTransaction::enqueueFile` ("ADR 212"); the rule lives in ADR
  272 (models) and ADR 236 (the runtime). The comment is corrected.

## 10. The documents

- **ADR 364** in `docs/07-glossary.md`: the release publishes its own
  conversion; a third-party GGUF repository is not a source for a shipped
  default model; every profile pins its digests.
- `docs/13-model-mineru.md` §2 — the files, their source and the digests.
- `THIRD_PARTY_NOTICES.md` — the conversion tooling (llama.cpp, torch) behind
  the shipped artifact.
- `licenses/` — the vendor's Apache-2.0 for the weights.

## 11. Risks

- **The conversion becomes ours.** A mistake in the recipe degrades the model
  silently. The stands are the guard: the numbers must match the ones already
  written down.
- **A different converter build gives different bytes** — expected, and the
  reason the digests are pinned rather than the file names.
- **Storage and bandwidth**: ≈ 2.7 GB published for one model.
- **The upstream checkpoint can change**: a new commit means a new conversion,
  a new digest and a new provenance entry — a deliberate act, not a silent
  upgrade.
- **The published repository is a single point of failure** for the install
  (availability, not integrity — the digest protects the bytes). The install
  of an already-present model keeps working offline.

## 12. Out of scope

- PP-DocLayoutV4 and any second runtime: a quality decision, not this one.
- Own conversions for the other community-packaged models: they are pinned,
  not converted.
- The layout quality question itself.
