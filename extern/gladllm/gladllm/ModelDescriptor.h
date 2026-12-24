#pragma once

#include <QHash>
#include <QJsonObject>
#include <QList>
#include <QString>

#include "gladllm/LaunchProfile.h"

namespace gladllm {

struct ModelQuantization {
    QString id;
    QString file;
    QString sha256;
    qint64 sizeBytes = 0;
};

struct ModelModule {
    QString id;
    QString file;
    QString sha256;
    QString repo;
    QString revision;
    qint64 sizeBytes = 0;
};

struct ModelFiles {
    QString repo;
    QString revision;
    QList<ModelQuantization> quants;
    ModelModule projector;
    ModelModule draft;
};

struct ModelMemoryCard {
    int nLayer = 0;
    int nKvLayers = 0;
    int nHead = 0;
    int nKvHead = 0;
    int headDim = 0;
    int nEmbd = 0;
    int nFf = 0;
    int nMoeLayers = 0;
    int nExpertUsed = 0;
    int nExpertFf = 0;
    int visionTokens = 0;
    qint64 visionBytesPerToken = 0;
    qint64 visionBufferBytes = 0;
    qint64 draftBytes = 0;
    qint64 draftKvBytesPerToken = 0;
    qint64 draftContextBytes = 0;
    qint64 workingSetBytesPerToken = 0;
    qint64 workingSetContextBytes = 0;
    qint64 kvBytesPerToken = 0;
    qint64 kvBytesFixed = 0;
    bool cpuOffload = false;
    qint64 ramHeadroomBytes = 0;
    bool valid = false;
};

struct ModelTaskBinding {
    QString alias;
    QList<LaunchParameter> launch;
    bool isDefault = false;
    bool wholePage = false;
    QJsonObject appFields;
};

struct ModelDescriptor {
    QString id;
    QString title;
    QString minBuild;
    QString license;
    QString runtimeNote;
    QString provenance;
    bool externalOnly = false;
    ModelFiles files;
    ModelMemoryCard memory;
    QHash<QString, ModelTaskBinding> tasks;
};

}  // namespace gladllm
