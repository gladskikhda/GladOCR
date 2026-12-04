# Table output repair (the OTSL grid and the browser renderer) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The table the app shows is the table the model read — in the Markdown mode and in the HTML mode, in the preview, in the export and in the candidate picture of the decision task.

**Architecture:** The OTSL reader in C++ becomes a grid reader: every slot of the reply takes one column of the grid, a merge slot grows the cell it points at (the cell above **at that column**), and the empty cell `<ecel>` of OTSL-v1.0 takes its own slot. The browser renderer escapes the formula it puts back into the HTML, so a `<` inside a formula stays text and reaches KaTeX whole. The document keeps the model's own bytes — the escaping happens where the text becomes HTML, nowhere else.

**Tech Stack:** Qt 6 / C++ / QML, CMake, `QRegularExpression`, the preview bundle (marked + KaTeX + DOMPurify) in `resources/preview/`, ctest.

## Global Constraints

- The base stack (Qt/C++/QML) does not change; the build stays CMake.
- **The document text stays raw.** No escaping of `<` in the C++ path: Pandoc reads a math span verbatim (`$0<y^{+}<5$` → `\(0<y^{+}<5\)`), and the candidate image of the decision task is painted from the same text (`blockDisplayText` → `renderBlockText`).
- **The cell text is the model's own bytes.** The app does not de-hyphenate the scan: «логарифмне-ского» stays as the model wrote it.
- Every slot of an OTSL reply takes one column of the grid; the grid's width is the number of slots in the widest row; a short row is padded, never guessed.
- The limits stay: `kMaxTableRows` (4096) and `kMaxTableColumns` (512) clamp both branches.
- The reader stays linear in the number of slots — a reply of 30 000 slots is formatted in milliseconds (`tests/test_det_parser.cpp`).
- Comments only where the code cannot be understood from the names; no comments that restate the code.
- Every decision is recorded as **ADR 363** in `docs/07-glossary.md` and its Russian mirror; the docs are bilingual (`*.ru.md`).
- The branch is `feature/new-models-2026-12`; the commits go there.
- The sandbox: `TMPDIR` points inside the repository (`TMPDIR="$PWD/tmp/check"`); the WebEngine tests run here (`test_preview_page`, `test_candidate_renderer`), the three editor tests die with SIGTRAP for an unrelated reason.

---

## The file map

| File | What it is after this plan |
| --- | --- |
| `src/parsers/OtslTable.cpp` | the grid reader: six OTSL tags, the slot model, the column rule, the two branches |
| `resources/preview/preview.js` | `restoreMath` escapes the formula it puts back into the HTML |
| `tests/fixtures/otsl/paddleocr-vl-1.8-boundary-layers.txt` | the real reply of PaddleOCR-VL-1.8 to the table of the handbook |
| `tests/CMakeLists.txt` | the path of the fixture for `test_det_parser` |
| `tests/test_det_parser.cpp` | the grid tests: the empty cell, the real reply, the covered slot |
| `tests/test_preview_page.cpp` | the renderer's test: a formula with a `<` reaches KaTeX whole |
| `tests/test_candidate_renderer.cpp` | the candidate's test: the picture keeps the tail of the formula |
| `docs/07-glossary.md` (+ `.ru.md`) | ADR 363 |
| `docs/09-tasks-and-verification.md` (+ `.ru.md`) | §7 — the table output contract; §11 — the code map |
| `docs/19-testing.md` (+ `.ru.md`) | the list of the committed fixtures |
| `docs/20-model-paddleocr-vl-1.8.md` (+ `.ru.md`) | §8 — the three defects and their repair |

---

### Task 1: The OTSL grid reader

**Files:**
- Create: `tests/fixtures/otsl/paddleocr-vl-1.8-boundary-layers.txt`
- Modify: `src/parsers/OtslTable.cpp`
- Modify: `tests/CMakeLists.txt` (the fixture path for `test_det_parser`)
- Test: `tests/test_det_parser.cpp`

**Interfaces:**
- Consumes: `escapeTableCell`, `convertMath`, `stripServiceTokens` (`src/parsers/DetTokenFormat.h`), `kMaxTableColumns` and `kMaxTableRows` (`src/parsers/TableLimits.h`).
- Produces: `formatOtslTable(QString text, bool tablesAsHtml)` — the signature does not change. The Markdown branch writes one cell per slot (the content or empty); the HTML branch writes the cells with their `colspan`/`rowspan`, the cell above found by the column of the slot.

- [ ] **Step 1: Put the real reply into the fixtures**

The reply of PaddleOCR-VL-1.8 to the table of the handbook — the stand's crop of `tests/fixtures/orientation-corpus/8_8_eq_table_insane.png`, the prompt `Table Recognition:` — is cached by the stand and committed in its report:

```sh
mkdir -p tests/fixtures/otsl
cp OCRtest/tables/work/replies/paddleocr-vl-1.8-boundary-layers.txt \
   tests/fixtures/otsl/paddleocr-vl-1.8-boundary-layers.txt
```

The cache is gitignored; the copy is not. Check that the copy is the block of the report (they are equal, byte for byte):

```sh
sed -n '105p' OCRtest/tables/report.md | tr -d '\n' > tmp/report-block.txt
tr -d '\n' < tests/fixtures/otsl/paddleocr-vl-1.8-boundary-layers.txt > tmp/fixture-block.txt
diff tmp/report-block.txt tmp/fixture-block.txt && echo "the fixture is the report's block"
```

Expected: `the fixture is the report's block` and no diff output.

- [ ] **Step 2: Give the test the path of the fixture**

In `tests/CMakeLists.txt`, right after the `target_link_libraries(test_det_parser …)` block:

```cmake
# The reply of PaddleOCR-VL-1.8 to the table of the handbook: the grid the
# reader has to reproduce (ADR 363).
target_compile_definitions(test_det_parser PRIVATE
    GLADOCR_OTSL_FIXTURE="${CMAKE_SOURCE_DIR}/tests/fixtures/otsl/paddleocr-vl-1.8-boundary-layers.txt"
)
```

- [ ] **Step 3: Write the failing tests**

Add `#include <QFile>` to the includes of `tests/test_det_parser.cpp` (the file starts with `#include <QElapsedTimer>` / `#include <QtTest>`), and add these three test methods to the `TestDetParser` class, after `otslSpanCellsKeepTheirSpans`:

```cpp
    // The empty cell of OTSL-v1.0 (<ecel>) is a cell of its own: it takes a
    // slot of the grid and carries no text. A reader that does not know the
    // token loses the slot — the row comes out short and its cells stand
    // under the wrong headers.
    void otslEmptyCellTakesASlotWithoutText()
    {
        const QString gfm = formatOtslTable(QStringLiteral("<fcel>a<nl><fcel>b<ecel><fcel>c<nl>"), false);
        QCOMPARE(gfm, QStringLiteral("| a |  |  |\n| --- | --- | --- |\n| b |  | c |"));

        const QString html = formatOtslTable(QStringLiteral("<fcel>a<nl><fcel>b<ecel><fcel>c<nl>"), true);
        QVERIFY(html.contains(QStringLiteral("<td>b</td>")));
        QVERIFY(html.contains(QStringLiteral("<td></td>")));
        QVERIFY(html.contains(QStringLiteral("<td>c</td>")));
        QVERIFY(!html.contains(QStringLiteral("ecel")));
    }

    // The reply of PaddleOCR-VL-1.8 to the table of the handbook (the
    // stand's crop, the prompt "Table Recognition:"): nine rows, five slots
    // in every row. The reader must place the cells the model wrote — the
    // empty cells of the last data row included — and must not shift the
    // rows below.
    void otslTheRealReplyKeepsItsGrid()
    {
        QFile file(QStringLiteral(GLADOCR_OTSL_FIXTURE));
        QVERIFY2(file.open(QIODevice::ReadOnly), qPrintable(file.errorString()));
        const QString reply = QString::fromUtf8(file.readAll());
        QVERIFY(containsOtslTable(reply));

        const QStringList lines = formatOtslTable(reply, false).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        QCOMPARE(lines.size(), 10);  // nine rows and the rule under the header
        for (const QString &line : lines)
            QCOMPARE(line.count(QLatin1Char('|')) - 1, 5);

        const QString html = formatOtslTable(reply, true);
        QVERIFY(html.contains(QStringLiteral("<th rowspan=\"2\">Параметры пограничного слоя</th>")));
        QVERIFY(html.contains(QStringLiteral("<th colspan=\"2\">Внутренний пристенный слой</th>")));
        QVERIFY(html.contains(QStringLiteral("<th rowspan=\"2\">Область логарифмне-ского закона (закона стенки)</th>")));
        QVERIFY(html.contains(QStringLiteral("<td>Вязкий подслой</td>")));
        QVERIFY(html.contains(QStringLiteral("<td>Переходный слой</td>")));
        QVERIFY(html.contains(QStringLiteral("<td>Закон следа</td>")));
    }

    // The covered slot (<ucel>) takes a column of its own: the cell above it
    // — the one at that column — is spanned down, and the cells that follow
    // keep their columns. The header of the real reply says it: the rowspan
    // belongs to «Область логарифмне-ского закона», not to the cell on the
    // left, which covers two columns.
    void otslTheCoveredSlotSpansTheCellAboveItsColumn()
    {
        const QString html = formatOtslTable(QStringLiteral("<fcel>a<fcel>b<lcel><fcel>c<fcel>d<nl><ucel><fcel>e<fcel>f<ucel><fcel>g<nl>"), true);
        QVERIFY(html.contains(QStringLiteral("<th rowspan=\"2\">a</th>")));
        QVERIFY(html.contains(QStringLiteral("<th colspan=\"2\">b</th>")));
        QVERIFY(html.contains(QStringLiteral("<th rowspan=\"2\">c</th>")));
        QVERIFY(!html.contains(QStringLiteral("<th rowspan=\"2\">b</th>")));
        QVERIFY(html.contains(QStringLiteral("<td>e</td>")));
        QVERIFY(html.contains(QStringLiteral("<td>f</td>")));
        QVERIFY(html.contains(QStringLiteral("<td>g</td>")));
    }
```

`std::as_const` is not used in the test — the container is a local `const QStringList`, so the range-for binds a reference to it.

- [ ] **Step 4: Run the tests to see them fail**

```sh
cmake --build build -j 6 && ctest --test-dir build -R test_det_parser --output-on-failure
```

Expected: FAIL. `otslEmptyCellTakesASlotWithoutText` fails on the `<ecel>` literal (`<td>&lt;ecel&gt;</td>` instead of `<td></td>`), `otslTheRealReplyKeepsItsGrid` fails on the row with the literal and on the rowspan of the third header cell, `otslTheCoveredSlotSpansTheCellAboveItsColumn` fails on `<th rowspan="2">b</th>`.

- [ ] **Step 5: Write the grid reader**

Replace `src/parsers/OtslTable.cpp` with this file:

```cpp
#include "parsers/OtslTable.h"

#include "core/ServiceMarkers.h"
#include "parsers/DetTokenFormat.h"
#include "parsers/TableLimits.h"

#include <QRegularExpression>
#include <QStringList>
#include <QVector>

#include <algorithm>

namespace gladocr {

bool containsOtslTable(const QString &text)
{
    static const QRegularExpression re(QStringLiteral(R"(<\s*/?(?:fcel|ecel|lcel|ucel|xcel|nl)\s*>)"), QRegularExpression::CaseInsensitiveOption);
    return re.match(text).hasMatch();
}

namespace {

struct OtslHtmlCell {
    QString text;  // unescaped cell content
    int colspan = 1;
    int rowspan = 1;
    int column = 0;  // the grid column the cell starts at
    int row = 0;     // the grid row the cell starts at
};

// How the cell slot being closed relates to its neighbours' spans.
enum class OtslCellKind { Content, Empty, CoveredLeft, CoveredUp, CoveredBoth };

struct OtslSlot {
    OtslCellKind kind = OtslCellKind::Content;
    QString text;
};

}  // namespace

QString formatOtslTable(QString text, bool tablesAsHtml)
{
    static const QRegularExpression tokenRe(QStringLiteral(R"(<\s*/?(fcel|ecel|lcel|ucel|xcel|nl)\s*>)"), QRegularExpression::CaseInsensitiveOption);

    // LFM2.5-VL drift: cells may be separated by CLOSING </fcel> tags and rows
    // by plain newlines instead of <nl>; a stray <table>/</table> wrapper can
    // wrap everything. Normalize before tokenizing.
    QString work = text;
    const bool hadRowBreaks = work.contains(QStringLiteral("<nl"));
    static const QRegularExpression rowEndCloseRe(QStringLiteral(R"(</fcel>[ \t]*(?=\n|$))"));
    work.replace(rowEndCloseRe, QStringLiteral("<nl>"));
    work.replace(QStringLiteral("</fcel>"), QStringLiteral("<fcel>"));
    work.remove(QStringLiteral("<table>"));
    work.remove(QStringLiteral("</table>"));
    if (!hadRowBreaks)
        work.replace(QLatin1Char('\n'), QStringLiteral("<nl>"));
    text = work;

    QVector<QVector<OtslSlot>> slotRows;
    QVector<OtslSlot> slotRow;
    QString pending;  // content accumulated for the current cell
    bool haveCell = false;
    OtslCellKind kind = OtslCellKind::Content;
    int pos = 0;

    auto flushCell = [&]() {
        if (!haveCell && !pending.trimmed().isEmpty()) {
            // Content between <nl> tokens with no opening <fcel> (a leaked
            // formula fragment uses bare <nl> separators): treat it as a
            // cell of its own.
            haveCell = true;
            kind = OtslCellKind::Content;
        }
        if (!haveCell) {
            pending.clear();
            return;
        }
        OtslSlot slot;
        slot.kind = kind;
        if (kind == OtslCellKind::Content)
            slot.text = stripServiceTokens(pending);
        slotRow.append(slot);
        pending.clear();
        haveCell = false;
    };

    QRegularExpressionMatchIterator it = tokenRe.globalMatch(text);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        pending += text.mid(pos, m.capturedStart() - pos);
        pos = m.capturedEnd();

        const QString token = m.captured(1).toLower();
        if (token == QLatin1String("nl")) {
            flushCell();
            if (!slotRow.isEmpty())
                slotRows.append(slotRow);
            slotRow.clear();
        } else {
            flushCell();
            haveCell = true;
            if (token == QLatin1String("fcel"))
                kind = OtslCellKind::Content;
            else if (token == QLatin1String("ecel"))
                kind = OtslCellKind::Empty;
            else if (token == QLatin1String("lcel"))
                kind = OtslCellKind::CoveredLeft;
            else if (token == QLatin1String("ucel"))
                kind = OtslCellKind::CoveredUp;
            else
                kind = OtslCellKind::CoveredBoth;
        }
    }
    flushCell();
    if (!slotRow.isEmpty())
        slotRows.append(slotRow);

    if (slotRows.isEmpty())
        return convertMath(work);

    if (slotRows.size() > kMaxTableRows)
        slotRows.resize(kMaxTableRows);

    int cols = 1;
    for (const QVector<OtslSlot> &r : std::as_const(slotRows))
        cols = (std::max)(cols, static_cast<int>(r.size()));
    cols = (std::min)(cols, kMaxTableColumns);

    if (cols == 1) {
        QStringList lines;
        for (const QVector<OtslSlot> &r : std::as_const(slotRows)) {
            if (r.isEmpty())
                continue;
            const OtslSlot &slot = r.first();
            lines << (slot.kind == OtslCellKind::Content ? escapeTableCell(slot.text) : QString());
        }
        return lines.join(QLatin1Char('\n'));
    }

    if (!tablesAsHtml) {
        QString out;
        auto writeRow = [&](const QVector<OtslSlot> &r) {
            QString line = QStringLiteral("|");
            for (int c = 0; c < cols; ++c) {
                QString val;
                if (c < r.size() && r.at(c).kind == OtslCellKind::Content)
                    val = escapeTableCell(r.at(c).text);
                line += QLatin1Char(' ') + val + QStringLiteral(" |");
            }
            out += line + QLatin1Char('\n');
        };

        writeRow(slotRows.first());
        out += QLatin1Char('|');
        for (int c = 0; c < cols; ++c)
            out += QStringLiteral(" --- |");
        out += QLatin1Char('\n');
        for (int r = 1; r < slotRows.size(); ++r)
            writeRow(slotRows.at(r));

        return out.trimmed();
    }

    // The HTML grid: every slot of a row takes one column of the grid, and
    // the cell a merge slot points at grows over the column it covers.
    QVector<OtslHtmlCell> cells;
    QVector<QVector<int>> rowCells;  // the cells that start in each row
    QVector<QVector<int>> grid;      // the cell occupying each position

    auto occupy = [&](int row, int column, int cell) {
        if (row >= rowCells.size()) {
            rowCells.resize(row + 1);
            grid.resize(row + 1);
        }
        if (column >= grid.at(row).size())
            grid[row].resize(column + 1, -1);
        grid[row][column] = cell;
    };

    for (int r = 0; r < slotRows.size(); ++r) {
        const QVector<OtslSlot> &rowSlots = slotRows.at(r);
        int column = 0;
        int lastCell = -1;  // the cell this row started last
        for (const OtslSlot &slot : rowSlots) {
            if (slot.kind == OtslCellKind::Content || slot.kind == OtslCellKind::Empty) {
                OtslHtmlCell cell;
                cell.text = slot.kind == OtslCellKind::Content ? convertMath(slot.text) : QString();
                cell.column = column;
                cell.row = r;
                cells.append(cell);
                const int index = cells.size() - 1;
                occupy(r, column, index);
                rowCells[r].append(index);
                lastCell = index;
                ++column;
                continue;
            }
            bool covered = false;
            if (slot.kind == OtslCellKind::CoveredLeft || slot.kind == OtslCellKind::CoveredBoth) {
                if (lastCell >= 0) {
                    ++cells[lastCell].colspan;
                    occupy(r, column, lastCell);
                    covered = true;
                }
            }
            if (slot.kind == OtslCellKind::CoveredUp || slot.kind == OtslCellKind::CoveredBoth) {
                int above = -1;
                if (r > 0 && column < grid.at(r - 1).size())
                    above = grid.at(r - 1).at(column);
                if (above >= 0) {
                    ++cells[above].rowspan;
                    occupy(r, column, above);
                    covered = true;
                }
            }
            if (!covered) {
                OtslHtmlCell cell;
                cell.column = column;
                cell.row = r;
                cells.append(cell);
                const int index = cells.size() - 1;
                occupy(r, column, index);
                rowCells[r].append(index);
                lastCell = index;
            }
            ++column;
        }
    }

    QString out = QStringLiteral("<table>\n<tbody>\n");
    for (int r = 0; r < slotRows.size(); ++r) {
        out += QStringLiteral("<tr>");
        const QString tag = (r == 0) ? QStringLiteral("th") : QStringLiteral("td");
        int column = 0;
        for (const int index : std::as_const(rowCells.at(r))) {
            if (column >= kMaxTableColumns)
                break;
            const OtslHtmlCell &cell = cells.at(index);
            const int colspan = (std::min)(cell.colspan, kMaxTableColumns - column);
            const int rowspan = (std::min)(cell.rowspan, kMaxTableRows);
            out += QLatin1Char('<') + tag;
            if (colspan > 1)
                out += QStringLiteral(" colspan=\"%1\"").arg(colspan);
            if (rowspan > 1)
                out += QStringLiteral(" rowspan=\"%1\"").arg(rowspan);
            out += QLatin1Char('>') + cell.text.simplified().toHtmlEscaped() + QStringLiteral("</") + tag + QLatin1Char('>');
            column += colspan;
        }
        out += QStringLiteral("</tr>\n");
    }
    out += QStringLiteral("</tbody>\n</table>");
    return out;
}

}  // namespace gladocr
```

Note the two names that are not free in Qt: a local variable may not be called `slots` (`slots` is a macro) — the code above uses `rowSlots`.

- [ ] **Step 6: Run the tests to see them pass**

```sh
cmake --build build -j 6 && ctest --test-dir build -R test_det_parser --output-on-failure
```

Expected: `otslEmptyCellTakesASlotWithoutText`, `otslTheRealReplyKeepsItsGrid` and `otslTheCoveredSlotSpansTheCellAboveItsColumn` PASS. `otslSpanCellsKeepTheirSpans` FAILS — it still expects `rowspan="3"` (Step 7 fixes it).

- [ ] **Step 7: Update the expectation of the span test**

In `tests/test_det_parser.cpp`, the test `otslSpanCellsKeepTheirSpans` holds the old counting: the covered slot used to take no column, so the second `<ucel>` found the same cell above again and the rowspan grew to three. The covered slot takes its own column now, so the cell above is spanned twice:

```cpp
    // The span bookkeeping the covered cells (<lcel>/<ucel>/<xcel>) rely on:
    // <lcel> widens the previous cell's colspan, a covered slot above the
    // table's first row feeds the cell above (rowspan) and leaves no cell of
    // its own. Every slot takes a column of the grid, the covered one too:
    // the second <ucel> of this reply stands in the third column, where the
    // row above has no cell, so it leaves an empty cell and the cell above
    // is spanned twice.
    void otslSpanCellsKeepTheirSpans()
    {
        const QString gfm = formatOtslTable(QStringLiteral("<fcel>a<lcel><fcel>b<lcel><nl>"), false);
        QCOMPARE(gfm, QStringLiteral("| a |  | b |  |\n| --- | --- | --- | --- |"));

        const QString html = formatOtslTable(QStringLiteral("<fcel>a<fcel>b<nl><fcel>x<ucel><ucel><nl>"), true);
        QVERIFY(html.contains(QStringLiteral("<th>a</th>")));
        QVERIFY(html.contains(QStringLiteral("<th rowspan=\"2\">b</th>")));
        QVERIFY(html.contains(QStringLiteral("<td>x</td>")));
    }
```

- [ ] **Step 8: Run the whole parser suite**

```sh
cmake --build build -j 6 && ctest --test-dir build -R "test_det_parser|test_page_document|test_block_box_map|test_exporter" --output-on-failure
```

Expected: PASS. The linear guards (`otslTableGridIsClamped`, `otslSpanHeavyRowStaysLinear`) stay green — the grid is built in one pass.

- [ ] **Step 9: Commit**

```sh
git add src/parsers/OtslTable.cpp tests/test_det_parser.cpp tests/CMakeLists.txt \
        tests/fixtures/otsl/paddleocr-vl-1.8-boundary-layers.txt
git commit -m "fix: the OTSL reader keeps the grid the model wrote

The empty cell of OTSL-v1.0 takes its slot, and the cell above a
covered slot is found by the column of the slot — the rowspan lands on
the cell the model pointed at and the rows keep their columns."
```

---

### Task 2: The renderer escapes the formula it puts back

**Files:**
- Modify: `resources/preview/preview.js`
- Test: `tests/test_preview_page.cpp`, `tests/test_candidate_renderer.cpp`

**Interfaces:**
- Consumes: the preview bundle's pipeline — `protectMath` → `marked` → `DOMPurify` → `restoreMath` → `DOMPurify` → KaTeX (`resources/preview/preview.js`); the same pair is used by `resources/preview/export.js`, so the HTML and PDF export share the fix.
- Produces: `restoreMath(html, store)` — the same signature; the formula it puts back is escaped, so it reaches the DOM as text.

- [ ] **Step 1: Write the failing test of the preview page**

In `tests/test_preview_page.cpp`, add the slot

```cpp
    void keepsAFormulaWithALessSignWhole();
```

and the method:

```cpp
// A formula with a «<» in it must reach the page whole: the renderer puts
// the formula back into the HTML after the sanitizer, and a raw «<» there
// is read by the HTML parser as the start of a tag — the cell keeps «$0» and
// loses the tail of the formula (ADR 363).
void TestPreviewPage::keepsAFormulaWithALessSignWhole()
{
    loadPage();

    render(QStringLiteral("| a | b |\n| --- | --- |\n| $0<y^{+}<5$ | x |\n"), false);

    QCOMPARE(evaluate(QStringLiteral("document.querySelectorAll('table').length")), QStringLiteral("1"));
    const QString latex = evaluate(QStringLiteral("(function(){var a=document.querySelector('table td annotation');return a?a.textContent:'NONE';})()"));
    QVERIFY2(latex.contains(QStringLiteral("y^{+}")), qPrintable(latex));
    QVERIFY2(latex.contains(QStringLiteral("<5")), qPrintable(latex));
}
```

The KaTeX annotation carries the source LaTeX of the formula, so it says whether the whole formula reached the DOM.

- [ ] **Step 2: Run the test to see it fail**

```sh
cmake --build build -j 6 && ctest --test-dir build -R test_preview_page --output-on-failure
```

Expected: FAIL — `latex` is `NONE` (the cell holds «$0», the tail is eaten as tag attributes) or the tail is missing.

- [ ] **Step 3: Escape the formula in `restoreMath`**

In `resources/preview/preview.js`, replace

```js
function restoreMath(html, store) {
  return html.replace(/\uE000MATH(\d+)\uE001/g, function(_, i) { return store[+i]; });
}
```

with

```js
// The text of a formula that comes from an HTML table arrives already
// escaped («&lt;»): escaping it again would put «&amp;lt;» into the
// formula, and KaTeX would not parse it. A raw «&» that is not the
// start of an entity becomes «&amp;» — the same rule the DOM follows.
function escapeMathText(text) {
  return text
    .replace(/&(?!(?:[a-zA-Z][a-zA-Z0-9]*|#\d+|#x[0-9a-fA-F]+);)/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;");
}

function restoreMath(html, store) {
  // The formula goes back into the HTML after the sanitizer: a raw «<» in it
  // would be read as the start of a tag and the tail of the formula would be
  // lost. The characters stay text — KaTeX reads them back from the DOM.
  return html.replace(/\uE000MATH(\d+)\uE001/g, function(_, i) {
    return escapeMathText(store[+i]);
  });
}
```

- [ ] **Step 4: Run the test to see it pass**

```sh
cmake --build build -j 6 && ctest --test-dir build -R test_preview_page --output-on-failure
```

Expected: PASS — the annotation holds `0<y^{+}<5`.

- [ ] **Step 5: Write the test of the candidate picture**

The candidate of the decision task is painted from the same text through the same page (`src/app/CandidateRenderer.cpp:211` loads `preview.html`), so a formula that loses its tail in the preview loses it in the picture the checker reads.

In `tests/test_candidate_renderer.cpp`, add the slot

```cpp
    void paintsAFormulaWithALessSignWhole();
```

and the method (after `keepsAFormulaWholeOnANarrowPage`):

```cpp
// The candidate is painted from the block's text through the same renderer as
// the preview: a formula with a «<» in it must reach the picture whole — a
// candidate that lost its tail is another text (ADR 260, ADR 363).
void CandidateRendererTest::paintsAFormulaWithALessSignWhole()
{
    QString error;
    bool ok = false;
    const QImage whole = renderCandidate(QStringLiteral("$0<y^{+}<5$"), &ok, &error);
    QVERIFY2(ok, qPrintable(error));
    QVERIFY(!whole.isNull());

    bool truncatedOk = false;
    const QImage truncated = renderCandidate(QStringLiteral("$0"), &truncatedOk, &error);
    QVERIFY2(truncatedOk, qPrintable(error));
    QVERIFY(!truncated.isNull());

    QVERIFY2(whole.width() > truncated.width(),
             qPrintable(QStringLiteral("the candidate of the whole formula is %1 px wide, the truncated one %2 px").arg(whole.width()).arg(truncated.width())));
}
```

- [ ] **Step 6: Run the test**

```sh
cmake --build build -j 6 && ctest --test-dir build -R test_candidate_renderer --output-on-failure
```

Expected: PASS.

- [ ] **Step 7: Commit**

```sh
git add resources/preview/preview.js tests/test_preview_page.cpp tests/test_candidate_renderer.cpp
git commit -m "fix: a formula with a less sign reaches the page whole

The renderer puts the formula back into the HTML after the sanitizer;
a raw «<» there was read as the start of a tag and the tail of the
formula was lost — in the preview, in the export and in the candidate
picture of the decision task."
```

---

### Task 3: The decisions and the manuals

**Files:**
- Modify: `docs/07-glossary.md`, `docs/07-glossary.ru.md` (ADR 363)
- Modify: `docs/09-tasks-and-verification.md`, `docs/09-tasks-and-verification.ru.md`
- Modify: `docs/19-testing.md`, `docs/19-testing.ru.md`
- Modify: `docs/20-model-paddleocr-vl-1.8.md`, `docs/20-model-paddleocr-vl-1.8.ru.md`

**Interfaces:**
- Consumes: the behaviour of Tasks 1 and 2 (the six tags, the slot model, the grid rule, the escaped formula).
- Produces: ADR 363 and the manuals that read it.

- [ ] **Step 1: Write ADR 363 (English)**

In `docs/07-glossary.md`, at the end of the `### Models & tasks` section (right after ADR 362, before the `### Verification & fix` heading), add:

```markdown
- **363.** The table output is repaired in two places, and the document stays
  raw in between. Three defects of the app made a table that PaddleOCR-VL-1.8
  read perfectly come out wrong: the OTSL reader did not know `<ecel>`, the
  empty cell of OTSL-v1.0, so the token stayed in the text and the row lost
  the slots it had; the HTML branch found the cell above a covered slot by
  the count of the closed cells and not by the column of the slot, so the
  rowspan landed on the wrong cell and the rows after it slid left; and a
  `<` inside a formula reached the HTML raw, where the parser read it as the
  start of a tag and the tail of the formula was lost. The repair follows the
  model of the upstream pipeline (PaddleX `uilts.py`): every slot of the
  reply takes one column of the grid, `<lcel>` widens the cell on the left,
  `<ucel>` is covered by the cell above *at that column*, and the grid's
  width is the number of slots in the widest row. The escaping of the `<`
  belongs to the browser renderer (`restoreMath` escapes the formula it puts
  back into the HTML) and to nowhere else: Pandoc reads a math span verbatim,
  so an escaped `&lt;` inside the document would reach the DOCX export, and
  the candidate picture of the decision task is painted from the same raw
  text. The cell text stays the model's own bytes — the app does not
  de-hyphenate the scan. One consequence for the projects that already
  exist: the canonical text of an OTSL table changes, so an old project
  loses the wording the user had written by hand on a page with such a table
  (the page is rebuilt from its blocks); a page without an OTSL table is
  untouched. The fixture of the grid is the real reply of PaddleOCR-VL-1.8
  to the table of the handbook (`tests/fixtures/otsl/`); the design is
  `docs/superpowers/specs/2026-12-04-table-output-design.md`.
```

- [ ] **Step 2: Write ADR 363 (Russian)**

Write the same ADR in `docs/07-glossary.ru.md` at the end of the matching section (before `### Проверка и исправление`), in the language of the file.

- [ ] **Step 3: The table output contract in docs/09**

In `docs/09-tasks-and-verification.md` §7 (`## 7. Formulas (ADR 194–196, 354)`), add a paragraph after the first bullet:

```markdown
- A table comes from the recognition model in one of two forms: the OTSL of
  PaddleOCR-VL-1.8 and MinerU (six tags — `<fcel>` a cell with text, `<ecel>`
  an empty cell, `<nl>` the end of a row, `<lcel>`/`<ucel>`/`<xcel>` the slots
  merged with the left, the upper or both neighbours) or the HTML of the
  models that answer with one. The OTSL becomes a grid: every slot takes one
  column, the grid's width is the number of slots in the widest row, and the
  cell above a covered slot is the one at that column (ADR 363). A merge is a
  span in the HTML mode and an empty cell in the Markdown mode, which has no
  span. The cell text is the model's own bytes.
```

And in §11 (`## 11. Where things live in the code`), add a row to the table:

```markdown
| The OTSL grid reader | `src/parsers/OtslTable.{h,cpp}` (ADR 363) |
```

Mirror both changes into `docs/09-tasks-and-verification.ru.md`.

- [ ] **Step 4: The fixtures list in docs/19**

In `docs/19-testing.md`, in the paragraph that starts `Committed fixtures:`, add `tests/fixtures/otsl/` (the reply of PaddleOCR-VL-1.8 to the table of the handbook, consumed by `test_det_parser` via `GLADOCR_OTSL_FIXTURE`). Mirror the change into `docs/19-testing.ru.md`.

- [ ] **Step 5: The defects in the model manual**

In `docs/20-model-paddleocr-vl-1.8.md` §8 (`## 8. Known limitations`), add:

```markdown
- **The table output.** The model answers in OTSL, and the app reads it as a
  grid (ADR 363): six tags, every slot takes one column, `<ucel>` is covered
  by the cell above at that column. Three defects of the app used to spoil
  the table — the unknown `<ecel>`, the covered slot that did not take its
  column, and the `<` of a formula that reached the HTML raw — all three
  are repaired; the reply of the model is the fixture of the test
  (`tests/fixtures/otsl/`).
```

Mirror the change into `docs/20-model-paddleocr-vl-1.8.ru.md`.

- [ ] **Step 6: Commit**

```sh
git add docs/07-glossary.md docs/07-glossary.ru.md \
        docs/09-tasks-and-verification.md docs/09-tasks-and-verification.ru.md \
        docs/19-testing.md docs/19-testing.ru.md \
        docs/20-model-paddleocr-vl-1.8.md docs/20-model-paddleocr-vl-1.8.ru.md
git commit -m "docs: the table output contract and the repair of the grid"
```

---

### Task 4: The whole tree green

**Files:** none — the verification only.

- [ ] **Step 1: Run the whole check**

```sh
TMPDIR="$PWD/tmp/check" JOBS=6 scripts/check.sh
```

Expected: the build succeeds, `ctest` is green except the three editor tests (`test_editor_page`, `test_editor_pull`, `test_editor_qml`), which die with SIGTRAP here for an unrelated reason — the sandbox forbids Chromium's Mach rendezvous. `clang-format` reports no diff and `qmllint` no warning.

- [ ] **Step 2: Check the format of the touched files**

```sh
clang-format --dry-run --Werror src/parsers/OtslTable.cpp tests/test_det_parser.cpp \
    tests/test_preview_page.cpp tests/test_candidate_renderer.cpp
```

Expected: no output and the exit code 0. If the formatter complains, run `clang-format -i` on the named files and rebuild.

- [ ] **Step 3: Confirm the fixture is committed and the reply is the model's**

```sh
git ls-files tests/fixtures/otsl/
git status --short OCRtest/tables/report.md
```

Expected: `tests/fixtures/otsl/paddleocr-vl-1.8-boundary-layers.txt` is listed, and the report has no changes.

- [ ] **Step 4: Commit anything left**

```sh
git status --short
git add -A && git commit -m "chore: the table output repair is green"
```

Expected: nothing to commit (the tree is clean).
