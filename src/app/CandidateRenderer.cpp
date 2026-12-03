#include "app/CandidateRenderer.h"

#include "models/CropScaling.h"

#include <QCoreApplication>
#include <QFutureWatcher>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMarginsF>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfDocument>
#include <QSizeF>
#include <QtConcurrent/QtConcurrentRun>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>
#include <QWebEnginePage>

namespace gladocr {

namespace {

constexpr int kPollIntervalMs = 100;
constexpr int kMaxPollCount = 40;  // ~4 s cap for the font settling
constexpr int kWatchdogTimeoutMs = 60000;
// The render leg's page width in CSS pixels; the candidate paints its lines at
// roughly the width the training renderer used.
constexpr int kContentWidthPx = 780;
// The raster scale over the CSS pixel size: text must stay crisp after the
// decision model reads the image.
constexpr int kRasterScale = 2;
constexpr int kMaxRasterSide = 4096;
// Chromium's print layout keeps its own margins, so a page cut to the measured
// content height is a hair shorter than the content: the last line falls onto
// a second page, and only the first page is rasterized — the candidate would
// lose its tail without a word (ADR 237). The page gets the room, and the
// raster is cut back to the ink so the extra room stays invisible.
constexpr int kPrintAllowancePx = 48;
constexpr int kInkMarginPx = 2;
// The room the page keeps beside a formula that fills it, so the formula's
// last stroke is not cut by the page's edge.
constexpr int kPageSlackPx = 8;
// The measured letter height of the preview page's font, in em: a 15 px body
// draws letters 8.5 px tall. The crop's letter height divided by this is the
// font size that draws the candidate at the crop's own character size.
constexpr qreal kGlyphPerEm = 0.567;

// The bounding box of the ink on a white page: the candidate is cut to it, so
// the print allowance and the page padding do not show as a white band around
// the text the model has to read.
QImage cutToInk(const QImage &image)
{
    const QImage gray = image.convertToFormat(QImage::Format_Grayscale8);
    const int w = gray.width();
    const int h = gray.height();
    int minX = w;
    int minY = h;
    int maxX = -1;
    int maxY = -1;
    for (int y = 0; y < h; ++y) {
        const uchar *row = gray.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            if (row[x] >= 245)
                continue;
            minX = qMin(minX, x);
            minY = qMin(minY, y);
            maxX = qMax(maxX, x);
            maxY = qMax(maxY, y);
        }
    }
    if (maxX < 0)
        return image;
    const QRect ink(QPoint(minX, minY), QPoint(maxX, maxY));
    const QRect padded = ink.adjusted(-kInkMarginPx, -kInkMarginPx, kInkMarginPx, kInkMarginPx);
    return image.copy(padded.intersected(image.rect()));
}

struct RasterResult {
    enum class Status { Ok, NotOnePage, Failed };
    Status status = Status::Failed;
    QImage image;
};

RasterResult rasterizePdf(const QString &path, int widthPx, int heightPx, qreal rasterScale)
{
    QPdfDocument pdf;
    if (pdf.load(path) != QPdfDocument::Error::None || pdf.pageCount() < 1)
        return {};
    // A second page means the content did not fit: the picture would carry
    // only its head, and the model would judge a candidate that was never
    // sent (ADR 237).
    if (pdf.pageCount() > 1)
        return {RasterResult::Status::NotOnePage, {}};
    // The raster is the page at the raster scale, and the page keeps its
    // proportions: a cap on the width alone would squeeze a wide formula
    // sideways, and a squeezed formula is another picture.
    const qreal pageWidthPx = widthPx + kPrintAllowancePx;
    const qreal heightPxWithAllowance = heightPx + kPrintAllowancePx;
    const qreal factor = qMin(rasterScale, qMin(kMaxRasterSide / qreal(pageWidthPx), kMaxRasterSide / qreal(heightPxWithAllowance)));
    const QSize size(qMax(1, qRound(pageWidthPx * factor)), qMax(1, qRound(heightPxWithAllowance * factor)));
    QImage image = cutToInk(pdf.render(0, size));
    if (image.isNull())
        return {};
    return {RasterResult::Status::Ok, std::move(image)};
}

}  // namespace

class CandidateRendererPage : public QWebEnginePage
{
public:
    using QWebEnginePage::QWebEnginePage;

protected:
    bool acceptNavigationRequest(const QUrl &url, NavigationType, bool) override { return url.scheme() == QLatin1String("qrc") && url.path().startsWith(QLatin1String("/preview/")); }
};

CandidateRenderStyle CandidateRenderer::styleForCrop(const QImage &crop, const QString &blockType, const ModelProfiles::Render &policy)
{
    CandidateRenderStyle style;
    style.fontFamily = policy.fontFamily;
    style.fontWeight = policy.fontWeight;
    style.fontStyle = policy.fontStyle;
    style.fontSizePx = policy.fontSizePx;
    style.lineHeight = policy.lineHeight;
    const bool formula = blockType == QLatin1String("equation") || blockType == QLatin1String("formula");
    style.rasterScale = formula && policy.formulaRasterScale > 0 ? policy.formulaRasterScale : policy.rasterScale;
    const qreal scale = style.rasterScale > 0 ? style.rasterScale : 1.0;

    // The page is as wide as the crop, in CSS pixels: the browser breaks the
    // candidate's lines on that width, and the raster multiplies it afterwards.
    // The raster scale is the output resolution, not a part of the layout —
    // dividing the width by it shrank the page to a third of the crop, and a
    // formula no longer fit on it.
    if (policy.matchCropWidth && !crop.isNull() && crop.width() > 0)
        style.contentWidthPx = crop.width();
    if (policy.matchCropGlyph && !crop.isNull()) {
        // The crop's own letter height sets the size the candidate is drawn
        // at: the render's letters are measured the same way as the crop's,
        // so the two pictures show the same characters at the same size.
        const int glyph = cropGlyphHeight(crop);
        if (glyph > 0)
            style.fontSizePx = glyph / (kGlyphPerEm * scale);
    }
    return style;
}

CandidateRenderer::CandidateRenderer(QObject *parent) : QObject(parent)
{
    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(kPollIntervalMs);
    connect(m_pollTimer, &QTimer::timeout, this, &CandidateRenderer::pollFonts);

    m_watchdog = new QTimer(this);
    m_watchdog->setSingleShot(true);
    m_watchdog->setInterval(kWatchdogTimeoutMs);
    connect(m_watchdog, &QTimer::timeout, this, [this]() { fail(tr("The candidate render timed out.")); });
}

CandidateRenderer::~CandidateRenderer() = default;

void CandidateRenderer::render(const QString &text, const ResultCallback &callback)
{
    render(text, {}, callback);
}

void CandidateRenderer::render(const QString &text, const CandidateRenderStyle &style, const ResultCallback &callback)
{
    if (m_busy) {
        if (callback)
            callback(false, {}, tr("The candidate renderer is busy."));
        return;
    }

    m_busy = true;
    ++m_renderGeneration;
    m_text = text;
    m_style = style;
    m_callback = callback;
    m_watchdog->start();
    ensurePage();
}

void CandidateRenderer::ensurePage()
{
    if (!m_page) {
        m_page = std::make_unique<CandidateRendererPage>(this);
        connect(m_page.get(), &QWebEnginePage::loadFinished, this, [this](bool ok) {
            m_pageReady = ok;
            if (!m_busy)
                return;
            if (ok)
                startRender();
            else
                fail(tr("Cannot load the candidate render page."));
        });
        connect(m_page.get(), &QWebEnginePage::renderProcessTerminated, this, [this](QWebEnginePage::RenderProcessTerminationStatus, int) {
            m_pageReady = false;
            if (m_busy)
                fail(tr("The candidate renderer process terminated."));
        });
    }

    if (m_pageReady) {
        startRender();
        return;
    }
    m_page->load(QUrl(QStringLiteral("qrc:/preview/preview.html")));
}

void CandidateRenderer::startRender()
{
    // A fresh flag per render; the poll stops on it once the fonts of the new
    // content are in.
    const int widthPx = m_style.contentWidthPx > 0 ? m_style.contentWidthPx : kContentWidthPx;
    QString typography;
    // The page's own typography is cleared before the style is applied: the
    // inline style of the body survives a render, so a render that sets a
    // font size would leave it on the next one, and the candidate would be
    // painted in the type of the block before it.
    if (!m_style.fontFamily.isEmpty())
        typography += QStringLiteral(" s.fontFamily = %1;").arg(jsonString(m_style.fontFamily));
    if (!m_style.fontWeight.isEmpty())
        typography += QStringLiteral(" s.fontWeight = %1;").arg(jsonString(m_style.fontWeight));
    if (!m_style.fontStyle.isEmpty())
        typography += QStringLiteral(" s.fontStyle = %1;").arg(jsonString(m_style.fontStyle));
    if (m_style.fontSizePx > 0)
        typography += QStringLiteral(" s.fontSize = '%1px';").arg(m_style.fontSizePx);
    if (m_style.lineHeight > 0)
        typography += QStringLiteral(" s.lineHeight = '%1';").arg(m_style.lineHeight);
    runJs(QStringLiteral("(function(){ window.__fontsSettled = false;"
                         " var s = document.body.style;"
                         " s.cssText = '';"
                         " s.width = '%1px';"
                         " %2"
                         " return typeof window.render === 'function'; })()")
              .arg(widthPx)
              .arg(typography),
          [this](const QVariant &ok) {
              if (!m_busy)
                  return;
              if (!ok.toBool()) {
                  fail(tr("Cannot load the candidate render page."));
                  return;
              }
              // The block's own line breaks are kept: the crop shows the text
              // in the lines the page laid out, and a candidate that reflows
              // them is another picture (ADR 349).
              runJs(QStringLiteral("window.render(%1, {dark: false, breaks: true})").arg(jsonString(m_text)), [this](const QVariant &) {
                  if (!m_busy)
                      return;
                  startFontWait();
              });
          });
}

void CandidateRenderer::startFontWait()
{
    runJs(QStringLiteral("document.fonts.ready.then(function(){ window.__fontsSettled = true; })"), [this](const QVariant &) {
        if (!m_busy)
            return;
        m_pollCount = 0;
        m_pollTimer->start();
    });
}

void CandidateRenderer::pollFonts()
{
    if (++m_pollCount > kMaxPollCount) {
        m_pollTimer->stop();
        growPage();
        return;
    }
    runJs(QStringLiteral("window.__fontsSettled === true"), [this](const QVariant &settled) {
        if (!settled.toBool() || !m_busy)
            return;
        m_pollTimer->stop();
        growPage();
    });
}

void CandidateRenderer::growPage()
{
    // A formula that is wider than the page it is set on is cut to the part
    // that fits: the display block is a scroll box, so the candidate loses the
    // tail of the formula — another text, and the model reads the difference
    // (ADR 352). The page grows under the formula instead. The block's own
    // scroll width is the formula's natural width; the 400 em struts of the
    // stretchy delimiters are clipped by KaTeX and do not count.
    runJs(QStringLiteral("(function(){ var need = 0;"
                         " var blocks = document.querySelectorAll('#content .katex-display');"
                         " for (var i = 0; i < blocks.length; i++) {"
                         "   var w = blocks[i].scrollWidth;"
                         "   if (w > need) need = w;"
                         " }"
                         " var width = parseFloat(document.body.style.width) || 0;"
                         " if (need > width) document.body.style.width = (need + %1) + 'px';"
                         " return need; })()")
              .arg(kPageSlackPx),
          [this](const QVariant &need) {
              if (!m_busy)
                  return;
              measure();
          });
}

void CandidateRenderer::measure()
{
    // The page is as wide as the body's own box, padding included: Chromium's
    // print layout shrinks the content to fit the page, and a page narrower
    // than the body squeezes the picture — a squeezed picture is another
    // picture.
    runJs(QStringLiteral("(function(){ var el = document.getElementById('content');"
                         " return JSON.stringify({w: Math.max(el.scrollWidth, document.body.scrollWidth, document.body.offsetWidth),"
                         " h: Math.max(el.scrollHeight, document.body.scrollHeight, document.body.offsetHeight)}); })()"),
          [this](const QVariant &size) {
              if (!m_busy)
                  return;
              const QJsonDocument doc = QJsonDocument::fromJson(size.toString().toUtf8());
              m_widthPx = doc.object().value(QStringLiteral("w")).toInt();
              m_heightPx = doc.object().value(QStringLiteral("h")).toInt();
              if (m_widthPx <= 0 || m_heightPx <= 0) {
                  fail(tr("The candidate render produced an empty page."));
                  return;
              }
              startPrint();
          });
}

void CandidateRenderer::startPrint()
{
    if (!m_temp) {
        m_temp = std::make_unique<QTemporaryDir>();
        if (!m_temp->isValid()) {
            fail(tr("The candidate render could not create a temporary file."));
            return;
        }
    }
    const QString path = m_temp->filePath(QStringLiteral("candidate.pdf"));
    // The page gets room on every side: Chromium's print layout shrinks the
    // content to fit the page, and a page that is exactly as wide as the
    // content squeezes the picture — a squeezed picture is another picture.
    const QSizeF sizePt((m_widthPx + kPrintAllowancePx) * 72.0 / 96.0, (m_heightPx + kPrintAllowancePx) * 72.0 / 96.0);
    const QPageLayout layout(QPageSize(sizePt, QPageSize::Point, QStringLiteral("candidate"), QPageSize::ExactMatch), QPageLayout::Portrait, QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
    connect(
        m_page.get(),
        &QWebEnginePage::pdfPrintingFinished,
        this,
        [this, path](const QString &, bool ok) {
            if (!m_busy)
                return;
            if (ok) {
                m_pdfPath = path;
                rasterize();
            } else {
                fail(tr("PDF printing failed."));
            }
        },
        Qt::SingleShotConnection);
    m_page->printToPdf(path, layout);
}

void CandidateRenderer::rasterize()
{
    const QString path = m_pdfPath;
    const int widthPx = m_widthPx;
    const int heightPx = m_heightPx;
    const qreal rasterScale = m_style.rasterScale > 0 ? m_style.rasterScale : kRasterScale;
    const quint64 generation = m_renderGeneration;

    auto *watcher = new QFutureWatcher<RasterResult>(this);
    connect(watcher, &QFutureWatcher<RasterResult>::finished, this, [this, watcher, generation]() {
        const RasterResult result = watcher->result();
        watcher->deleteLater();
        // The watchdog may have failed this render while the worker ran, and a
        // later render may have started since; the result belongs to this
        // render only while both still hold.
        if (!m_busy || generation != m_renderGeneration)
            return;
        switch (result.status) {
        case RasterResult::Status::Ok:
            finish(true, result.image, {});
            return;
        case RasterResult::Status::NotOnePage:
            fail(tr("The candidate render did not fit on one page."));
            return;
        case RasterResult::Status::Failed:
            fail(tr("The candidate render could not be rasterized."));
            return;
        }
    });
    watcher->setFuture(QtConcurrent::run([path, widthPx, heightPx, rasterScale]() { return rasterizePdf(path, widthPx, heightPx, rasterScale); }));
}

void CandidateRenderer::runJs(const QString &script, const std::function<void(const QVariant &)> &onResult)
{
    m_page->runJavaScript(script, [onResult](const QVariant &result) { onResult(result); });
}

QString CandidateRenderer::jsonString(const QString &value)
{
    const QJsonArray arr{value};
    const QString json = QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
    return json.mid(1, json.size() - 2);  // strip the wrapping brackets
}

void CandidateRenderer::fail(const QString &error)
{
    finish(false, {}, error);
}

void CandidateRenderer::finish(bool success, const QImage &image, const QString &error)
{
    m_pollTimer->stop();
    m_watchdog->stop();
    m_busy = false;
    m_pdfPath.clear();

    const ResultCallback callback = std::move(m_callback);
    m_callback = {};
    if (callback)
        callback(success, success ? image : QImage(), success ? QString() : error);
}

}  // namespace gladocr
