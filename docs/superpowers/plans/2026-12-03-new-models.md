# New models (PaddleOCR-VL-1.8, Granite Vision 5.0) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Ship PaddleOCR-VL-1.8 as a block-recognition model, and prepare
Granite Vision 5.0-4B — a table model the app cannot yet route to — with a
manual and a measured table stand.

**Architecture:** One new model profile in `resources/profiles/models/` (the
loader walks the directory — a new model is a new file). Granite Vision does
**not** enter the catalog: the app runs one model per task and has no way to
route a block kind to a model of its own, so the model ships as groundwork —
a manual, a draft profile outside the catalog, and a table stand that
measures it against the models the app has.

**Tech Stack:** Qt 6 / C++ / QML, CMake, `QSettings`, llama.cpp (managed
runtime), Python for the stand.

## Global Constraints

- The base stack (Qt/C++/QML) does not change; the build stays CMake.
- New models are added through the profile files, not hardcoded.
- The `memory` block of a profile is **measured** with
  `scripts/measure-memory.sh`, never guessed (ADR 191).
- The UI uses `Theme.*` sizes and fonts; no hardcoded font or icon size.
- Secrets never go into `QSettings`.
- Every architectural decision is recorded in `docs/07-glossary.md` (and its
  Russian mirror) as the next free ADR numbers: **360, 361, 362**.
- The docs are bilingual: every new `docs/NN-*.md` gets a `.ru.md` mirror.
- The branch is `feature/new-models-2026-12`; the commits go there.
- The stand's ground truth is read by hand from the crops: a declared
  capability needs a measurement.

---

### Task 1: The PaddleOCR-VL-1.8 profile

**Files:**
- Create: `resources/profiles/models/paddleocr-vl-1.8.json`
- Test: `tests/test_model_profiles.cpp`

**Interfaces:**
- Consumes: the profile schema of `src/core/ModelProfiles.h` (roles, quants,
  mmproj, memory block).
- Produces: a profile with the id `paddleocr-vl-1.8` serving the
  `blockRecognition` role.

- [x] **Step 1: Measure the model**

```sh
scripts/measure-memory.sh --models tmp/models \
    --model "PaddleOCR-VL-1.8-GGUF.gguf" \
    --mmproj "PaddleOCR-VL-1.8-GGUF-mmproj.gguf" --ctx 16384 --flash-attn on
```

Result (llama.cpp b12966, the app's flags): `n_layer 18`, `n_head 16`,
`n_head_kv 2`, `n_embd 1024`, head dim 128, KV 18 432 B/token, working set
57 385 B/token, the vision geometry 784×784 / patch 14 / merge 2 = 784
tokens, the projector's worst case 947.70 MiB. The architecture is the
archived 1.6 one — the 1.6 profile's `memory` block carries over unchanged.

- [x] **Step 2: Write the profile**

The repo `PaddlePaddle/PaddleOCR-VL-1.8-GGUF`, the quant `bf16` →
`PaddleOCR-VL-1.8-GGUF.gguf` (935 768 736 B), the mmproj
`PaddleOCR-VL-1.8-GGUF-mmproj.gguf` (881 770 560 B), `minBuild` `b8200`, the
role `blockRecognition` with the parser `raw`, the alias
`gladocr-blockrecognition`, `maxOutput` 8192, the prompt map of the app's
current block vocabulary (`OCR:` / `Table Recognition:` /
`Formula Recognition:` / `Seal Recognition:`) and the request layer of the
archived 1.6 profile (temperature 0, neutral penalties, `stream` false,
`cache_prompt` true).

- [x] **Step 3: The profile test**

`tests/test_model_profiles.cpp` walks the profiles of the catalog: the
profile loads, the role exists, the quant list is not empty, the prompt map
covers the labels of the app's vocabulary, and the memory block is valid.
The new file needs no new case — the test is data-driven over the directory.

- [x] **Step 4: The manual**

`docs/20-model-paddleocr-vl-1.8.md` and `.ru.md`.

---

### Task 2: The table stand

**Files:**
- Create: `OCRtest/tables/boxes.json`, `cells.json`, `models.json`
- Create: `OCRtest/tables/crops.py`, `run.py`, `README.md`
- Create: `OCRtest/tables/report.md` (the result)
- Create: `OCRtest/tables/granite-vision-5.0-4b.profile.json` (the draft, **outside** the catalog)

**Interfaces:**
- Consumes: the corpus renders of `tests/fixtures/orientation-corpus/`, the
  llama-server of the app's runtime, the model files.
- Produces: the crops, the ground truth, the replies of four models and the
  report that compares them.

- [x] **Step 1: The boxes**

The tables of the corpus pages, cut by hand: a wide table with merged header
cells and formulas in the header (`7_7`), a table with merged cells and a
two-level header (`8_8`), a two-column table whose right column is nothing
but formulas (`9_9`), a table with derivatives (`6_6`) and four small Russian
reference tables. A rule detector was tried first and dropped: the scans are
degraded (the ruling lines are pale, broken and shared between neighbouring
tables), so the boxes are written by hand and checked by eye.

- [x] **Step 2: The ground truth**

`cells.json`: the cell texts read by hand from each crop — 137 of them.

- [x] **Step 3: The runner**

`run.py`: the crops go to each model of `models.json` with the app's own
prompts (Granite Vision `<tables_html>`, the others `Table Recognition:`),
one crop at a time, greedy, on the CPU. The replies are cached per (model,
table), so an interrupted run continues where it stopped.

- [x] **Step 4: The run and the report**

`report.md`: the share of the expected cell texts each model carried, per
table, with the replies.

---

### Task 3: The Granite Vision groundwork

**Files:**
- Create: `docs/21-model-granite-vision.md` and `.ru.md`
- Create: `OCRtest/tables/granite-vision-5.0-4b.profile.json`

**Interfaces:**
- Consumes: the model card, the GGUF headers, the llama.cpp PR, the
  measurement.
- Produces: the manual and the draft profile.

- [x] **Step 1: Measure the model**

```sh
scripts/measure-memory.sh --models tmp/models \
    --model "granite-vision-5.0-4b-Q4_K_M.gguf" \
    --mmproj "mmproj-model-bf16.gguf" --ctx 16384 --flash-attn on
```

- [x] **Step 2: Write the draft profile**

The draft lives with the stand, not in `resources/profiles/models/`: the
catalog is the app's promise, and the app cannot yet route the tables to
this model (ADR 361).

- [x] **Step 3: Write the manual**

`docs/21-model-granite-vision.md` and `.ru.md`: what the model is, the
files, the launch (`--jinja` is mandatory), the request contract (`<tables_html>`),
the budgets, the memory and the measured results.

---

### Task 4: The decisions and the doc maps

**Files:**
- Modify: `docs/07-glossary.md` and `docs/07-glossary.ru.md` (ADR 360–362)
- Modify: `docs/09-tasks-and-verification.md` and `.ru.md` (the model matrix)
- Modify: `docs/18-memory-estimate.md` and `.ru.md` (the calibration table)
- Modify: `docs/19-testing.md` and `.ru.md` (the stands table)
- Modify: `README.md`, `README.ru.md`, `AGENTS.md` (the doc maps)

- [x] **Step 1: Write the ADRs**

- **360** — PaddleOCR-VL-1.8 returns to the catalog as a blockRecognition
  model: the 1.6 profile comes back from the archive with the 1.8 files (the
  architecture is the same), the layout model of the upstream pipeline is
  still not in the GGUF, and the card's numbers are the reason.
- **361** — Granite Vision 5.0-4B is not in the catalog yet: the app runs one
  model per task and cannot route a block kind to a model of its own. What
  ships instead is the manual, the draft profile outside the catalog and the
  measured stand.
- **362** — Granite Docling V2 2B is not supported: llama.cpp has no
  architecture for it (#33596, #33607 open), there is no official GGUF, and
  its output would need a parser of its own.

- [x] **Step 2: Update the maps**

The model → task matrix of `docs/09`, the calibration table of `docs/18`,
the stands table of `docs/19`, the doc maps of `README.md` and `AGENTS.md`.

---

### Task 5: The whole tree green

**Files:**
- none (the verification)

- [x] **Step 1: Run the whole check**

```sh
scripts/check.sh
```

- [x] **Step 2: Commit the branch**

```bash
git add -A && git commit -m "feat: PaddleOCR-VL-1.8 joins the catalog; Granite Vision measured"
```
