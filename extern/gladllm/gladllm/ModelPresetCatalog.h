#pragma once

#include <QJsonArray>
#include <QList>
#include <QString>

#include "gladllm/ModelDescriptor.h"
#include "gladllm/ModelPreset.h"

namespace gladllm {

class ModelPresetCatalog
{
public:
    static QList<ModelPreset> expand(const QList<ModelDescriptor> &models);

    static QList<ModelPreset> load(const QList<ModelPreset> &builtIn, const QString &userCatalogPath, QString &error);
    static QList<ModelPreset> parse(const QJsonArray &arr, QString &error);
    static QJsonArray toArray(const QList<ModelPreset> &presets);
    static bool save(const QString &userCatalogPath, const QList<ModelPreset> &presets, QString &error);
    static bool resetUserCatalog(const QString &userCatalogPath, QString &error);

    static QString entryId(const QString &modelId, const QString &quantId);
};

}  // namespace gladllm
