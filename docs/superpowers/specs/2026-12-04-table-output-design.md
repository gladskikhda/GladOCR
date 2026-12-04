# The table output must reach the document (design)

> Why a table that PaddleOCR-VL-1.8 reads perfectly is shown wrong in the
> app, what the app does to the model's answer, and how the answer is
> repaired. Written 2026-12-04, revised the same day after the builder check.
> On top of `docs/20-model-paddleocr-vl-1.8.md` (ADR 360). Russian mirror:
> `docs/superpowers/specs/2026-12-04-table-output-design.ru.md`.

## 1. The finding

The user's page is the table «Параметры пограничного слоя» of the handbook
(the user's own page: стр. 117, Таблица 4). The app was asked to recognize
it with PaddleOCR-VL-1.8 and drew it wrong — in the default Markdown mode
(the setting «Хранить таблицы как HTML» was off) and in the HTML mode as
well.

The model read the table right. Its reply to this table is the reply of the
stand to the crop of the same page
(`tests/fixtures/orientation-corpus/8_8_eq_table_insane.png`, the prompt
`Table Recognition:`, a request that mirrors the app's — the image part and
the prompt part, no system message); it is recorded in
`OCRtest/tables/report.md` (the table `boundary-layers`) and it is the
fixture of this design
(`tests/fixtures/otsl/paddleocr-vl-1.8-boundary-layers.txt`).

The reply is a grid of slots. `<fcel>` is a cell with text, `<ecel>` an empty
cell, `<nl>` the end of a row, `<lcel>`/`<ucel>`/`<xcel>` the slots merged
with the left, the upper or both neighbours (PaddleX,
`paddlex/inference/pipelines/paddleocr_vl/uilts.py`; OTSL-v1.0 has six
tags). The reply for this table has **nine rows and five slots in every
row** — the model's grid is regular; the app's is not.

Three defects, all in the app, none in the model.

**Defect 1 — `<ecel>` is not in the app's OTSL vocabulary.** The app knows
five tags (`src/parsers/OtslTable.cpp:17` and `:36`: `fcel`, `lcel`, `ucel`,
`xcel`, `nl`). The sixth one, `<ecel>`, stays in the text as the literal
string `<ecel>` and the slots it occupied are lost: the row
«Распределение температуры» (`<fcel>…<fcel>…<ecel><fcel>…<ecel>` — five
slots) arrives at the app as three cells. In the Markdown mode the row is
padded with empty cells at its end, so the second formula stands under
«Вязкий подслой»; in the HTML mode the row is two columns short. The same
token comes from MinerU (the shipped default), so this is not a PaddleOCR
quirk.

**Defect 2 — a covered slot does not advance the column counter, so the
cells after it slide left.** The HTML branch tracks the column of the slot
being closed (`htmlCol`), but a `<ucel>` slot does not advance it — while the
slot does occupy a column of the grid. Two consequences, both visible in the
fixture: the `<ucel>` of the header's second row is matched to the cell
«Внутренний пристенный слой» (which spans two columns) instead of «Область
логарифмне-ского закона», so the rowspan lands on the wrong cell; and the
second row emits three `<td>`s where the grid has five columns, so the
browser puts them into the last three columns and the table grows to six.
This is the layout error of the HTML mode.

**Defect 3 — a `<` inside a formula eats the rest of the cell.** The
document's tables are Markdown pipe tables by default (`tablesAsHtml` is off
by default, `src/config/SettingsStore.h:447`), and the cell text goes into
the Markdown unescaped — `escapeTableCell`
(`src/parsers/DetTokenFormat.cpp:111`) escapes the pipe and the newlines and
nothing else. The browser renderer (`resources/preview/preview.js`) stashes
the formulas before `marked` and restores them after the first sanitizer, so
the raw `<` of a restored formula reaches the HTML: the parser reads
`<y^{+}` as an unknown tag, everything after it becomes that tag's
attributes, and the cell shows `$0` instead of `$0<y^{+}<5$`. The HTML mode
is not touched by this defect — the C++ escapes the cell text there
(`src/parsers/OtslTable.cpp:182`).

The upstream pipeline has none of the three defects: PaddleX knows `<ecel>`
and escapes the cell text when it builds the HTML. The structure the model
wrote is the structure of the page: the same table read by another model as
HTML (`OCRtest/tables/report.md`, the Granite Vision answer) carries the same
two spans — «Внутренний пристенный слой» over two columns and «Область
логарифмне-ского закона» over two rows (Granite merges «Внешний слой» with
«Закон следа» into one cell, which PaddleOCR's tokens express as a cell of
its own).

## 2. Goals, non-goals, anti-goals

**Goals**

- The table the app shows is the table the model read — in both output modes.
- The repair is general: every model that answers in OTSL (PaddleOCR-VL-1.8,
  MinerU) benefits, and so does every consumer of the result — the preview,
  the WYSIWYG editor, the HTML/PDF export and the candidate image of the
  decision task.
- The document stays faithful: the Markdown, the exported `.md` and the
  candidate image of the decision task carry the model's own bytes.
- The repair is covered by the test suite — the browser renderer included.

**Non-goals**

- The layout stage. The demo's page structure comes from PP-DocLayoutV4,
  which is not in the GGUF (the recognition model only); the app's layout
  stays MinerU's. The structure *of the table* comes from the recognition
  model, and that part is already right.
- The model's own mistakes. The app does not invent the cell the model left
  out; it places the cells the model wrote. (Measured: the reply differs
  between crops — the same table read twice gives slightly different
  formulas — but the grid is the same: five slots in every row.)
- The editor's renderer. `resources/editor/editor.html` does not load
  `preview.js`: lute escapes the text itself (`EscapeHTML` in
  `renderInlineMath`) and `editor.js:87` — the KaTeX call of
  `refreshHtmlTableMath` (`:129`) — draws the math on the text nodes.

**Anti-goals**

- No heuristics that guess the model's structure (no "the row looks short, so
  probably ..."). The repair reads the tokens the model wrote.
- No repair of the model's own text: the cell is kept verbatim, the scan's
  line-break hyphen included («логарифмне-ского» stays as the model wrote
  it).

## 3. Constraints

- **The document text stays raw.** Measured: Pandoc reads a math span
  verbatim (`$0<y^{+}<5$` → `\(0<y^{+}<5\)`), so escaping in the document
  would put `&lt;` inside the LaTeX of the DOCX export. The candidate image
  of the decision task is painted from the same text (`blockDisplayText` →
  `renderBlockText`), so an escaped "&lt;" would be painted into the picture
  the checker reads. Escaping belongs where the text becomes HTML — the
  browser renderer.
- **The text becomes HTML in one place.** `preview.js` holds
  `protectMath`/`restoreMath`; `export.js` uses the same pair, and
  `export.html` loads `preview.js`, so the preview, the HTML export and the
  PDF export share one change. The candidate renderer loads `preview.html`
  too (`src/app/CandidateRenderer.cpp:211`), so it is covered by the same
  change as well.
- **OTSL-v1.0 has six tags.** `<fcel>` a cell with text, `<ecel>` an empty
  cell, `<nl>` the end of a row, `<lcel>`/`<ucel>`/`<xcel>` the slots merged
  with the left, the upper or both neighbours.
- The repo's rules: CMake, no hardcoded behaviour outside the profile files,
  every decision as an ADR in `docs/07-glossary.md`, the docs bilingual.
- The sandbox: the WebEngine tests run here — `test_preview_page` and
  `test_candidate_renderer` pass (the macOS single-process flag,
  `tests/test_preview_page.cpp:161`). Only the three editor tests die with
  SIGTRAP, for an unrelated reason.

## 4. The approaches

**A. The renderer and the OTSL grid (chosen).** The OTSL vocabulary and the
grid in C++ (`src/parsers/OtslTable.cpp`), the escaping of the restored
formula in the browser renderer (`resources/preview/preview.js`). The
document, the candidate image and the exported `.md` keep the model's bytes;
only the HTML escapes them. Both halves are covered by `ctest`.

**B. Only C++.** Escape the `<` in the cell text while the document is
built. Verifiable here at once, but it breaks the DOCX export (Pandoc gets
`&lt;` inside the LaTeX), shows up in the editor's source, and leaves the
text blocks — a formula with a `<` in a paragraph loses its tail the same
way.

**C. Minimal.** Only `<ecel>` and the grid; the formulas are repaired by the
"Keep tables as HTML" setting. Everything stays in C++, but defect 3 stays
in the text blocks and in the exported `.md`, and the user has to know about
the setting.

## 5. The design

### 5.1 The OTSL grid (C++)

The reader becomes a grid reader. The reply is split into rows of slots;
every slot occupies exactly one column of the grid.

| token | the slot | the cell |
| --- | --- | --- |
| `<fcel>` | a cell with text | starts a cell at the current column |
| `<ecel>` | an empty cell | starts a cell at the current column, with no text |
| `<lcel>` | merged with the left | the previous cell's `colspan` grows by one |
| `<ucel>` | merged with the upper | the cell above *at this column* gets `rowspan` + 1; the slot emits no cell |
| `<xcel>` | merged with both | the previous cell's `colspan` grows and the cell above at this column gets `rowspan` + 1 |
| `<nl>` | the end of a row | — |

- The vocabulary grows to the six tags: `containsOtslTable` and the token
  pattern in `formatOtslTable` learn `<ecel>`.
- A slot that carries no text of its own — the empty cell `<ecel>` and the
  merge slots `<lcel>`, `<ucel>`, `<xcel>` — takes none; the text that
  follows it before the next token is dropped, as upstream does. (The app
  already drops it after a merge slot; the empty cell joins them.)
- **The grid width is the number of slots in the widest row.** Every row is
  padded to it: the Markdown branch writes the empty cells, the HTML branch
  lets the browser pad the row's end — the same columns either way. A row
  the model wrote short keeps its place; the app does not guess what was
  missing.
- **The cell above is found by the column of the slot, not by the count of
  the closed cells.** This is the fix of defect 2: the column counter
  advances on every slot, the merge slots included. A `<ucel>` whose column
  has no cell above (the first row, or a row above that is shorter) emits an
  empty cell, so the row keeps its columns.
- The Markdown branch writes one cell per slot — the content or empty. A
  merge shows as an empty cell, because Markdown has no span.
- The HTML branch writes the cells with their spans, as before, but with the
  column of the slot and not with the running count.
- The limits stay: `kMaxTableRows` and `kMaxTableColumns` clamp both
  branches.

For the fixture the HTML of the header becomes:

```html
<tr><th rowspan="2">Параметры пограничного слоя</th><th colspan="2">Внутренний пристенный слой</th><th rowspan="2">Область логарифмне-ского закона (закона стенки)</th><th>Внешний слой</th></tr>
<tr><td>Вязкий подслой</td><td>Переходный слой</td><td>Закон следа</td></tr>
```

The third cell carries the scan's line-break hyphen: the app does not
de-hyphenate, the cell text is the model's own bytes.

### 5.2 The renderer (JS)

- `restoreMath` escapes the formula it puts back into the HTML: `&` first,
  then `<` and `>`. The browser reads the formula as text, and KaTeX renders
  the characters the model wrote.
- The escaping leaves the entities alone: the cell of an HTML table reaches
  the document already escaped (`&lt;`), and a second escaping would put
  `&amp;lt;` into the formula — which KaTeX cannot parse. The same rule the
  DOM follows: an `&` that starts no entity becomes `&amp;`.
- One function, one place: the preview, the HTML export, the PDF export and
  the candidate image of the decision task all go through `preview.js`.
- The editor needs no change: its Markdown goes through `lute`, which
  escapes the text itself, and its KaTeX runs on the text nodes.

### 5.3 What stays as it is

- The prompt contract: the request is the image plus the task tag, no
  system prompt — the model's own training format (verified: the request
  the app builds for PaddleOCR-VL-1.8 carries an empty system prompt and the
  profile's per-label prompt).
- The prompt map: every label that reaches the recognition task has a prompt
  (`image` and `chart` are placeholders and never do).
- The visual budget: llama.cpp applies the model's own smart resize — 1253
  visual tokens for the 2040×1620 crop of the user's table, and the model
  read that table without a loss (the stand's crop of the same table, 916×682,
  was read without a loss too). The budget is not the bottleneck; it is
  recorded as a measured fact, not changed.
- The fallback writer of the HTML export: when the WebEngine render fails,
  `Exporter::buildHtml` writes the Markdown source into a `<pre>` — the
  table is then seen as its source, not as a table. That is the existing
  behaviour of the "basic writer" (`src/app/ExportController.cpp:162`), not
  a regression of this change.

### 5.4 The projects that already exist

The canonical text of a table block changes — the grid is right now, so the
document of an old project holds the wrong table. When such a project is
opened, `migrateLegacyProjectText` (`src/app/AppController.cpp:2367`) looks
for the new canonical fragments in the stored page text, does not find them
and gives the page up; the page text is rebuilt from the blocks
(`refreshPageDocument`). The recognition result, the boxes and the models
stay; the wording the user had written by hand on that page does not carry
over. A page without an OTSL table is untouched: its canonical text is the
same, so the migration leaves it alone. ADR 363 records this as the one
visible consequence of the change.

## 6. The tests

- `tests/test_det_parser.cpp`:
  - `<ecel>` is a table token; it occupies a slot and carries no text;
  - the fixture's rows carry five slots each; the two empty cells of the
    «Распределение температуры» row are empty, and the row does not shift
    the rows below it;
  - the covered slot: the `<ucel>` of the header's second row gives its
    `rowspan` to «Область логарифмне-ского закона» and not to the cell on
    the left; the second row keeps the columns of the grid;
  - a formula with a `<` stays raw in the Markdown — the document is
    faithful, and the escaping belongs to the renderer;
  - the expectation of `otslSpanCellsKeepTheirSpans` changes: the covered
    slot takes a column of its own, so the cell above is spanned twice, not
    three times. The test is updated, and ADR 363 says why.
- The fixture `tests/fixtures/otsl/paddleocr-vl-1.8-boundary-layers.txt` is
  the reply of PaddleOCR-VL-1.8 to the crop of the table — the exact copy of
  `OCRtest/tables/work/replies/paddleocr-vl-1.8-boundary-layers.txt`, which
  is the block `OCRtest/tables/report.md:105` (the two are equal, checked).
  The test reads it through a compile definition, the way
  `test_page_orientation` reads its corpus.
- `tests/test_preview_page.cpp`: a Markdown table with a formula that holds a
  `<` — the cell's text carries the whole formula and the KaTeX is there.
  The test runs in this environment.
- `tests/test_candidate_renderer.cpp`: the candidate painted for a text with
  such a formula is wider than the one painted for the truncated text — the
  tail is not lost. The test runs in this environment.

## 7. The docs

- ADR 363 in `docs/07-glossary.md` and `.ru.md`: the three defects, the
  slot model of OTSL-v1.0, the rule of the grid width, the change for the
  projects that already exist.
- `docs/20-model-paddleocr-vl-1.8.md` and `.ru.md`: the OTSL vocabulary the
  model answers in, the measured visual budget, the prompt contract, and the
  three defects with their repair.
- `docs/09-tasks-and-verification.md` and `.ru.md`: the table output
  contract (the six tags, the empty cell, the raw formula).
- `docs/19-testing.md` and `.ru.md`: the new fixture-based case.

## 8. For the builder

Files: `src/parsers/OtslTable.cpp`, `resources/preview/preview.js`,
`tests/test_det_parser.cpp`, `tests/test_preview_page.cpp`,
`tests/test_candidate_renderer.cpp`,
`tests/fixtures/otsl/paddleocr-vl-1.8-boundary-layers.txt`,
`tests/CMakeLists.txt` (the fixture), the docs above.

Acceptance:

1. The fixture's rows carry five cells each; the two empty cells of the
   «Распределение температуры» row are empty, and the row does not shift
   the rows below it.
2. The HTML of the fixture's header is the one written above: the rowspan on
   the third cell («Область логарифмне-ского закона (закона стенки)», the
   model's own bytes), the colspan of two on the second cell («Внутренний
   пристенный слой»), and a second row of three cells in the columns 2, 3
   and 5 — the first and the fourth are covered by the rowspan.
3. The Markdown of the fixture keeps the formulas whole (a raw `<`).
4. `restoreMath` escapes `&`, `<` and `>`; the formula reaches KaTeX as
   text, in the preview and in the painted candidate.
5. `scripts/check.sh` is green (the three editor tests fail in this
   environment for an unrelated reason — the sandbox forbids the Chromium
   mach port).
6. The ADR and the manuals are written in both languages.
