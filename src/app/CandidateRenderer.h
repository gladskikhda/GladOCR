#pragma once

#include <functional>
#include <memory>
#include <QImage>
#include <QObject>
#include <QString>

#include "core/ModelProfiles.h"

class QTimer;
class QUrl;
class QWebEnginePage;
class QTemporaryDir;

namespace gladocr {

// The typography the candidate is painted with. The decision model compares the
// crop with the picture, so the picture has to follow the conventions the model
// was trained on (the upstream renderer: the page width comes from the crop,
// the body is 18 px on a 2.0 line height, the raster scale is 1 for text and
// tables and 3 for formulas). An empty field means the preview page's own
// value.
struct CandidateRenderStyle {
    QString fontFamily;
    QString fontWeight;
    QString fontStyle;
    qreal fontSizePx = 0;
    qreal lineHeight = 0;
    int contentWidthPx = 0;
    qreal rasterScale = 0;
};

// Renders one block's candidate text back into an image, the second leg of the
// visual-diff decision (docs/17): the decision model compares the crop with
// the picture the candidate paints, so the render has to show what the
// candidate means — text as paragraphs, formulas as typeset math, tables as
// ruled grids. The markdown stack of the preview page (marked + KaTeX) draws
// it; the page is printed to a one-page PDF and rasterized.
class CandidateRenderer : public QObject
{
    Q_OBJECT

public:
    using ResultCallback = std::function<void(bool ok, const QImage &image, const QString &error)>;

    explicit CandidateRenderer(QObject *parent = nullptr);
    ~CandidateRenderer() override;

    bool isBusy() const { return m_busy; }
    void render(const QString &text, const ResultCallback &callback);
    void render(const QString &text, const CandidateRenderStyle &style, const ResultCallback &callback);

    // The style the crop asks for: the policy's own typography, with the page
    // width and the letter height taken from the crop when the policy says so.
    // The block type is the profile's canonical key ("equation", "text",
    // "table"), so a formula can rasterize at its own scale.
    static CandidateRenderStyle styleForCrop(const QImage &crop, const QString &blockType, const ModelProfiles::Render &policy);

private:
    void ensurePage();
    void startRender();
    void startFontWait();
    void pollFonts();
    void growPage();
    void measure();
    void startPrint();
    void rasterize();
    void runJs(const QString &script, const std::function<void(const QVariant &)> &onResult);
    void fail(const QString &error);
    void finish(bool success, const QImage &image, const QString &error);
    static QString jsonString(const QString &value);

private:
    std::unique_ptr<QWebEnginePage> m_page;
    bool m_pageReady = false;

    std::unique_ptr<QTemporaryDir> m_temp;
    bool m_busy = false;
    QString m_text;
    CandidateRenderStyle m_style;
    QString m_pdfPath;
    int m_widthPx = 0;
    int m_heightPx = 0;
    quint64 m_renderGeneration = 0;
    ResultCallback m_callback;

    QTimer *m_pollTimer = nullptr;
    QTimer *m_watchdog = nullptr;
    int m_pollCount = 0;
};

}  // namespace gladocr
