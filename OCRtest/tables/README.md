# The table stand

> What this directory measures: whether a model reads a **table** better than
> the models the app already has — the case a plain document parser struggles
> with (merged cells, two-level headers, formulas inside the cells).

The question this stand was built for: **does Granite Vision 5.0 read tables
better than MinerU, GLM-OCR and PaddleOCR-VL-1.8?** The answer is in
[`report.md`](report.md); the model manual that reads it is
`docs/21-model-granite-vision.md`.

## The files

| file | what it is |
| --- | --- |
| `boxes.json` | the table boxes in page pixels — written by hand, checked by eye |
| `cells.json` | the ground truth: the cell texts read from each crop |
| `models.json` | the models to run, their files and their prompts |
| `crops.py` | cuts the crops out of the corpus pages and writes `tables.json` |
| `run.py` | sends every crop to every model and writes `report.md` |
| `tables.json` | the generated data (the crops, their boxes and their cells) |
| `report.md` | the result |
| `granite-vision-5.0-4b.profile.json` | the draft profile of Granite Vision — **outside the app's catalog** (ADR 361) |

## The corpus

The crops come from the orientation fixture
(`tests/fixtures/orientation-corpus/`) — scanned Russian physics tables, the
hardest kind of table for an OCR model: merged header cells, a two-level
header, and formulas inside the cells.

| crop | page | what it is |
| --- | --- | --- |
| `thermo-functions` | `6_6_eq_table_easy.png` | five columns, derivatives as formulas, the table continues on the page |
| `phase-equilibrium` | `7_7_eq_table_hard.png` | eleven columns, a merged header, formulas in the header |
| `boundary-layers` | `8_8_eq_table_insane.png` | merged cells, a two-level header, heavy formulas |
| `thermodynamic-values` | `9_9_tables.png` | three columns, text and symbols |
| `indices` | `9_9_tables.png` | four columns, two header groups |
| `dimensionless-numbers` | `9_9_tables.png` | two columns, the right one nothing but formulas |
| `reaction-values` | `9_9_tables.png` | three columns, symbols and units |
| `physical-constants` | `9_9_tables.png` | three columns, constants with their units |

The boxes are written by hand: the corpus pages are degraded scans, and a
rule detector reads them differently every time (the ruling lines are pale,
broken and shared between neighbouring tables).

## The score

The expected cell texts (137 of them) are read by hand from the crops. A
model's reply is scored by the share of those texts it carries — the
comparison is by text, so a table that comes back as HTML, as OTSL or as
Markdown is scored the same way. The dashes of the scan (`−`, `–`, `—`), the
spaces and the hyphens of the printed line breaks go away before the
comparison: a word broken across the lines of the page is not a model error.

## Running it

```sh
python3 crops.py                     # cut the crops
python3 run.py                       # every model over every table
python3 run.py --model granite-vision-5.0-4b
python3 run.py --table dimensionless-numbers
```

The stand needs a `llama-server` (the app's runtime; `GLADOCR_RUNTIME` points
at it), the model files (`models.json` — the two new ones live outside the
repository, in `tmp/models/`) and the installed models of the app.

**The replies are cached** per (model, table) in `work/cache/`, so a re-run
is cheap and an interrupted run continues where it stopped. `--fresh` ignores
the cache.

The machine that measured the results had no usable GPU (Metal runs out of
memory), so the stand ran on the CPU: `--device none --n-gpu-layers 0`. The
replies are the same, the speed is not — the vision encoder of a 4B model on
eight CPU threads takes minutes per crop.
