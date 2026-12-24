#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

namespace gladllm {

class RuntimeSettings : public QObject
{
    Q_OBJECT

public:
    explicit RuntimeSettings(QObject *parent = nullptr) : QObject(parent) {}
    ~RuntimeSettings() override = default;

    virtual QString runtimeRootDir() const = 0;
    virtual QString runtimeModelsDir() const = 0;

    virtual QString serverPath() const = 0;
    virtual void setServerPath(const QString &path) = 0;
    virtual QString runtimeBackend() const = 0;
    virtual void setRuntimeBackend(const QString &backend) = 0;
    virtual QString installedBuild() const = 0;
    virtual void setInstalledBuild(const QString &build) = 0;
    virtual QString runtimeChannel() const = 0;
    virtual void setRuntimeChannel(const QString &channel) = 0;
    virtual QString installedTag() const = 0;
    virtual void setInstalledTag(const QString &tag) = 0;

    virtual QString launchProfileId() const = 0;
    virtual void setLaunchProfileId(const QString &id) = 0;
    virtual QString launchHost() const = 0;
    virtual int launchPort() const = 0;
    virtual int startupTimeoutMs() const = 0;
    virtual bool autoStart() const = 0;
    virtual bool startOnDemand() const = 0;
    virtual bool stopOnExit() const = 0;
    virtual bool autoRestart() const = 0;
    virtual bool allowNonLoopback() const = 0;

    virtual int connectionTimeoutMs() const = 0;
    virtual int responseTimeoutMs() const = 0;

    virtual QStringList managedTasks() const = 0;
    virtual bool isManagedTask(const QString &task) const = 0;
    virtual QString modelRecipeId() const = 0;
    virtual QString modelIdForTask(const QString &task) const = 0;
    virtual QString modelNameForTask(const QString &task) const = 0;
    virtual QString baseUrlForTask(const QString &task) const = 0;
    virtual QString modelPathForTask(const QString &task) const = 0;
    virtual void setModelPathForTask(const QString &task, const QString &path) = 0;
    virtual QString projectorPathForTask(const QString &task) const = 0;
    virtual void setProjectorPathForTask(const QString &task, const QString &path) = 0;
    virtual QString draftPathForTask(const QString &task) const = 0;
    virtual void setDraftPathForTask(const QString &task, const QString &path) = 0;

    virtual QString selectedQuant(const QString &modelId) const = 0;
    virtual void setSelectedQuant(const QString &modelId, const QString &quantId) = 0;
    virtual void activateRepository(const QString &repo, const QString &task) = 0;
    virtual void save() = 0;

signals:
    void changed();
};

}  // namespace gladllm
