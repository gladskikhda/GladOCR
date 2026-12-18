#pragma once

#include <QByteArray>
#include <QString>

namespace gladllm {

QByteArray sha256File(const QString &path, bool *ok = nullptr);

}  // namespace gladllm