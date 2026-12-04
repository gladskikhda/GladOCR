# The table output must reach the document (design)

> Why a table that PaddleOCR-VL-1.8 reads perfectly is shown wrong in the
> app, what the app does to the model's answer, and how the answer is
> repaired. Written 2026-12-04, on top of `docs/20-model-paddleocr-vl-1.8.md`
> (ADR 360). Russian mirror: `docs/superpowers/specs/2026-12-04-table-output-design.ru.md`.

## 1. The finding

The table of the user's handbook page was recognized by PaddleOCR-VL-1.8
through the app's own request (the crop, the prompt `Table Recognition:`, the
app's request layer). The model's answer is **complete**: the structure, the
merged cells, the two-level header, every formula. The raw reply is a
fixture of this design (`tests/fixtures/otsl/paddleocr-vl-1.8-table.txt`).

The app shows that table wrong. Two defects, both in the app, neither in the
model:

**Defect 1 — `<ecel>` is not in the app's OTSL vocabulary.** The model marks
an empty cell with `<ecel>` (`src/parsers/OtslTable.cpp:36` knows five tags:
`fcel`, `lcel`, `ucel`, `xcel`, `nl`). The unknown token leaks into the cell
text as the literal string `<ecel>`, and the row loses a grid slot, so its
cells stand under the wrong headers. The same token comes from MinerU (the
shipped default), so this is not a PaddleOCR quirk.

**Defect 2 — a `<` inside a formula eats the rest of the cell.** The
document's tables are Markdown pipe tables by default (`tablesAsHtml` is off
by default, `src/config/SettingsStore.h:447`), and the cell text goes into
the Markdown unescaped. The browser renderer
(`resources/preview/preview.js`) stashes the formulas before `marked` and
restores them after the first sanitizer — so the raw `<` of a restored
formula reaches the HTML, the parser reads `<y^{+}` as an unknown tag, and
everything after it becomes that tag's attributes. The cell shows `$0`
instead of `$0<y^{+}<5$`.

The upstream pipeline does not have either defect: PaddleX knows `<ecel>`
(OTSL-v1.0, six tags) and escapes the cell text when it builds the HTML.

## 2. Goals, non-goals, anti-goals

**Goals**

- The table the app shows is the table the model read.
- The repair is general: every model that answers in OTSL (PaddleOCR-VL-1.8,
  MinerU) benefits, and so does every consumer of the result (the preview,
  the WYSIWYG editor, the HTML/PDF/DOCX export).
- The document stays faithful: the Markdown, the exported `.md` and the
  candidate image of the decision task carry the model's own bytes.
- The repair is covered by the test suite.

**Non-goals**

- The layout stage. The demo's page structure comes from PP-DocLayoutV4,
  which is not in the GGUF (the recognition model only); the app's layout
  stays MinerU's. The structure *of the table* comes from the recognition
  model, and that part is already right.
- The row the model itself got wrong: its `Распределение температуры` row
  carries four slots where the grid has five. The app cannot invent the
  missing span; it may only keep the other rows aligned.
- The decision and fix tasks: they work on the block's raw text, which the
  defects never touch.

**Anti-goals**

- No heuristics that guess the model's structure (no "the row looks short, so
  probably ..."). The repair reads the tokens the model wrote.
- No change of the default output format: the tables stay Markdown tables
  unless the user switches the setting.

## 3. Constraints

- **The document text stays raw.** Measured: Pandoc reads a math span
  verbatim (`$0<y^{+}<5$` → `\(0<y^{+}<5\)`), so escaping in the document
  would put `&lt;` inside the LaTeX of the DOCX export. The candidate image
  of the decision task is painted from the same text (`blockDisplayText` →
  `renderBlockText`), so an escaped "&lt;" would be painted into the picture
  the checker reads. Escaping belongs where the text becomes HTML — the
  browser renderer.
- **There is one place where the text becomes HTML.** `preview.js` holds
  `protectMath`/`restoreMath`; `export.html` loads `preview.js` and reuses
  them, so one function covers the preview and the HTML/PDF export.
- **OTSL-v1.0 has six tags.** `<fcel>` a cell with text, `<ecel>` an empty
  cell, `<nl>` the end of a row, `<lcel>`/`<ucel>`/`<xcel>` the slots merged
  with the left, the upper or both neighbours (PaddleX
  `paddlex/inference/pipelines/paddleocr_vl/uilts.py`).
- The repo's rules: CMake, no hardcoded behaviour outside the profile files,
  every decision as an ADR in `docs/07-glossary.md`, the docs bilingual.
- The sandbox: the WebEngine tests die with SIGTRAP here, so a change in the
  browser renderer cannot be verified automatically in this environment.

## 4. The approaches

**A. The renderer and the OTSL reader (chosen).** The OTSL vocabulary and
the grid in C++ (`src/parsers/OtslTable.cpp`), the escaping of the restored
formula in the browser renderer (`resources/preview/preview.js`). The
document, the candidate image and the exported `.md` keep the model's bytes;
only the HTML escapes them. The C++ part is covered by `ctest`; the JS part
is verified in the app by the user.

**B. Only C++.** Escape the `<` in the cell text while the document is
built. Verifiable here at once, but it breaks the DOCX export (Pandoc gets
`&lt;` inside the LaTeX), shows up in the editor's source, and leaves the
text blocks — a formula with a `<` in a paragraph loses its tail the same
way.

**C. Minimal.** Only `<ecel>` and the grid; the formulas are repaired by the
"Keep tables as HTML" setting. Everything stays in C++, but the defect stays
in the text blocks and in the exported `.md`, and the user has to know about
the setting.

## 5. The design

### 5.1 The OTSL reader (C++)

- The vocabulary grows to the six tags of OTSL-v1.0: `containsOtslTable` and
  the token pattern in `formatOtslTable` learn `<ecel>`.
- `<ecel>` is a cell that occupies a slot and carries no text — upstream's
  semantics. It may carry a span like any other cell (a following
  `<lcel>`/`<ucel>` widens it).
- The grid: the rows are padded to the grid's width, so a row the model
  wrote short does not stand under the wrong headers. The app pads to the
  widest row and keeps every cell; upstream truncates a row that is too long
  instead. The difference is deliberate: the app loses nothing, and the
  column count stays what the widest row says.
- The HTML path emits the empty `<td>`; the Markdown path emits the empty
  cell.

### 5.2 The renderer (JS)

- `restoreMath` escapes the formula it puts back into the HTML: `&` first,
  then `<`. The browser then reads the formula as text, and KaTeX renders
  the characters the model wrote.
- One function, one place: `preview.js` is loaded by `export.html` too, so
  the preview, the HTML export and the PDF export are covered by the same
  change.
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
  read that table without a loss. The budget is not the bottleneck; it is
  recorded as a measured fact, not changed.

## 6. The tests

- `tests/test_det_parser.cpp`:
  - `<ecel>` is recognized as a table and occupies a slot with an empty
    text;
  - an empty cell may carry a span;
  - a row the model wrote short is padded to the grid's width;
  - a formula with a `<` stays raw in the Markdown — the document is
    faithful, and the escaping belongs to the renderer.
- The fixture `tests/fixtures/otsl/paddleocr-vl-1.8-table.txt` is the real
  reply of PaddleOCR-VL-1.8 to the user's table. The test parses it and
  checks the cells: the formulas are whole, the empty cells are empty, the
  row that the model wrote short does not shift the others.
- The browser renderer has no automated test in this environment (the
  WebEngine tests cannot run in the sandbox): its verification is the app
  itself — the table in the preview and in the exported HTML/PDF.

## 7. The docs

- ADR 363 in `docs/07-glossary.md` and `.ru.md`: the two defects, the
  measured reasons for the layers, and the vocabulary of OTSL-v1.0.
- `docs/20-model-paddleocr-vl-1.8.md` and `.ru.md`: the OTSL vocabulary the
  model answers in, the measured visual budget, the prompt contract, and
  the two defects with their repair.
- `docs/09-tasks-and-verification.md` and `.ru.md`: the table output
  contract (the six tags, the empty cell, the raw formula).
- `docs/19-testing.md` and `.ru.md`: the new fixture-based case.

## 8. For the builder

Files: `src/parsers/OtslTable.cpp`, `resources/preview/preview.js`,
`tests/test_det_parser.cpp`, `tests/fixtures/otsl/paddleocr-vl-1.8-table.txt`,
`tests/CMakeLists.txt` (the fixture), the docs above.

Acceptance:

1. `formatOtslTable` knows `<ecel>`: the fixture's rows carry the right
   number of cells, the empty cells are empty, and the short row does not
   shift the rows below it.
2. The Markdown of the fixture keeps the formulas whole (raw `<`).
3. `restoreMath` escapes `&` and `<`; the formulas reach KaTeX as text.
4. `scripts/check.sh` is green (the three WebEngine tests fail in this
   environment for an unrelated reason — the sandbox forbids the Chromium
   mach port).
5. The ADR and the manuals are written in both languages.
