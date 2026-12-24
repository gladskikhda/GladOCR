#pragma once

#include <QHash>
#include <QList>
#include <QString>

#include "gladllm/ModelDescriptor.h"

namespace gladllm {

class KnownModels
{
public:
    void set(const QList<ModelDescriptor> &models);
    const QList<ModelDescriptor> &all() const;
    const ModelDescriptor *find(const QString &id) const;
    QString idForRepo(const QString &repo) const;
    QString quantIdForFile(const QString &repo, const QString &fileName) const;
    QString defaultIdForTask(const QString &task) const;
    QList<const ModelDescriptor *> forTask(const QString &task) const;
    const ModelTaskBinding *binding(const QString &modelId, const QString &task) const;
    int visionTokensFor(const ModelDescriptor &model, const QString &task) const;

private:
    bool isWholePageTask(const QString &task) const;

    QList<ModelDescriptor> m_models;
    QHash<QString, int> m_indexById;
};

}  // namespace gladllm
