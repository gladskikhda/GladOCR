#include <QtTest>

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QPainter>
#include <QtWebEngineQuick/qtwebenginequickglobal.h>

#include "app/CandidateRenderer.h"
#include "core/ModelProfiles.h"

using namespace gladocr;

/**
 * @brief Integration test for the candidate renderer.
 *
 * The visual-diff decision (ADR 235) shows the model two pictures: the crop of
 * the block and the candidate painted back into an image. A candidate that
 * lost its tail, or that arrived framed by white margins, was judged as a
 * different text — 155 of 195 blocks of one corpus were rejected that way
 * (ADR 237). The render leg is therefore checked, not trusted.
 */
class CandidateRendererTest : public QObject
{
    Q_OBJECT

private slots:
    void keepsEveryLineOfALongCandidate();
    void paintsTheCandidateTightToTheInk();
    void paintsAFormulaAsMath();
    void paintsTheCandidateAtTheCropTypography();
    void keepsTheNextCandidateOutOfThePreviousType();
    void keepsTheLinesOfTheBlock();
    void derivesTheStyleFromTheCrop();
    void keepsAFormulaWholeOnANarrowPage();
    void paintsAFormulaWithALessSignWhole();
};

namespace {

void spinUntil(const std::function<bool()> &done, int timeoutMs = 60000)
{
    QElapsedTimer timer;
    timer.start();
    while (!done() && timer.elapsed() < timeoutMs)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    QVERIFY2(done(), "timed out waiting for the render callback");
}

QImage renderCandidate(const QString &text, bool *ok, QString *error)
{
    CandidateRenderer renderer;
    QImage image;
    bool finished = false;
    renderer.render(text, [&](bool success, const QImage &result, const QString &message) {
        *ok = success;
        *error = message;
        image = result;
        finished = true;
    });
    spinUntil([&]() { return finished; });
    return image;
}

// The rows of the image that carry ink: one band per painted line.
QList<QRect> inkBands(const QImage &image)
{
    QList<QRect> bands;
    const QImage gray = image.convertToFormat(QImage::Format_Grayscale8);
    int start = -1;
    for (int y = 0; y < gray.height(); ++y) {
        const uchar *row = gray.constScanLine(y);
        bool ink = false;
        for (int x = 0; x < gray.width(); ++x) {
            if (row[x] < 245) {
                ink = true;
                break;
            }
        }
        if (ink && start < 0)
            start = y;
        if (!ink && start >= 0) {
            bands.append(QRect(0, start, gray.width(), y - start));
            start = -1;
        }
    }
    if (start >= 0)
        bands.append(QRect(0, start, gray.width(), gray.height() - start));
    return bands;
}

QString longCandidate(int sentences)
{
    QString text;
    for (int i = 0; i < sentences; ++i)
        text += QStringLiteral("Sentence number %1 carries the words a long paragraph needs. ").arg(i);
    return text.trimmed();
}

// A candidate of exactly `lines` painted lines: the hard break (two trailing
// spaces) keeps every source line on a line of its own.
QString candidateOfLines(int lines)
{
    QStringList parts;
    for (int i = 0; i < lines; ++i)
        parts << QStringLiteral("Line %1 of the candidate.").arg(i + 1);
    return parts.join(QStringLiteral("  \n"));
}

}  // namespace

void CandidateRendererTest::keepsEveryLineOfALongCandidate()
{
    bool ok = false;
    QString error;
    const QImage shorter = renderCandidate(longCandidate(12), &ok, &error);
    QVERIFY2(ok, qPrintable(error));
    QVERIFY(!shorter.isNull());

    const QImage longer = renderCandidate(longCandidate(40), &ok, &error);
    QVERIFY2(ok, qPrintable(error));
    QVERIFY(!longer.isNull());

    // A candidate with far more text must paint a taller picture. A render
    // that drops the overflow onto a second page cuts both candidates at the
    // same place, and the tail of the longer one never reaches the picture.
    // The jump must clear a whole line: one extra sentence can still fit into
    // the trailing slack of the last line, and the wrap point then depends on
    // the platform's font metrics.
    QVERIFY2(longer.height() > shorter.height(), qPrintable(QStringLiteral("height %1 vs %2").arg(longer.height()).arg(shorter.height())));
    QVERIFY2(inkBands(longer).size() > inkBands(shorter).size(), qPrintable(QStringLiteral("lines %1 vs %2").arg(inkBands(longer).size()).arg(inkBands(shorter).size())));

    // Every line of the candidate must be painted. The page holds the text
    // with room to spare: a line that fell onto a second page would be a line
    // the model never saw.
    const QImage lined = renderCandidate(candidateOfLines(12), &ok, &error);
    QVERIFY2(ok, qPrintable(error));
    QVERIFY2(inkBands(lined).size() == 12, qPrintable(QStringLiteral("painted %1 of 12 lines").arg(inkBands(lined).size())));
}

void CandidateRendererTest::paintsTheCandidateTightToTheInk()
{
    bool ok = false;
    QString error;
    const QImage image = renderCandidate(longCandidate(6), &ok, &error);
    QVERIFY2(ok, qPrintable(error));
    QVERIFY(!image.isNull());

    // The crop the model sees next to this picture is tight around the text.
    // A white band around the candidate would make the two pictures look like
    // different regions.
    const QList<QRect> bands = inkBands(image);
    QVERIFY(!bands.isEmpty());
    QVERIFY2(bands.first().top() <= 2, qPrintable(QStringLiteral("top %1").arg(bands.first().top())));
    QVERIFY2(bands.last().bottom() >= image.height() - 3, qPrintable(QStringLiteral("bottom %1 of %2").arg(bands.last().bottom()).arg(image.height())));
}

void CandidateRendererTest::paintsAFormulaAsMath()
{
    bool ok = false;
    QString error;
    // The formula the way the page carries it: display math. Painted as
    // literal LaTeX it would come out as a line of text, and the model would
    // compare a typeset formula with a line of source code.
    const QImage image = renderCandidate(QStringLiteral("$$\n\\frac {1}{2}\n$$"), &ok, &error);
    QVERIFY2(ok, qPrintable(error));
    QVERIFY(!image.isNull());

    const QList<QRect> bands = inkBands(image);
    QVERIFY(!bands.isEmpty());
    // A typeset fraction is taller than a line of text and sits in the
    // middle of the picture; the literal LaTeX would be one thin line.
    QVERIFY2(bands.first().height() > 20, qPrintable(QStringLiteral("band height %1").arg(bands.first().height())));
}

void CandidateRendererTest::paintsTheCandidateAtTheCropTypography()
{
    // The picture the model compares with the crop has to follow the crop:
    // the page width comes from the crop, so the candidate wraps where the
    // crop wraps (ADR 347). A render painted on a fixed page wraps elsewhere,
    // and the two pictures stop lining up.
    const QString text = longCandidate(6);
    bool ok = false;
    QString error;
    CandidateRenderer renderer;
    QImage narrow;
    QImage wide;
    CandidateRenderStyle narrowStyle;
    narrowStyle.contentWidthPx = 420;
    narrowStyle.rasterScale = 1;
    CandidateRenderStyle wideStyle;
    wideStyle.contentWidthPx = 1400;
    wideStyle.rasterScale = 1;

    QImage image;
    bool finished = false;
    renderer.render(text, narrowStyle, [&](bool success, const QImage &result, const QString &message) {
        ok = success;
        error = message;
        narrow = result;
        finished = true;
    });
    spinUntil([&]() { return finished; });
    QVERIFY2(ok, qPrintable(error));
    QVERIFY(!narrow.isNull());

    finished = false;
    renderer.render(text, wideStyle, [&](bool success, const QImage &result, const QString &message) {
        ok = success;
        error = message;
        wide = result;
        finished = true;
    });
    spinUntil([&]() { return finished; });
    QVERIFY2(ok, qPrintable(error));
    QVERIFY(!wide.isNull());

    // A narrower page wraps the same words into more lines, and the picture
    // is no wider than the page it was painted on.
    QVERIFY2(inkBands(narrow).size() > inkBands(wide).size(), qPrintable(QStringLiteral("lines %1 vs %2").arg(inkBands(narrow).size()).arg(inkBands(wide).size())));
    QVERIFY2(narrow.width() <= 420, qPrintable(QStringLiteral("width %1").arg(narrow.width())));
}

void CandidateRendererTest::keepsTheNextCandidateOutOfThePreviousType()
{
    // The page's inline style survives a render: a candidate painted in a big
    // type would leave that type on the body, and the next candidate would be
    // painted in it too. The two pictures would then no longer be the ones
    // the policy asked for — and the decision compares them with the crop.
    const QString text = longCandidate(4);
    CandidateRenderer renderer;
    QImage big;
    QImage plain;
    bool finished = false;

    CandidateRenderStyle bigStyle;
    bigStyle.fontSizePx = 48;
    bigStyle.contentWidthPx = 600;
    bigStyle.rasterScale = 1;
    renderer.render(text, bigStyle, [&](bool ok, const QImage &result, const QString &) {
        QVERIFY(ok);
        big = result;
        finished = true;
    });
    spinUntil([&]() { return finished; });
    QVERIFY(!big.isNull());

    finished = false;
    renderer.render(text, [&](bool ok, const QImage &result, const QString &) {
        QVERIFY(ok);
        plain = result;
        finished = true;
    });
    spinUntil([&]() { return finished; });
    QVERIFY(!plain.isNull());

    // The same text in the page's own type is smaller than the same text in a
    // 48 px type: the second render has to start from the page's defaults.
    QVERIFY2(plain.height() < big.height(), qPrintable(QStringLiteral("height %1 vs %2").arg(plain.height()).arg(big.height())));
}

void CandidateRendererTest::keepsTheLinesOfTheBlock()
{
    // The block's text carries the lines the page laid out, and the crop
    // shows those lines. A candidate that reflows them into other lines is
    // another picture, and the model reads the two side by side (ADR 349).
    const QString text = QStringLiteral("Используя критерии краевого по-\nдобия Био");
    bool ok = false;
    QString error;
    CandidateRenderer renderer;
    QImage image;
    bool finished = false;
    renderer.render(text, [&](bool success, const QImage &result, const QString &message) {
        ok = success;
        error = message;
        image = result;
        finished = true;
    });
    spinUntil([&]() { return finished; });
    QVERIFY2(ok, qPrintable(error));
    QVERIFY(!image.isNull());

    // Two lines in the text, two lines in the picture: without the break the
    // two halves would share one line.
    QVERIFY2(inkBands(image).size() == 2, qPrintable(QStringLiteral("lines %1").arg(inkBands(image).size())));
}

void CandidateRendererTest::derivesTheStyleFromTheCrop()
{
    QImage crop(640, 120, QImage::Format_RGB32);
    crop.fill(Qt::white);
    QPainter painter(&crop);
    painter.setPen(Qt::black);
    for (int x = 10; x < 630; x += 12) {
        painter.drawLine(x, 40, x, 80);
        painter.drawLine(x, 40, x + 6, 40);
    }
    painter.end();

    ModelProfiles::Render policy;
    policy.fontFamily = QStringLiteral("Georgia, serif");
    policy.fontWeight = QStringLiteral("bold");
    policy.fontStyle = QStringLiteral("italic");
    policy.fontSizePx = 18;
    policy.lineHeight = 2.0;
    policy.rasterScale = 1;
    policy.formulaRasterScale = 3;
    policy.matchCropWidth = true;

    const CandidateRenderStyle text = CandidateRenderer::styleForCrop(crop, QStringLiteral("text"), policy);
    QCOMPARE(text.contentWidthPx, crop.width());
    QCOMPARE(text.fontSizePx, 18.0);
    QCOMPARE(text.rasterScale, 1.0);
    // The face is policy data as well: the candidate is painted in the face
    // the crop was drawn in.
    QCOMPARE(text.fontFamily, policy.fontFamily);
    QCOMPARE(text.fontWeight, policy.fontWeight);
    QCOMPARE(text.fontStyle, policy.fontStyle);

    // A formula rasterizes at its own scale.
    const CandidateRenderStyle formula = CandidateRenderer::styleForCrop(crop, QStringLiteral("equation"), policy);
    QCOMPARE(formula.rasterScale, 3.0);
    // The raster scale is the resolution of the picture, not a part of the
    // layout: the page of a formula is the crop's width, so the formula is
    // laid out on the page it belongs to (ADR 352).
    QCOMPARE(formula.contentWidthPx, crop.width());

    // A role that ships no policy keeps the preview page's own typography.
    const CandidateRenderStyle plain = CandidateRenderer::styleForCrop(crop, QStringLiteral("text"), ModelProfiles::Render());
    QCOMPARE(plain.contentWidthPx, 0);
    QCOMPARE(plain.fontSizePx, 0.0);
    QCOMPARE(plain.rasterScale, 0.0);
}

void CandidateRendererTest::keepsAFormulaWholeOnANarrowPage()
{
    // A formula is wider than the page it is set on, and the display block is
    // a scroll box: the picture would carry the head of the formula only, and
    // a candidate that lost its tail is another text (ADR 352). The page
    // grows under the formula instead, so the narrow page and the wide page
    // paint the same picture.
    const QString formula = QStringLiteral("$$\\frac{\\partial h}{\\partial T} = \\frac{c_p}{T}$$");

    CandidateRenderStyle narrow;
    narrow.contentWidthPx = 60;
    narrow.rasterScale = 1;
    CandidateRenderStyle wide = narrow;
    wide.contentWidthPx = 900;

    QImage narrowImage;
    QImage wideImage;
    QString error;
    bool finished = false;
    CandidateRenderer renderer;
    renderer.render(formula, narrow, [&](bool ok, const QImage &result, const QString &message) {
        QVERIFY(ok);
        narrowImage = result;
        error = message;
        finished = true;
    });
    spinUntil([&]() { return finished; });
    QVERIFY2(finished, qPrintable(error));
    QVERIFY(!narrowImage.isNull());

    finished = false;
    renderer.render(formula, wide, [&](bool ok, const QImage &result, const QString &message) {
        QVERIFY(ok);
        wideImage = result;
        error = message;
        finished = true;
    });
    spinUntil([&]() { return finished; });
    QVERIFY2(finished, qPrintable(error));
    QVERIFY(!wideImage.isNull());

    QVERIFY2(qAbs(narrowImage.width() - wideImage.width()) <= 4, qPrintable(QStringLiteral("narrow %1 px, wide %2 px").arg(narrowImage.width()).arg(wideImage.width())));
}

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

    QVERIFY2(whole.width() > truncated.width(), qPrintable(QStringLiteral("the candidate of the whole formula is %1 px wide, the truncated one %2 px").arg(whole.width()).arg(truncated.width())));
}

int main(int argc, char *argv[])
{
#ifdef Q_OS_MACOS
    // Chromium's multi-process model registers a named Mach rendezvous server
    // in the bootstrap namespace; a restricted session refuses the registration
    // and Chromium aborts with SIGTRAP. The renderer runs in the browser
    // process instead — the assertions stay about the rendered picture.
    const QByteArray flags = qgetenv("QTWEBENGINE_CHROMIUM_FLAGS");
    qputenv("QTWEBENGINE_CHROMIUM_FLAGS", flags + (flags.isEmpty() ? "" : " ") + "--single-process");
#endif

    // Must run before the QGuiApplication is constructed.
    QtWebEngineQuick::initialize();
    QGuiApplication app(argc, argv);

    CandidateRendererTest tc;
    return QTest::qExec(&tc, argc, argv);
}
#include "test_candidate_renderer.moc"