#include "gladllm/InstalledState.h"

#include <QLockFile>

namespace gladllm {

InstalledState::InstalledState(RuntimeSettings &settings, QObject *parent) : QObject(parent), m_settings(settings), m_rootDir(settings.runtimeRootDir()), m_modelsDir(settings.runtimeModelsDir())
{
    rebindLock();
    connect(&m_settings, &RuntimeSettings::changed, this, [this]() {
        const QString root = m_settings.runtimeRootDir();
        const QString models = m_settings.runtimeModelsDir();
        if (root == m_rootDir && models == m_modelsDir)
            return;
        m_rootDir = root;
        m_modelsDir = models;
        rebindLock();
        emit pathsChanged();
    });
}

RuntimePaths InstalledState::paths() const
{
    return RuntimePaths(m_settings.runtimeRootDir(), m_settings.runtimeModelsDir());
}

QLockFile &InstalledState::installLock()
{
    // A lock held by a moved runtime directory must not keep guarding the old
    // one, and the lock file name must never point somewhere we no longer
    // install. QLockFile cannot be renamed, so it is recreated; the old one is
    // unlocked explicitly, deterministically, before it is destroyed.
    const QString wanted = paths().installLockPath();
    if (wanted != m_lockPath) {
        if (m_installLock)
            m_installLock->unlock();
        m_installLock.reset();
        m_lockPath = wanted;
        m_installLock = std::make_unique<QLockFile>(wanted);
        m_installLock->setStaleLockTime(30 * 1000);
    }
    return *m_installLock;
}

void InstalledState::ensureDirectories()
{
    paths().ensureDirectories();
}

void InstalledState::rebindLock()
{
    installLock();
}

}  // namespace gladllm
