# 20. PaddleOCR-VL-1.8

> Self-sufficient manual for PaddleOCR-VL-1.8 as GladOCR uses it: which task
> it serves, how to launch `llama-server` for it, how to compose its requests
> by hand. Facts are from the model card, the GGUF headers, or measured in
> this project. Russian mirror: `docs/20-model-paddleocr-vl-1.8.ru.md`.

## 1. What it is and which task it serves

**PaddleOCR-VL-1.8** (PaddlePaddle, `PaddlePaddle/PaddleOCR-VL-1.8`,
Apache-2.0) is a compact **element-recognition** VLM: a 0.9B model that
answers six trained element prompts — `OCR:`, `Table Recognition:`,
`Formula Recognition:`, `Chart Recognition:`, `Spotting:` and
`Seal Recognition:`. The page layout of the upstream pipeline is a **separate**
model (PP-DocLayoutV4) and is **not** in the GGUF.

Of GladOCR's four tasks it serves **blockRecognition** — the transcription of
one block crop («Распознать (OCR)»). It is not the task's default (MinerU is,
ADR 252). It is not given `layout`: the model emits no layout tokens and no
coordinates. `decision` speaks the visual diff of MiniCPM-OCR Jev (ADR 254),
and `fix` speaks the OK/FIX/REVIEW contract of ADR 192 — neither is this
model's task. Replies parse with the `raw` parser.

**The architecture is the 1.6 one.** The card says it: «PaddleOCR-VL-1.8-0.9B
keeps the network architecture of PaddleOCR-VL-1.5/1.6; only its weights are
updated. The architectural change from 1.6 to 1.8 is confined to the layout
stage.» The GGUF headers agree — the weights of 1.8 carry the same shape as
the 1.6 ones (`paddleocr`, 18 layers, 16 heads / 2 KV heads, head dim 128,
embedding 1024, feed-forward 3072), and the 1.8 projector's own metadata names
the 1.6 model as its base. The profile of the archived 1.6
(`archive/models/profiles/paddleocr-vl.json`, ADR 255) is therefore the same
profile with two new file names.

**What 1.8 brings over 1.6** (the card's own numbers, the same layout model
for both):

| measurement | 1.6 | 1.8 |
| --- | --- | --- |
| faithful transcription, CHAOS-Bench | 10.73 | **31.41** (hallucination 83.71 → 63.32) |
| rare Chinese characters, 1−CER | 47.92 | **98.91** |
| CMLOCRBench (8 ethnic-minority scripts) | 0.582 | **0.868** |
| tables, TEDS | — | **+1.80** (TEDS-S +1.20) |
| OmniDocBench v1.6, overall | — | **97.44** |

The faithful-transcription number matters most for this app: the decision
task compares the OCR's text with the image, and a model that invents less is
a model that produces fewer false mismatches.

## 2. Files and download

Repository: [`PaddlePaddle/PaddleOCR-VL-1.8-GGUF`](https://huggingface.co/PaddlePaddle/PaddleOCR-VL-1.8-GGUF)
(the official packaging). The profile declares `minBuild: b8200` — the floor
the archived 1.6 profile carried, and the same floor: the projector of 1.8
*is* the projector of 1.6, and the vision-encoder fix of llama.cpp PR #18825
(2026-02-19) is what that projector needs.

| file | size (profile `sizeBytes`) | purpose |
| --- | --- | --- |
| `PaddleOCR-VL-1.8-GGUF.gguf` | 935,768,736 (~936 MB) | the weights — BF16, the only quant the official repository ships |
| `PaddleOCR-VL-1.8-GGUF-mmproj.gguf` | 881,770,560 (~882 MB) | vision projector — **mandatory** |

Without the mmproj the model sees no image (the profile's own note). The
repository ships no quant ladder: the file name carries no quant token, so
the quantization comes from the model profile (`bf16`).

## 3. Launching llama-server

The app assembles the command in `ServerLaunchConfig::toArguments()`
(`src/runtime/ServerLaunchConfig.cpp`): the core flags first (`--model
--mmproj --alias --host --port`), then the parameters sorted by `order` from
the shared **policy** (`resources/profiles/serverLaunch.json` →
`policy.parameters`), the **platform profile** (same file, keyed by os +
backend) and the **model layer** (`roles.blockRecognition.launch` in the
model profile). A model-layer flag replaces a same-named platform row.

macOS, Metal (the `macos-metal` platform profile):

```sh
llama-server \
  --model "<modelsDir>/PaddlePaddle__PaddleOCR-VL-1.8-GGUF/PaddleOCR-VL-1.8-GGUF.gguf" \
  --mmproj "<modelsDir>/PaddlePaddle__PaddleOCR-VL-1.8-GGUF/PaddleOCR-VL-1.8-GGUF-mmproj.gguf" \
  --alias gladocr-blockrecognition \
  --host 127.0.0.1 --port 8081 \
  --parallel 1 --cache-reuse 0 --no-context-shift --no-warmup --verbosity 3 \
  --n-gpu-layers 99 --flash-attn on --ctx-size 16384
```

The app's default port is `0` (auto-pick); `8081` stands for any free port.
Windows/CUDA, Linux/CUDA and macOS/Metal run the same flags; Windows/Linux
Vulkan set `--flash-attn off` (experimental there); the `cpu` profile drops
`--n-gpu-layers`, sets `--flash-attn off` and `--ctx-size 8192`.

| flag | value | layer that sets it | why |
| --- | --- | --- | --- |
| `--model` | path to the quant | core — the task's launch settings | the weights |
| `--mmproj` | path to the projector | core — the task's launch settings | vision projector, mandatory |
| `--alias` | `gladocr-blockrecognition` | core — `roles.blockRecognition.alias` | the name the request's `model` field carries |
| `--host` | `127.0.0.1` | core — settings (`launchHost`) | local server |
| `--port` | `8081` (default `0` = auto) | core — settings (`launchPort`) | |
| `--parallel` | `1` | policy | one concurrent slot |
| `--cache-reuse` | `0` | policy | no context-reuse window between requests |
| `--no-context-shift` | — | policy | keep the context stable, no KV shift on overflow |
| `--no-warmup` | — | policy | skip the warmup run at load (faster start) |
| `--verbosity` | `3` | policy | server log level for the log window |
| `--n-gpu-layers` | `99` | platform `macos-metal` | all layers offloaded to the GPU |
| `--flash-attn` | `on` | platform | the standard setting of the GPU platforms |
| `--ctx-size` | `16384` | platform | prompt + image + output |

The model layer sets **nothing**: no `--special` (the `raw` parser reads plain
content, not det tokens), no `--jinja` (the model needs no chat-template
expansion of a task tag — its prompts are plain text), no thinking flags, no
image-token pins (the native budget of this projector fits the context).

## 4. Composing the request

`POST <server>/v1/chat/completions` with `Content-Type: application/json`;
`Authorization: Bearer <key>` is sent only when a key is configured (external
mode — the managed local server needs none). **No system message**: the
upstream client sends none, and the profile carries none. One user message:
the crop image first, the block prompt second (the profile sets no
`promptBeforeImage`).

The block prompt is the per-type entry of `blockPrompts` — PaddleOCR-VL is
prompt-switched between its trained modes:

| prompt | used for |
| --- | --- |
| `OCR:` | text, title, list, captions, code, headers/footers, … — every text-like block kind |
| `Table Recognition:` | `table` blocks |
| `Formula Recognition:` | `equation` / `formula` / `equation_block` blocks |
| `Seal Recognition:` | `seal` blocks |

The chart and the spotting prompts of the card are **not** wired: the app has
no chart-transcription task and no full-image spotting task.

The request never carries the block's previous text — the crop is the only
source of truth (ADR 163).

```json
{
  "model": "gladocr-blockrecognition",
  "messages": [
    { "role": "user", "content": [
      { "type": "image_url", "image_url": { "url": "data:image/png;base64,<base64>" } },
      { "type": "text", "text": "OCR:" }
    ] }
  ],
  "temperature": 0.0,
  "repeat_penalty": 1.0,
  "presence_penalty": 0.0,
  "frequency_penalty": 0.0,
  "stream": false,
  "cache_prompt": true,
  "max_tokens": 8192
}
```

- `model` is the alias the server was started with (Managed) or the task's
  model name (External).
- `temperature 0.0` — deterministic greedy decoding, as the card prescribes.
  The penalties are neutral; every sampling parameter above comes from the
  profile's `request` list, nothing else is sent.
- `stream: false` — the parser consumes one complete response;
  `cache_prompt: true` — the blocks share the image embeddings.

**Reply.** The block text and nothing else. `BlockRecognitionModel::parseResponse`
strips control tokens and a whole-reply Markdown fence. A table comes back as
OTSL cell tokens (the app's own table path reads them, `parsers/OtslTable.cpp`),
a formula as LaTeX.

## 5. Budgets

| budget | value | source |
| --- | --- | --- |
| context window | 16384 on GPU platforms, 8192 on `cpu` | `serverLaunch.json` platform profiles |
| `max_tokens` | 8192 — dense tables and long formulas | `roles.blockRecognition.maxOutput` |
| image tokens, page | 1369 | `memory.visionTokens` — the projector scales the page to its own budget |
| image tokens, block crop | scaled down to the budget | `roles.blockRecognition.cropMaxVisionTokens` is not set; a crop smaller than the page's own budget is sent as it is |

The role's `maxOutput` is injected into every request as `max_tokens` by the
per-task request profile (`ModelProfiles::requestWithMaxOutput`).

## 6. Memory

The `memory` block of the profile is measured, not guessed (ADR 191,
`docs/18-memory-estimate.md`). The architecture is the 1.6 one, so the
archived 1.6 measurement carries over — and it was taken again on the 1.8
files to confirm:

```sh
scripts/measure-memory.sh --models tmp/models \
  --model "PaddleOCR-VL-1.8-GGUF.gguf" \
  --mmproj "PaddleOCR-VL-1.8-GGUF-mmproj.gguf" --ctx 16384 --flash-attn on
```

The measurement (llama.cpp b12966, the app's flags) reports the same
architecture as the archived 1.6 profile:

| field | value | source |
| --- | --- | --- |
| `nLayer` / `nKvLayers` | 18 / 18 | measured (`n_layer 18`) |
| `nHead` × `nKvHead`, head dim | 16 × 2, 128 | measured (`n_head 16`, `n_head_kv 2`, `n_embd_head_k 128`) |
| `nEmbd`, `nFf` | 1024, 3072 | the GGUF header |
| KV cache | 18 432 B/token (288 MiB at 16384) | measured |
| working set | 57 385 B/token (48 MiB at the 512 ubatch) | measured |
| vision | 1369 tokens, 142 872 B/token | the archived 1.6 measurement (the same projector) |
| the projector's worst case | 947.70 MiB | llama.cpp's own estimate for the mmproj |

The requirement that follows: **2.44 GiB** of VRAM for the BF16 quant
(`docs/18-memory-estimate.md` §6).

## 7. What the table stand measured

The table stand (`OCRtest/tables/`) sent the eight Russian tables of the
orientation corpus to the four recognition models with the app's own table
prompt and scored the expected cell texts (137, read by hand).
PaddleOCR-VL-1.8 carried **95 %** of them — the best of the four: MinerU
94 % (the project's own conversion and the community packaging alike),
Granite Vision 5.0 88 %, GLM-OCR 79 %. The per-table numbers and the
replies are in `OCRtest/tables/report.md`; the manual that reads them is
`docs/21-model-granite-vision.md` (ADR 361).

## 8. Known limitations

- **No layout.** The layout model of the upstream pipeline (PP-DocLayoutV4) is
  not part of the GGUF; the markup pass stays with MinerU. The layout gains of
  1.8 over 1.6 (PP-DocLayoutV4) therefore do not reach this app.
- **One quant.** BF16 only — no smaller quant to step down to. The model is
  small enough that this rarely matters.
- **The table output.** The model answers in OTSL, and the app reads it as a
  grid (ADR 363): six tags, every slot takes one column, `<ucel>` is covered
  by the cell above at that column. Three defects of the app used to spoil
  the table — the unknown `<ecel>`, the covered slot that did not take its
  column, and the `<` of a formula that reached the HTML raw — all three
  are repaired; the reply of the model is the fixture of the test
  (`tests/fixtures/otsl/`).
- The chart and the spotting prompts are not wired (§4).

## 9. Links

- Model card: <https://huggingface.co/PaddlePaddle/PaddleOCR-VL-1.8>
- GGUF: <https://huggingface.co/PaddlePaddle/PaddleOCR-VL-1.8-GGUF>
- Technical report: <https://arxiv.org/abs/2612.04209>
- The archived 1.6 manual: `archive/models/docs/25-paddleocr-vl.md`
- Related manuals: `13-model-mineru.md` (the layout task and the default
  recognition model), `21-model-granite-vision.md` (the table stand and the
  table model the app cannot yet route to), `09-tasks-and-verification.md`
  (the four tasks and the pipeline), `18-memory-estimate.md` (what VRAM the
  server needs).
- Russian mirror: `docs/20-model-paddleocr-vl-1.8.ru.md`.
