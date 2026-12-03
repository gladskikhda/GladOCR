#pragma once

#include <QByteArray>
#include <QString>

namespace gladocr {

QByteArray sha256File(const QString &path, bool *ok = nullptr);

}  // namespace gladocr