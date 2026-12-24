#pragma once

#include <memory>
#include <QObject>

#include "config/SettingsStore.h"
#include "gladllm/RuntimePaths.h"

class QLockFile;

namespace gladocr {

class InstalledState : public QObject
{
    Q_OBJECT

public:
    explicit InstalledState(SettingsStore &settings, QObject *parent = nullptr);
    gladllm::RuntimePaths paths() const;
    QLockFile &installLock();
    void ensureDirectories();

signals:
    void pathsChanged();

private:
    void rebindLock();

private:
    SettingsStore &m_settings;
    std::unique_ptr<QLockFile> m_installLock;
    QString m_lockPath;
};

}  // namespace gladocr
