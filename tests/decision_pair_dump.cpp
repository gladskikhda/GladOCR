#include <QCommandLineParser>
#include <QDir>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRectF>
#include <QTemporaryDir>

#include <QtWebEngineQuick/qtwebenginequickglobal.h>

#include "app/CandidateRenderer.h"
#include "app/DocumentModel.h"
#include "app/ProjectStore.h"
#include "core/BoxTransitions.h"
#include "models/CropScaling.h"
#include "parsers/BlockRender.h"
#include "parsers/BlockStyle.h"
#include "parsers/ParserOptions.h"

using namespace gladocr;

// Dumps the visual-diff decision leg of a .gladocr project exactly as the app
// assembles it: the page render (300 DPI, the turn and the straightening),
// the block's rect crop (AppController::croppedImage's math) and the candidate
// rendered back into an image (CandidateRenderer). The manifest carries the
// geometry of both pictures — their pixel size and their measured letter
// height — so the stand can correlate a score with the scale difference
// between the crop and the render (docs/17 §6).
//
//   decision_pair_dump --project corpus.gladocr --out <dir> [--model-id mineru]

namespace {

QImage renderCandidate(CandidateRenderer &renderer, const QString &display, const CandidateRenderStyle &style, QString *error)
{
    QImage image;
    bool finished = false;
    renderer.render(display, style, [&](bool ok, const QImage &result, const QString &message) {
        if (ok)
            image = result;
        else
            *error = message;
        finished = true;
    });
    QElapsedTimer timer;
    timer.start();
    while (!finished && timer.elapsed() < 60000)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    if (!finished)
        *error = QStringLiteral("render timed out");
    return image;
}

// The render variants the stand compares: the app's own style, the upstream
// renderer's conventions at the crop's width, and the "twin" render whose
// character size and line pitch follow the crop.
struct Variant {
    QString name;
    CandidateRenderStyle style;
};

QList<Variant> variantsFor(const QImage &crop, const QString &label, const ModelProfiles::Role *decisionRole)
{
    QList<Variant> variants;
    // The app's own policy: the decision role's render data and the crop's
    // width, exactly as DecisionQueue::startTask assembles it.
    if (decisionRole) {
        const QString aliasKey = decisionRole->blockAliases.value(label, label);
        variants.append({QStringLiteral("app"), CandidateRenderer::styleForCrop(crop, aliasKey, decisionRole->render)});
    }
    variants.append({QStringLiteral("base"), {}});

    CandidateRenderStyle upstream;
    upstream.fontSizePx = 18;
    upstream.lineHeight = 2.0;
    upstream.contentWidthPx = crop.width();
    upstream.rasterScale = 1;
    variants.append({QStringLiteral("upstream"), upstream});

    CandidateRenderStyle atCropWidth;
    atCropWidth.contentWidthPx = crop.width();
    atCropWidth.rasterScale = 1;
    variants.append({QStringLiteral("cropwidth"), atCropWidth});

    // The same conventions at the app's own raster scale: the picture the
    // model reads twice as large in pixels, and the letters twice as crisp.
    CandidateRenderStyle upstreamCrisp = upstream;
    upstreamCrisp.rasterScale = 2;
    variants.append({QStringLiteral("upstream2"), upstreamCrisp});

    // The twin: the render's character size and line pitch follow the crop's.
    const int glyph = cropGlyphHeight(crop);
    CandidateRenderStyle twin;
    if (glyph > 0) {
        twin.contentWidthPx = crop.width();
        twin.rasterScale = 1;
        twin.fontSizePx = glyph / 0.567;
        variants.append({QStringLiteral("twin"), twin});
    }

    // The same two, drawn in a serif face: a serif document compared with a
    // sans-serif picture is a picture of different letters.
    const QString serif = QStringLiteral("Georgia, 'Times New Roman', 'Liberation Serif', serif");
    CandidateRenderStyle serifBase;
    serifBase.fontFamily = serif;
    variants.append({QStringLiteral("serif"), serifBase});

    CandidateRenderStyle serifUpstream;
    serifUpstream = upstream;
    serifUpstream.fontFamily = serif;
    variants.append({QStringLiteral("serifupstream"), serifUpstream});

    // The face alone: the same page and type scale as the app's own render,
    // drawn in the Times-like face the upstream reference renders show.
    CandidateRenderStyle timesBase;
    timesBase.fontFamily = QStringLiteral("'Times New Roman', 'Liberation Serif', 'Nimbus Roman', serif");
    variants.append({QStringLiteral("timesserif"), timesBase});

    // The face and the size of the crop together: the serif twin.
    CandidateRenderStyle serifTwin = twin;
    serifTwin.fontFamily = serif;
    variants.append({QStringLiteral("seriftwin"), serifTwin});

    // A heading in the crop is bold and slanted; the candidate that is drawn
    // upright and light is a picture of different letters.
    CandidateRenderStyle boldItalicTwin = twin;
    boldItalicTwin.fontFamily = serif;
    boldItalicTwin.fontWeight = QStringLiteral("bold");
    boldItalicTwin.fontStyle = QStringLiteral("italic");
    variants.append({QStringLiteral("bolditalictwin"), boldItalicTwin});
    return variants;
}

}  // namespace

int main(int argc, char *argv[])
{
    QtWebEngineQuick::initialize();
    QGuiApplication app(argc, argv);

    QCommandLineParser cli;
    cli.addHelpOption();
    cli.addOptions({{"project", "The .gladocr project to read", "path"},
                    {"out", "Output directory for the pairs and the manifest", "dir"},
                    {"model-id", "Model id for the block style map (default mineru)", "id"},
                    {"decision-model", "Model id whose decision role carries the render policy (default minicpm-jev)", "id"},
                    {"variants", "Comma-separated render variants to produce (default: every variant)", "names"},
                    {"skip-labels", "Comma-separated labels excluded from the check scope", "labels"},
                    {"only", "Comma-separated block keys to dump (p<page>b<box>)", "keys"}});
    cli.process(app);

    const QString projectPath = cli.value("project");
    const QString outDir = cli.value("out");
    const QString modelId = cli.value("model-id").isEmpty() ? QStringLiteral("mineru") : cli.value("model-id");
    QStringList skipLabels;
    for (const QString &label : cli.value("skip-labels").split(',', Qt::SkipEmptyParts))
        skipLabels << label.trimmed();
    if (skipLabels.isEmpty())
        skipLabels = QStringList{QStringLiteral("page_number"), QStringLiteral("header"), QStringLiteral("footer"), QStringLiteral("image")};
    QStringList onlyKeys;
    for (const QString &key : cli.value("only").split(',', Qt::SkipEmptyParts))
        onlyKeys << key.trimmed();
    QStringList wantedVariants;
    for (const QString &name : cli.value("variants").split(',', Qt::SkipEmptyParts))
        wantedVariants << name.trimmed();
    const ModelProfiles::Role *decisionRole = nullptr;
    const QString decisionModel = cli.value("decision-model").isEmpty() ? QStringLiteral("minicpm-jev") : cli.value("decision-model");
    decisionRole = ModelProfiles::roleFor(decisionModel, QStringLiteral("decision"));
    if (!decisionRole)
        qWarning("the model %s has no decision role: the app's own policy is not dumped", qPrintable(decisionModel));

    if (projectPath.isEmpty() || outDir.isEmpty()) {
        qCritical("--project and --out are required");
        return 2;
    }
    QDir().mkpath(outDir);

    QTemporaryDir extract;
    const ProjectStore::LoadResult load = ProjectStore::load(projectPath, extract.path());
    if (!load.error.isEmpty()) {
        qCritical("project load failed: %s", qPrintable(load.error));
        return 2;
    }

    ParserOptions options;
    options.modelId = modelId;
    options.keepHeadersAndPageNumbers = true;
    options.tablesAsHtml = false;

    DocumentModel document;
    QHash<int, int> documentIndexOfPage;
    QHash<int, int> documentBaseOfSource;
    for (int pi = 0; pi < load.data.pages.size(); ++pi) {
        const ProjectPageData &page = load.data.pages.at(pi);
        int sourceIndex = -1;
        for (int si = 0; si < load.data.sources.size(); ++si) {
            if (load.data.sources.at(si).id == page.sourceId) {
                sourceIndex = si;
                break;
            }
        }
        if (sourceIndex < 0 || !load.data.sources.at(sourceIndex).available) {
            qWarning("page %d: its source is missing, skipped", pi + 1);
            continue;
        }
        if (!documentBaseOfSource.contains(sourceIndex)) {
            QString appendError;
            if (!document.appendFile(load.data.sources.at(sourceIndex).extractedPath, &appendError)) {
                qWarning("page %d: %s", pi + 1, qPrintable(appendError));
                continue;
            }
            documentBaseOfSource.insert(sourceIndex, document.pageCount() - 1);
        }
        const int slot = page.sourcePageIndex >= 0 ? page.sourcePageIndex : 0;
        documentIndexOfPage.insert(pi, documentBaseOfSource.value(sourceIndex) + slot);
    }

    CandidateRenderer renderer;
    QJsonArray entries;
    int dumped = 0;
    for (int pi = 0; pi < load.data.pages.size(); ++pi) {
        const ProjectPageData &page = load.data.pages.at(pi);
        const int docIndex = documentIndexOfPage.value(pi, -1);
        if (docIndex < 0)
            continue;
        QString error;
        const QImage full = document.fullImage(docIndex, &error);
        if (full.isNull()) {
            qWarning("page %d: the render failed: %s", pi + 1, qPrintable(error));
            continue;
        }
        for (int bi = 0; bi < page.boxes.size(); ++bi) {
            const BoundingBox &box = page.boxes.at(bi);
            if (skipLabels.contains(box.label))
                continue;
            const QString state = BoxTransitions::effectiveText(box);
            if (state.isEmpty())
                continue;
            // The check leg judges the block's own OCR text, before any remedy:
            // the effective text is the correction once a remedy has run, and
            // the app's recorded confidence belongs to the pre-remedy text.
            const QString checked = box.text.isEmpty() ? state : box.text;
            if (checked.isEmpty())
                continue;
            const QRectF norm = box.rect;
            if (norm.width() <= 0.0 || norm.height() <= 0.0)
                continue;
            QRect px(qRound(norm.x() * full.width()), qRound(norm.y() * full.height()), qRound(norm.width() * full.width()), qRound(norm.height() * full.height()));
            px = px.intersected(full.rect());
            if (px.width() < 1 || px.height() < 1)
                continue;
            const QImage crop = full.copy(px);

            const QString display = renderBlockText(checked, blockStyleForLabel(box.label, modelId), options);
            const QString key = QStringLiteral("p%1b%2").arg(pi).arg(bi);
            if (!onlyKeys.isEmpty() && !onlyKeys.contains(key))
                continue;
            if (!crop.save(outDir + "/" + key + "_crop.png", "PNG")) {
                qCritical("p%db%d: PNG save failed", pi, bi);
                return 3;
            }
            const int cropGlyph = cropGlyphHeight(crop);
            QJsonObject entry;
            entry.insert("key", key);
            entry.insert("label", box.label);
            entry.insert("state", checked);
            entry.insert("display", display);
            entry.insert("cropSize", QStringLiteral("%1x%2").arg(crop.width()).arg(crop.height()));
            entry.insert("cropGlyph", cropGlyph);
            QJsonObject renders;
            for (const Variant &variant : variantsFor(crop, box.label, decisionRole)) {
                if (!wantedVariants.isEmpty() && !wantedVariants.contains(variant.name))
                    continue;
                qInfo("p%db%d %s: family=%s size=%f lh=%f width=%d scale=%f",
                      pi,
                      bi,
                      qPrintable(variant.name),
                      qPrintable(variant.style.fontFamily),
                      double(variant.style.fontSizePx),
                      double(variant.style.lineHeight),
                      variant.style.contentWidthPx,
                      double(variant.style.rasterScale));
                QString renderError;
                const QImage picture = renderCandidate(renderer, display, variant.style, &renderError);
                if (picture.isNull()) {
                    qWarning("p%db%d: the render failed: %s", pi, bi, qPrintable(renderError));
                    continue;
                }
                const QString file = key + "_" + variant.name + "_render.png";
                if (!picture.save(outDir + "/" + file, "PNG")) {
                    qCritical("p%db%d: PNG save failed", pi, bi);
                    return 3;
                }
                QJsonObject one;
                one.insert("file", file);
                one.insert("size", QStringLiteral("%1x%2").arg(picture.width()).arg(picture.height()));
                one.insert("glyph", cropGlyphHeight(picture));
                renders.insert(variant.name, one);
            }
            entry.insert("renders", renders);
            entries.append(entry);
            ++dumped;
        }
        qInfo("page %d done (%lld blocks)", pi + 1, static_cast<long long>(page.boxes.size()));
    }

    QJsonObject manifest;
    manifest.insert("project", projectPath);
    manifest.insert("modelId", modelId);
    manifest.insert("decisionModel", decisionModel);
    manifest.insert("skipLabels", QJsonArray::fromStringList(skipLabels));
    manifest.insert("blocks", entries);
    manifest.insert("dumped", dumped);
    QFile manifestFile(outDir + "/decision_pairs.json");
    if (!manifestFile.open(QIODevice::WriteOnly) || manifestFile.write(QJsonDocument(manifest).toJson(QJsonDocument::Indented)) < 0) {
        qCritical("manifest write failed");
        return 3;
    }
    qInfo("dumped %d pairs -> %s", dumped, qPrintable(outDir));
    return 0;
}
