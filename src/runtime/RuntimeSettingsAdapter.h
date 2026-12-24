#pragma once

#include "gladllm/RuntimeSettings.h"

namespace gladocr {

class SettingsStore;

class RuntimeSettingsAdapter : public gladllm::RuntimeSettings
{
    Q_OBJECT

public:
    explicit RuntimeSettingsAdapter(SettingsStore &settings, QObject *parent = nullptr);

    QString runtimeRootDir() const override;
    QString runtimeModelsDir() const override;

    QString serverPath() const override;
    void setServerPath(const QString &path) override;
    QString runtimeBackend() const override;
    void setRuntimeBackend(const QString &backend) override;
    QString installedBuild() const override;
    void setInstalledBuild(const QString &build) override;
    QString runtimeChannel() const override;
    void setRuntimeChannel(const QString &channel) override;
    QString installedTag() const override;
    void setInstalledTag(const QString &tag) override;

    QString launchProfileId() const override;
    void setLaunchProfileId(const QString &id) override;
    QString launchHost() const override;
    int launchPort() const override;
    int startupTimeoutMs() const override;
    bool autoStart() const override;
    bool startOnDemand() const override;
    bool stopOnExit() const override;
    bool autoRestart() const override;
    bool allowNonLoopback() const override;

    int connectionTimeoutMs() const override;
    int responseTimeoutMs() const override;

    QStringList managedTasks() const override;
    bool isManagedTask(const QString &task) const override;
    QString modelRecipeId() const override;
    QString modelIdForTask(const QString &task) const override;
    QString modelNameForTask(const QString &task) const override;
    QString baseUrlForTask(const QString &task) const override;
    QString modelPathForTask(const QString &task) const override;
    void setModelPathForTask(const QString &task, const QString &path) override;
    QString projectorPathForTask(const QString &task) const override;
    void setProjectorPathForTask(const QString &task, const QString &path) override;
    QString draftPathForTask(const QString &task) const override;
    void setDraftPathForTask(const QString &task, const QString &path) override;

    QString selectedQuant(const QString &modelId) const override;
    void setSelectedQuant(const QString &modelId, const QString &quantId) override;
    void activateRepository(const QString &repo, const QString &task) override;
    void save() override;

private:
    SettingsStore &m_settings;
};

}  // namespace gladocr
