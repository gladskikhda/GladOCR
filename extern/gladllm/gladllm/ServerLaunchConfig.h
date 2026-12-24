#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "gladllm/LaunchProfile.h"

namespace gladllm {

class LaunchProfileStore;
class RuntimeSettings;
struct ServerCapabilities;

class ServerLaunchConfig
{
public:
    ServerLaunchConfig() = default;
    static ServerLaunchConfig fromSettings(const RuntimeSettings &settings, const LaunchProfileStore &launchProfiles, const QString &task);
    QStringList toArguments(const ServerCapabilities &caps) const;
    QString toDisplayCommand(const ServerCapabilities &caps) const;

    QString program;
    QString modelPath;
    QString mmprojPath;
    QString draftPath;
    QString modelAlias;
    QString host = QStringLiteral("127.0.0.1");
    int port = 0;  // 0 = auto-pick (no --port passed / caller allocates)

    QList<LaunchParameter> parameters;

    bool operator==(const ServerLaunchConfig &other) const;
    bool operator!=(const ServerLaunchConfig &other) const { return !(*this == other); }
};

}  // namespace gladllm
