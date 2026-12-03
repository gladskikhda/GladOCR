# New models: PaddleOCR-VL-1.8 and Granite Vision 5.0

> Design of the model profile that joins the catalog, of the documentation of
> the model that waits for its place, and of the table measurements that
> decide it. Russian version:
> `docs/superpowers/specs/2026-12-03-new-models-design.ru.md`.

## 1. What was examined

Three models were read against the app's four tasks (`layout`,
`blockRecognition`, `decision`, `fix`).

| Model | What it is | Fits |
| --- | --- | --- |
| **PaddleOCR-VL-1.8** (PaddlePaddle, 0.9B, Apache-2.0) | an element-recognition VLM: six trained prompts (`OCR:`, `Table Recognition:`, `Formula Recognition:`, `Chart Recognition:`, `Spotting:`, `Seal Recognition:`). The page layout of the upstream pipeline is a **separate** model (PP-DocLayoutV4) and is not in the GGUF | `blockRecognition` |
| **Granite Docling V2 2B** (IBM, 2.2B, Apache-2.0) | one generation converts a page into **DocLang**: every element with its type, its bounding box and its content — text, tables (OTSL), formulas (LaTeX), code, pictures | nothing — llama.cpp cannot run it (§5) |
| **Granite Vision 5.0-4B** (IBM, 3.4B LLM + 0.6B vision, Apache-2.0) | a document **extraction** model: charts → CSV/summary/code, cropped tables → HTML/OTSL, key-value pairs, image description. Its own card says it is *not* a page converter and has no transcription task | `blockRecognition` for tables — when the routing exists |

The three answers the question asked:

- **Granite Docling V2 does all three at once** — layout, block recognition and
  the whole page with its markup are one and the same generation. The app's
  two-step pipeline (a layout pass that returns text-less blocks, then a
  recognition pass per crop) does not map onto it: a DocLang page is one
  answer, not a list of crops.
- **Granite Vision 5.0 has no transcription task.** It extracts data from
  structures — tables, charts, forms. Asking it to transcribe a paragraph is
  off its training and off its card.
- **PaddleOCR-VL-1.8 is exactly what the app's block recognition needs**, and
  1.8 is a large step up from the 1.6 the release cut (ADR 255): faithful
  transcription 10.73 → 31.41 on CHAOS-Bench, rare characters 47.92 → 98.91
  (1−CER), CMLOCRBench 0.582 → 0.868, tables +1.80 TEDS.

## 2. What is added

### 2.1 PaddleOCR-VL-1.8 — the catalog

`resources/profiles/models/paddleocr-vl-1.8.json`, a new file; the loader
walks the directory, so no list to maintain (ADR 168).

The GGUF header of the 1.8 weights is identical to the 1.6 ones
(`paddleocr`, 18 layers, 16 heads / 2 KV heads, head dim 128, embedding 1024,
feed-forward 3072) and the 1.8 projector *is* the 1.6 projector (its
`base_model` says so). The 1.6 profile in the archive
(`archive/models/profiles/paddleocr-vl.json`) is therefore the same profile
with two new file names — and the same prompt map, the same launch layer
(nothing) and the same request layer (temperature 0, neutral penalties).

Two things change against the archived profile:

- the **quantization id**: the official repository calls the file BF16
  (`general.file_type = 32`), so the row says `bf16` and not `f16`;
- the **prompt map**: it is written against the app's current block
  vocabulary, not the vocabulary of the autumn.

The model does not serve `layout`: the layout model of the upstream pipeline
is not in the GGUF (the same reason ADR 255 cut 1.6). It is not the task's
default — MinerU stays the default (ADR 252); a default is a measured
choice, and this model has no measurement of its own in this app yet.

The manual is `docs/20-model-paddleocr-vl-1.8.md`.

### 2.2 Granite Vision 5.0-4B — the documentation and the measurements

The model is **not** added to the catalog yet, and that is the decision this
document records (ADR 361).

Its only trained task that the app has a place for is the **table**: a
cropped table with merged cells, the case a plain document parser
struggles with. The app has no place for it yet, because the app has one
model per task, and Granite Vision is not a model for whole blocks — it is a
model for one kind of block. Giving it the task would push the text blocks
onto a model that was never trained to transcribe them.

The way in is a **routing**: a block type recognized by a model of its own.
That routing is a separate piece of work (the map in the settings, the
grouping of the work list, the reload of the server between the groups, the
tab in the models window). Until it exists, Granite Vision would be a
profile in the catalog whose text blocks are worse than the defaults — the
model would be there for one block type and harmful for the rest.

So the deliverable for Granite Vision is:

- the **manual** (`docs/21-model-granite-vision.md`): what the model is, what
  its trained tasks are, the files and the quants, the launch (`--jinja` — the
  chat template expands the task tag), the request contract (`<tables_html>`),
  the measured memory, and the measurements of the tables;
- the **table stand** (`OCRtest/tables/`): the same table crops through
  Granite Vision and through the models the app already has, with the share
  of the expected cell texts each of them carried.

The measurements decide the wiring: when the routing lands, the profile goes
in with the numbers that are already in this repository.

## 3. The measurements

### 3.1 The memory

The `memory` block of a profile is measured, not guessed (ADR 191,
`docs/18-memory-estimate.md`). Both models were measured locally with the
app's own script and the app's flags (`--parallel 1 --cache-reuse 0
--no-context-shift`, the platform's context, the model profile's ubatch):

- **PaddleOCR-VL-1.8** — the architecture and the projector are the 1.6
  ones, so the 1.6 measurement carries over; it was taken again on the 1.8
  files to confirm: `n_layer 18`, `n_head 16`, `n_head_kv 2`, head dim 128,
  embedding 1024, KV 18 432 B/token, working set 57 385 B/token, the vision
  geometry 784×784 / patch 14 / merge 2 = 784 tokens, the projector's worst
  case 947.70 MiB. The requirement that follows: **2.44 GiB** of VRAM for the
  BF16 quant.
- **Granite Vision 5.0-4B** — a new architecture (SigLIP2 tower, window
  Q-Former projector, deepstack injection): measured from scratch.
  `n_layer 40`, `n_head 40`, `n_head_kv 8`, head dim 64, embedding 2560,
  KV 81 920 B/token (1280 MiB at the 16384 context), working set
  430 121 B/token, the vision geometry 384×384 / patch 16 = 576 tokens per
  tile, the projector's worst case 1165.02 MiB.

### 3.2 The tables

The corpus is the table pages of the orientation fixture — scanned Russian
physics tables with merged header cells and formulas inside the cells. The
stand cuts the table crops by hand (the scans are degraded, and a rule
detector reads them differently every time), asks every model the table
prompt of its own profile, and scores the replies against the expected cell
texts — 137 of them, read by hand from the crops. The report is
`OCRtest/tables/report.md`.

## 4. The tests

- `test_model_preset_catalog` — the case
  `paddleOcrShipsTheTrainedElementPrompts`: the new profile loads, its role
  and its quantization are read, the prompt map carries the trained prompts
  of the card and covers the block vocabulary, the projector is mandatory,
  the memory block is valid and the request layer is the greedy one. The
  generic cases of the file (`shippedProfilesAreTheOnesTheDocsDescribe`,
  `everyShippedQuantResolvesToItsName`) walk the new profile too.
- the stand's own numbers are the measurement of the table model; they are
  written into the manual and into the report.

## 5. What is not added

**Granite Docling V2 2B** is not wired. llama.cpp does not support it: the
feature request (ggml-org/llama.cpp#33596) and the pull request (#33607) are
open, the branch is not deployed, and there is no official GGUF — the only
conversion that exists (published on the day of the writing) is an
experimental nvfp4 one. The model would need a parser of its own (DocLang)
and an external endpoint (vLLM), because the managed runtime is llama.cpp.
The reason is recorded in the glossary (ADR 362), and the model returns to
the conversation when llama.cpp carries it.
