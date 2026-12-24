#include "runtime/RuntimeSettingsAdapter.h"

#include <QMetaMethod>

#include "config/SettingsStore.h"

namespace gladocr {

RuntimeSettingsAdapter::RuntimeSettingsAdapter(SettingsStore &settings, QObject *parent) : gladllm::RuntimeSettings(parent), m_settings(settings)
{
    const QMetaMethod target = QMetaMethod::fromSignal(&gladllm::RuntimeSettings::changed);
    const QMetaObject *meta = m_settings.metaObject();
    for (int i = 0; i < meta->methodCount(); ++i) {
        const QMetaMethod method = meta->method(i);
        if (method.methodType() != QMetaMethod::Signal)
            continue;
        if (method.parameterCount() != 0)
            continue;
        if (!QLatin1String(method.name()).endsWith(QLatin1String("Changed")))
            continue;
        QObject::connect(&m_settings, method, this, target);
    }
}

QString RuntimeSettingsAdapter::runtimeRootDir() const
{
    return m_settings.runtimeRootDir();
}

QString RuntimeSettingsAdapter::runtimeModelsDir() const
{
    return m_settings.runtimeModelsDir();
}

QString RuntimeSettingsAdapter::serverPath() const
{
    return m_settings.serverPath();
}

void RuntimeSettingsAdapter::setServerPath(const QString &path)
{
    m_settings.setServerPath(path);
}

QString RuntimeSettingsAdapter::runtimeBackend() const
{
    return m_settings.runtimeBackend();
}

void RuntimeSettingsAdapter::setRuntimeBackend(const QString &backend)
{
    m_settings.setRuntimeBackend(backend);
}

QString RuntimeSettingsAdapter::installedBuild() const
{
    return m_settings.installedBuild();
}

void RuntimeSettingsAdapter::setInstalledBuild(const QString &build)
{
    m_settings.setInstalledBuild(build);
}

QString RuntimeSettingsAdapter::runtimeChannel() const
{
    return m_settings.runtimeChannel();
}

void RuntimeSettingsAdapter::setRuntimeChannel(const QString &channel)
{
    m_settings.setRuntimeChannel(channel);
}

QString RuntimeSettingsAdapter::installedTag() const
{
    return m_settings.installedTag();
}

void RuntimeSettingsAdapter::setInstalledTag(const QString &tag)
{
    m_settings.setInstalledTag(tag);
}

QString RuntimeSettingsAdapter::launchProfileId() const
{
    return m_settings.launchProfileId();
}

void RuntimeSettingsAdapter::setLaunchProfileId(const QString &id)
{
    m_settings.setLaunchProfileId(id);
}

QString RuntimeSettingsAdapter::launchHost() const
{
    return m_settings.launchHost();
}

int RuntimeSettingsAdapter::launchPort() const
{
    return m_settings.launchPort();
}

int RuntimeSettingsAdapter::startupTimeoutMs() const
{
    return m_settings.startupTimeoutMs();
}

bool RuntimeSettingsAdapter::autoStart() const
{
    return m_settings.autoStart();
}

bool RuntimeSettingsAdapter::startOnDemand() const
{
    return m_settings.startOnDemand();
}

bool RuntimeSettingsAdapter::stopOnExit() const
{
    return m_settings.stopOnExit();
}

bool RuntimeSettingsAdapter::autoRestart() const
{
    return m_settings.autoRestart();
}

bool RuntimeSettingsAdapter::allowNonLoopback() const
{
    return m_settings.allowNonLoopback();
}

int RuntimeSettingsAdapter::connectionTimeoutMs() const
{
    return m_settings.connectionTimeoutMs();
}

int RuntimeSettingsAdapter::responseTimeoutMs() const
{
    return m_settings.responseTimeoutMs();
}

QStringList RuntimeSettingsAdapter::managedTasks() const
{
    return m_settings.managedRoles();
}

bool RuntimeSettingsAdapter::isManagedTask(const QString &task) const
{
    return m_settings.isManagedRole(task);
}

QString RuntimeSettingsAdapter::modelRecipeId() const
{
    return m_settings.modelRecipeId();
}

QString RuntimeSettingsAdapter::modelIdForTask(const QString &task) const
{
    return m_settings.requestProfileIdForRole(task);
}

QString RuntimeSettingsAdapter::modelNameForTask(const QString &task) const
{
    return m_settings.modelNameForRole(task);
}

QString RuntimeSettingsAdapter::baseUrlForTask(const QString &task) const
{
    return m_settings.effectiveBaseUrlForRole(task);
}

QString RuntimeSettingsAdapter::modelPathForTask(const QString &task) const
{
    return m_settings.launchModelPathForRole(task);
}

void RuntimeSettingsAdapter::setModelPathForTask(const QString &task, const QString &path)
{
    m_settings.setLaunchModelPathForRole(task, path);
}

QString RuntimeSettingsAdapter::projectorPathForTask(const QString &task) const
{
    return m_settings.launchMmprojPathForRole(task);
}

void RuntimeSettingsAdapter::setProjectorPathForTask(const QString &task, const QString &path)
{
    m_settings.setLaunchMmprojPathForRole(task, path);
}

QString RuntimeSettingsAdapter::draftPathForTask(const QString &task) const
{
    return m_settings.launchDraftPathForRole(task);
}

void RuntimeSettingsAdapter::setDraftPathForTask(const QString &task, const QString &path)
{
    m_settings.setLaunchDraftPathForRole(task, path);
}

QString RuntimeSettingsAdapter::selectedQuant(const QString &modelId) const
{
    return m_settings.selectedQuant(modelId);
}

void RuntimeSettingsAdapter::setSelectedQuant(const QString &modelId, const QString &quantId)
{
    m_settings.setSelectedQuant(modelId, quantId);
}

void RuntimeSettingsAdapter::activateRepository(const QString &repo, const QString &task)
{
    m_settings.selectModelProfile(repo, task);
}

void RuntimeSettingsAdapter::save()
{
    m_settings.forceSave();
}

}  // namespace gladocr
