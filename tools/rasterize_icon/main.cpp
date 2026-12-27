// Rasterizes an SVG icon into PNGs at the given sizes.
//
// Usage:
//   rasterize_icon [--scale <ratio>] <in.svg> <outDir> <size> [<size>...]
//
// --scale scales and centers the SVG inside the canvas (0 < ratio <= 1).
// Use --scale 0.875 for macOS HIG ~80.5% Dock/iconset proportions.
//
// Requires Qt 6 with the QtSvg (and QtGui/QtCore) frameworks, e.g. compiled as:
//   clang++ -std=c++20 -fPIC -Wno-implicit-function-declaration \
//     -I<Qt>/lib/QtCore.framework/Headers \
//     -I<Qt>/lib/QtGui.framework/Headers \
//     -I<Qt>/lib/QtSvg.framework/Headers \
//     -F<Qt>/lib \
//     -Wl,-rpath,<Qt>/lib \
//     -framework QtSvg -framework QtGui -framework QtCore \
//     main.cpp -o rasterize_icon
//
// (On macOS the public module headers live inside each framework's Headers
// directory, not under <Qt>/include; the -Wno-implicit-function-declaration is
// needed because QtCore's qyieldcpu.h calls the __yield() builtin, and the
// rpath makes the framework dylibs findable at runtime.)
//
// This is a standalone regeneration helper; it is NOT part of the application
// build. The generated PNGs/ICO/ICNS live under resources/icons.
#include <cstdio>
#include <cstring>
#include <QDir>
#include <QImage>
#include <QPainter>
#include <QRectF>
#include <QSvgRenderer>

int main(int argc, char *argv[])
{
    int argIdx = 1;
    qreal scale = 1.0;
    if (argIdx + 1 < argc && std::strcmp(argv[argIdx], "--scale") == 0) {
        bool scaleOk = false;
        scale = QString::fromLocal8Bit(argv[argIdx + 1]).toDouble(&scaleOk);
        if (!scaleOk || scale <= 0.0 || scale > 1.0) {
            fprintf(stderr, "invalid --scale value: %s (expected 0 < ratio <= 1)\n", argv[argIdx + 1]);
            return 2;
        }
        argIdx += 2;
    }

    if (argc - argIdx < 3) {
        fprintf(stderr, "usage: rasterize_icon [--scale <ratio>] <in.svg> <outDir> <size> [<size>...]\n");
        return 2;
    }

    const QString inPath = QString::fromLocal8Bit(argv[argIdx]);
    const QString outDir = QString::fromLocal8Bit(argv[argIdx + 1]);

    QSvgRenderer renderer(inPath);
    if (!renderer.isValid()) {
        fprintf(stderr, "failed to load SVG: %s\n", qPrintable(inPath));
        return 1;
    }

    const QSize baseSize = renderer.defaultSize();
    if (baseSize.isEmpty()) {
        fprintf(stderr, "SVG has no viewBox / default size\n");
        return 1;
    }

    if (!QDir(outDir).exists() && !QDir().mkpath(outDir)) {
        fprintf(stderr, "cannot create outDir: %s\n", qPrintable(outDir));
        return 1;
    }

    bool ok = true;
    for (int i = argIdx + 2; i < argc; ++i) {
        const int size = QString::fromLocal8Bit(argv[i]).toInt();
        if (size <= 0) {
            fprintf(stderr, "invalid size: %s\n", argv[i]);
            ok = false;
            continue;
        }
        QImage img(size, size, QImage::Format_ARGB32);
        img.fill(Qt::transparent);
        {
            QPainter p(&img);
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            p.setRenderHint(QPainter::Antialiasing, true);
            const qreal side = size * scale;
            const qreal margin = (size - side) * 0.5;
            renderer.render(&p, QRectF(margin, margin, side, side));
            p.end();
        }
        const QString outFile = QDir(outDir).filePath(QStringLiteral("icon-%1.png").arg(size));
        if (!img.save(outFile, "PNG")) {
            fprintf(stderr, "failed to save %s\n", qPrintable(outFile));
            ok = false;
        } else {
            printf("wrote %s\n", qPrintable(outFile));
        }
    }

    return ok ? 0 : 1;
}