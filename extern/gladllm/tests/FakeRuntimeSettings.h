#pragma once

#include <QHash>
#include <QPair>
#include <QString>
#include <QStringList>

#include "gladllm/RuntimeSettings.h"

class FakeRuntimeSettings : public gladllm::RuntimeSettings
{
public:
    explicit FakeRuntimeSettings(QObject *parent = nullptr) : gladllm::RuntimeSettings(parent) {}

    QString runtimeRootDir_;
    QString runtimeModelsDir_;

    QString serverPath_;
    QString runtimeBackend_;
    QString installedBuild_;
    QString runtimeChannel_ = QStringLiteral("stable");
    QString installedTag_;

    QString launchProfileId_;
    QString launchHost_ = QStringLiteral("127.0.0.1");
    int launchPort_ = 0;
    int startupTimeoutMs_ = 180000;
    bool autoStart_ = false;
    bool startOnDemand_ = true;
    bool stopOnExit_ = true;
    bool autoRestart_ = true;
    bool allowNonLoopback_ = false;

    int connectionTimeoutMs_ = 5000;
    int responseTimeoutMs_ = 300000;

    QStringList managedTasks_;
    QString modelRecipeId_;
    QHash<QString, QString> modelIdForTask_;
    QHash<QString, QString> modelNameForTask_;
    QHash<QString, QString> baseUrlForTask_;
    QHash<QString, QString> modelPathForTask_;
    QHash<QString, QString> projectorPathForTask_;
    QHash<QString, QString> draftPathForTask_;

    QHash<QString, QString> selectedQuant_;
    QPair<QString, QString> activatedRepository_;
    int saveCount_ = 0;

    void touch() { emit changed(); }

    QString runtimeRootDir() const override { return runtimeRootDir_; }
    QString runtimeModelsDir() const override { return runtimeModelsDir_; }

    QString serverPath() const override { return serverPath_; }
    void setServerPath(const QString &path) override { serverPath_ = path; }
    QString runtimeBackend() const override { return runtimeBackend_; }
    void setRuntimeBackend(const QString &backend) override { runtimeBackend_ = backend; }
    QString installedBuild() const override { return installedBuild_; }
    void setInstalledBuild(const QString &build) override { installedBuild_ = build; }
    QString runtimeChannel() const override { return runtimeChannel_; }
    void setRuntimeChannel(const QString &channel) override { runtimeChannel_ = channel; }
    QString installedTag() const override { return installedTag_; }
    void setInstalledTag(const QString &tag) override { installedTag_ = tag; }

    QString launchProfileId() const override { return launchProfileId_; }
    void setLaunchProfileId(const QString &id) override { launchProfileId_ = id; }
    QString launchHost() const override { return launchHost_; }
    int launchPort() const override { return launchPort_; }
    int startupTimeoutMs() const override { return startupTimeoutMs_; }
    bool autoStart() const override { return autoStart_; }
    bool startOnDemand() const override { return startOnDemand_; }
    bool stopOnExit() const override { return stopOnExit_; }
    bool autoRestart() const override { return autoRestart_; }
    bool allowNonLoopback() const override { return allowNonLoopback_; }

    int connectionTimeoutMs() const override { return connectionTimeoutMs_; }
    int responseTimeoutMs() const override { return responseTimeoutMs_; }

    QStringList managedTasks() const override { return managedTasks_; }
    bool isManagedTask(const QString &task) const override { return managedTasks_.contains(task); }
    QString modelRecipeId() const override { return modelRecipeId_; }
    QString modelIdForTask(const QString &task) const override { return modelIdForTask_.value(task); }
    QString modelNameForTask(const QString &task) const override { return modelNameForTask_.value(task); }
    QString baseUrlForTask(const QString &task) const override { return baseUrlForTask_.value(task); }
    QString modelPathForTask(const QString &task) const override { return modelPathForTask_.value(task); }
    void setModelPathForTask(const QString &task, const QString &path) override { modelPathForTask_.insert(task, path); }
    QString projectorPathForTask(const QString &task) const override { return projectorPathForTask_.value(task); }
    void setProjectorPathForTask(const QString &task, const QString &path) override { projectorPathForTask_.insert(task, path); }
    QString draftPathForTask(const QString &task) const override { return draftPathForTask_.value(task); }
    void setDraftPathForTask(const QString &task, const QString &path) override { draftPathForTask_.insert(task, path); }

    QString selectedQuant(const QString &modelId) const override { return selectedQuant_.value(modelId); }
    void setSelectedQuant(const QString &modelId, const QString &quantId) override { selectedQuant_.insert(modelId, quantId); }
    void activateRepository(const QString &repo, const QString &task) override { activatedRepository_ = {repo, task}; }
    void save() override { ++saveCount_; }
};
