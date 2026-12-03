#pragma once

#include <QString>

namespace gladocr {

bool containsOtslTable(const QString &text);

QString formatOtslTable(QString text, bool tablesAsHtml);

}  // namespace gladocr
