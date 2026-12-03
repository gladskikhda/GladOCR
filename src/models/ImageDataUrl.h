#pragma once

#include <QByteArray>
#include <QImage>
#include <QString>

namespace gladocr {

QByteArray encodeImageDataUrl(const QImage &image, const QByteArray &format = QByteArrayLiteral("png"), int quality = -1);

}  // namespace gladocr
