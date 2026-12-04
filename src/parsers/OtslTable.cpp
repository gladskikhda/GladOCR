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
