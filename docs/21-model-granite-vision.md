# 21. Granite Vision 5.0 4B

> Self-sufficient manual for Granite Vision 5.0 4B as GladOCR could use it:
> which task it would serve, how to launch `llama-server` for it, how to
> compose its requests by hand, and what it measured on the table stand.
> **The model is not in the app's catalog yet** (ADR 361) — this manual is the
> groundwork for the day it is. Facts are from the model card, the GGUF
> headers, or measured in this project. Russian mirror:
> `docs/21-model-granite-vision.ru.md`.

## 1. What it is and which task it would serve

**Granite Vision 5.0 4B** (IBM Granite, `ibm-granite/granite-vision-5.0-4b`,
Apache-2.0, released 2026-11-30) is a **document-understanding** VLM, not a
page OCR engine. The card's own summary: it extracts data from charts,
converts complex tables into structured formats, captures fields from forms
and invoices, and describes images. Its companion **Granite Docling v2** is
the page converter; Granite Vision is the model that *enriches* the elements a
converter found.

The architecture is the Granite Vision 4.1 one: a **Granite-4.1-3B** language
model (3.4B parameters) plus **SigLIP2-so400m-patch16-384** as the vision
encoder (0.6B) and projectors. The vision side is *not* a dynamic-resolution
one: the image is split into **384×384 tiles** plus a downscaled global view,
each tile is encoded separately, and the features are compressed 4× by a
**Window Q-Former** before the injection. The injection is a **DeepStack**
variant: visual features are added to the LLM hidden states at **8 layers**,
the deepest features first. The GGUF headers agree with the card: 40 layers,
40 heads / 8 KV heads, head dim 64, embedding 2560, feed-forward 8192; the
projector names SigLIP2-so400m patch16-384, `image_size 384`, `patch_size 16`,
`clip.vision.embedding_length 1152`, `projection_dim 2560`.

**Of GladOCR's four tasks it would serve `blockRecognition` — and only for
tables.** The model has no transcription task: its trained prompts are
`<chart2csv>`, `<chart2summary>`, `<chart2code>`, `<tables_html>`,
`<tables_otsl>`, plus plain prompts for key-value extraction, image
description and UI elements. There is no `<ocr>` tag in 5.0 (the card's
"supported input" says *English prompts*; the document content may be
multilingual, but the tables are only documented for Chinese and Japanese).
`layout` is out — the model emits no boxes. `decision` (the visual diff of
MiniCPM-OCR Jev, ADR 254) and `fix` (the OK/FIX/REVIEW contract of ADR 192)
are contracts of other models; Granite Vision speaks neither.

**Why it is not in the catalog yet** (ADR 361): the app runs **one model per
task**. A table would have to be recognized by Granite Vision while every
other block is recognized by MinerU or GLM-OCR — the app has no way to route
a block kind to a different model. The model's strength (tables, charts) is
exactly the part the app cannot yet isolate. The app also has no chart task,
so half of the model's best work has no place to land.

## 2. Files and download

Repository: [`ibm-granite/granite-vision-5.0-4b-GGUF`](https://huggingface.co/ibm-granite/granite-vision-5.0-4b-GGUF)
(the official packaging, with the `.sig` signature files beside every weight).

| file | size | purpose |
| --- | --- | --- |
| `granite-vision-5.0-4b-Q4_K_M.gguf` | 2,099,508,800 (~2.10 GB) | the weights — the quant the stand measured |
| `granite-vision-5.0-4b-Q5_K_M.gguf` | 2,437,019,200 (~2.44 GB) | |
| `granite-vision-5.0-4b-Q6_K.gguf` | 2,795,624,000 (~2.80 GB) | |
| `granite-vision-5.0-4b-Q8_0.gguf` | 3,619,698,240 (~3.62 GB) | |
| `granite-vision-5.0-4b-bf16.gguf` | 6,809,663,040 (~6.81 GB) | full precision |
| `mmproj-model-bf16.gguf` | 1,164,118,464 (~1.16 GB) | vision projector — **mandatory** |

The projector has **one** file only (`bf16`), and the model has no drafter:
no speculative decoding.

## 3. llama.cpp support and the launch

llama.cpp learned the architecture in **PR #23545** («model: Granite4
Vision», gabe-l-hart, merged **2026-06-05**): the `granite4-vision` mtmd
architecture, the DeepStack injection at non-contiguous LLM layers, and the
llava-next-style tile assembler with a learned newline. The first release
that carries it is **b9536**; the conversion script
(`convert_hf_to_gguf.py`) handles `Granite4VisionForConditionalGeneration`
and the mmproj, which is how the files above were produced.

The launch command is the app's usual one, with **one model-layer flag**:

```sh
llama-server \
  --model "<modelsDir>/ibm-granite__granite-vision-5.0-4b-GGUF/granite-vision-5.0-4b-Q4_K_M.gguf" \
  --mmproj "<modelsDir>/ibm-granite__granite-vision-5.0-4b-GGUF/mmproj-model-bf16.gguf" \
  --alias gladocr-blockrecognition \
  --host 127.0.0.1 --port 8081 \
  --parallel 1 --cache-reuse 0 --no-context-shift --no-warmup --verbosity 3 \
  --n-gpu-layers 99 --flash-attn on --ctx-size 16384 \
  --jinja
```

| flag | value | layer that sets it | why |
| --- | --- | --- | --- |
| `--model` | path to the quant | core — the task's launch settings | the weights |
| `--mmproj` | path to the projector | core — the task's launch settings | vision projector, mandatory |
| `--alias` | `gladocr-blockrecognition` | core — `roles.blockRecognition.alias` | the name the request's `model` field carries |
| `--host` / `--port` | `127.0.0.1` / `0` (auto) | core — settings | local server |
| `--parallel` | `1` | policy | one concurrent slot |
| `--cache-reuse` | `0` | policy | no context-reuse window between requests |
| `--no-context-shift` | — | policy | keep the context stable |
| `--no-warmup` | — | policy | skip the warmup run at load |
| `--verbosity` | `3` | policy | the server log level |
| `--n-gpu-layers` | `99` | platform `macos-metal` | all layers offloaded to the GPU |
| `--flash-attn` | `on` | platform | the standard setting of the GPU platforms |
| `--ctx-size` | `16384` | platform | prompt + image + output |
| `--jinja` | — | **model layer** | the chat template carries the task tags (§4) |

**`--jinja` is not optional.** The task tags are expanded by the model's chat
template; without the flag the server answers `undefined`. The PR's own
discussion carries the reproduction: the same image and prompt give
`undefined` without `--jinja` and a real answer with it. This is the one
model-layer flag the profile would need.

No `--special`: the replies are plain text (HTML for tables), not detection
tokens.

## 4. Composing the request

`POST <server>/v1/chat/completions` with `Content-Type: application/json`;
`Authorization: Bearer <key>` is sent only when a key is configured (external
mode — the managed local server needs none). One user message: the crop
image first, the task tag second.

The tags are the model's trained task switches; the chat template expands
`<tables_html>` into the full instruction:

| tag | task |
| --- | --- |
| `<tables_html>` | the table as HTML — the format the app can read |
| `<tables_otsl>` | the table as OTSL cell tokens |
| `<chart2csv>` | the chart's data as CSV |
| `<chart2summary>` | a natural-language summary of the chart |
| `<chart2code>` | the Python code that redraws the chart |
| plain prompt | key-value extraction, image description, UI elements |

```json
{
  "model": "gladocr-blockrecognition",
  "messages": [
    { "role": "user", "content": [
      { "type": "image_url", "image_url": { "url": "data:image/png;base64,<base64>" } },
      { "type": "text", "text": "<tables_html>" }
    ] }
  ],
  "temperature": 0.0,
  "stream": false,
  "max_tokens": 8192
}
```

**Reply.** The HTML of the table, wrapped in brackets by the template:

```
[<html><table><tbody><tr><td>Величина</td><td>Обозначение</td>…</tbody></table></html>]
```

**Why `<tables_html>` and not OTSL.** The app's own OTSL reader
(`src/parsers/OtslTable.cpp`) looks for `<fcel>` — the cell token **without**
a slash. Granite emits `<fcel/>` (the self-closing form), which that reader
does not recognize. HTML needs no new reader: the app already keeps tables as
HTML (`serializeHtml`, ADR 225).

## 5. Budgets

| budget | value | source |
| --- | --- | --- |
| context window | 16384 on GPU platforms, 8192 on `cpu` | `serverLaunch.json` platform profiles |
| `max_tokens` | 8192 | the app's `roles.blockRecognition.maxOutput` |
| image tokens | 384×384 tiles + a global view | the model's own processor — the tiles, not a token count, are the unit |

The tile budget is what makes the model slow on the CPU: every 384×384 tile
is a separate SigLIP2 pass. The measured prompt evaluation of a small crop
was **118.8 s for 461 tokens (3.88 tok/s)** on four CPU threads (llama.cpp's
default), while the generation ran at 27 tok/s. The vision encoder, not the
decoder, is the bottleneck — and the cost grows with the area of the crop:
the stand's biggest table (1415×1520 px) took 4.5 minutes of prompt
evaluation and then generated at 14 tok/s.

## 6. Memory

The `memory` block of a profile is measured, not guessed (ADR 191,
`docs/18-memory-estimate.md`).

```sh
scripts/measure-memory.sh --models tmp/models \
  --model "granite-vision-5.0-4b-Q4_K_M.gguf" \
  --mmproj "mmproj-model-bf16.gguf" --ctx 16384 --flash-attn on
```

| field | value | source |
| --- | --- | --- |
| `nLayer` / `nKvLayers` | 40 / 40 | measured (`n_layer 40`) |
| `nHead` × `nKvHead`, head dim | 40 × 8, 64 | measured (`n_head 40`, `n_head_kv 8`, `n_embd_head_k 64`) |
| `nEmbd`, `nFf` | 2560, 8192 | the GGUF header |
| KV cache | 81 920 B/token (1280 MiB at 16384) | measured |
| working set | 430 121 B/token (226 MiB at the 512 ubatch) | measured |
| vision | 576 tokens per 384×384 tile (patch 16) | measured |
| the projector's worst case | 1165.02 MiB | llama.cpp's own estimate for the mmproj |

The draft profile of the model (kept out of the catalog, ADR 361) lives in
`OCRtest/tables/granite-vision-5.0-4b.profile.json`. Its vision term is the
projector's flat working set: the model tiles the image, so the token budget
of a crop depends on its size — the app's crop policy has to pin it when the
model lands.

## 7. The table stand — what it measured

The stand (`OCRtest/tables/`) cuts the tables of the orientation corpus and
sends each crop to the models of the app's catalog, so that the question
"does Granite Vision read a table better?" gets an answer with numbers.

- the crops: eight tables of the fixture pages `6_6`, `7_7`, `8_8`, `9_9` —
  a wide table with merged header cells and formulas in the header, a table
  with merged cells and a two-level header, a two-column table whose right
  column is nothing but formulas, and four small Russian reference tables;
- the ground truth: the cell texts read by hand from the crops
  (`OCRtest/tables/cells.json`), 137 cells in total;
- the score: the share of the expected cell texts the reply carries — the
  answer is compared as text, so a table that comes back in any format
  (HTML, OTSL, Markdown) is scored the same way;
- the models: Granite Vision 5.0 (`<tables_html>`), PaddleOCR-VL-1.8
  (`Table Recognition:`), MinerU2.5-Pro (`Table Recognition:`) and GLM-OCR
  (`Table Recognition:`) — the prompts are the app's own;
- the machine: the CPU only (the GPU of the test machine cannot host the
  models), one crop at a time, greedy decoding.

### The results

| Model | thermo-functions | phase-equilibrium | boundary-layers | thermodynamic-values | indices | dimensionless-numbers | reaction-values | physical-constants | mean |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Granite Vision 5.0 4B, Q4_K_M | 88 % | 93 % | 69 % | 100 % | 90 % | 88 % | 92 % | 87 % | **88 %** |
| PaddleOCR-VL-1.8, bf16 | 94 % | 93 % | 94 % | 100 % | 100 % | 84 % | 92 % | 100 % | **95 %** |
| MinerU2.5-Pro, Q8_0 (the project's own conversion) | 94 % | 87 % | 94 % | 92 % | 100 % | 92 % | 100 % | 93 % | **94 %** |
| MinerU2.5-Pro, Q8_0 (the community packaging) | 94 % | 87 % | 94 % | 92 % | 100 % | 92 % | 100 % | 93 % | **94 %** |
| GLM-OCR, Q8_0 | 75 % | 80 % | 75 % | 83 % | 90 % | 84 % | 69 % | 73 % | **79 %** |

The two MinerU rows are the same weights in two packagings — the project's
own conversion and the community's (ADR 364); they answer alike on every
crop.

**Granite Vision does not win.** On this corpus it comes third — behind
PaddleOCR-VL-1.8 (95 %) and MinerU (94 %), ahead of GLM-OCR (79 %) — and it is
by far the slowest of the four: **36 minutes** for the eight tables against
6.5 for MinerU and 5.5 for GLM-OCR in the earlier session (the CPU, eight
threads, greedy decoding; the stand caches the replies, so a run over the
cache measures no time).

It wins no table: MinerU takes `dimensionless-numbers` — a two-column table
whose right column is nothing but formulas — with 92 % against its 88 %, and
`reaction-values` with 100 % against 92 %. Its best is a tie on two
(`phase-equilibrium`, 93 % with PaddleOCR-VL-1.8, and `thermodynamic-values`,
100 % with it). Where the tables get hard it loses: `boundary-layers` (merged
cells, a two-level header, heavy formulas) gives it 69 %, and
`thermo-functions` (derivatives as formulas) 88 % against 94 %.

The consequence for the catalog: a table-only Granite Vision would have to be
**routed to and paid for — six times the time — to be worse than the models
the app already runs** (ADR 361). The model keeps its place in the
groundwork until the routing mechanism exists, and this measurement says the
mechanism alone would not be enough to justify it on Russian tables.

The replies of every run are in `OCRtest/tables/report.md`.

## 8. Known limitations

- **Russian is out of the documented scope.** The card documents the
  multilingual support as *charts* in 12 languages and *tables* in Chinese
  and Japanese; the Russian tables of the stand are the model's own weak
  spot, and the stand measures exactly that.
- **No page conversion.** The card says it plainly: for a full page use
  Granite Docling v2, for the elements use Granite Vision. The app's layout
  task stays with MinerU either way.
- **No transcription task.** There is no prompt that turns the model into a
  plain OCR engine, so it cannot take the `blockRecognition` role for the
  text blocks.
- **Slow on the CPU** (§5) — the vision encoder dominates.
- **The JSON table format is gone.** 5.0 dropped `<tables_json>` in favour of
  the more compact HTML and OTSL.

## 9. Links

- Model card: <https://huggingface.co/ibm-granite/granite-vision-5.0-4b>
- GGUF: <https://huggingface.co/ibm-granite/granite-vision-5.0-4b-GGUF>
- The companion converter: <https://huggingface.co/ibm-granite/granite-docling-v2-2b>
  (not supported by llama.cpp, ADR 362)
- llama.cpp: support PR #23545 («model: Granite4 Vision», 2026-06-05), the
  `--jinja` fix PR #24323
- The table stand: `OCRtest/tables/` (`README` in the directory)
- Related manuals: `13-model-mineru.md` (the layout task and the default
  recognition model), `20-model-paddleocr-vl-1.8.md` (the other new
  recognition model), `09-tasks-and-verification.md` (the four tasks),
  `18-memory-estimate.md` (what VRAM the server needs).
- Russian mirror: `docs/21-model-granite-vision.ru.md`.
