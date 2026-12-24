#pragma once

#include <memory>
#include <QObject>

#include "gladllm/RuntimePaths.h"
#include "gladllm/RuntimeSettings.h"

class QLockFile;

namespace gladllm {

class InstalledState : public QObject
{
    Q_OBJECT

public:
    explicit InstalledState(RuntimeSettings &settings, QObject *parent = nullptr);
    RuntimePaths paths() const;
    QLockFile &installLock();
    void ensureDirectories();

signals:
    void pathsChanged();

private:
    void rebindLock();

private:
    RuntimeSettings &m_settings;
    QString m_rootDir;
    QString m_modelsDir;
    std::unique_ptr<QLockFile> m_installLock;
    QString m_lockPath;
};

}  // namespace gladllm
