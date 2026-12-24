#pragma once

#include <QString>
#include <QStringList>

#include "gladllm/LaunchProfile.h"
#include "runtime/ResolvedConnection.h"

namespace gladllm {
struct ServerCapabilities;
}  // namespace gladllm

namespace gladocr {

class LaunchProfileStore;
class SettingsStore;

class ServerLaunchConfig
{
public:
    ServerLaunchConfig() = default;
    static ServerLaunchConfig fromSettings(const SettingsStore &settings, const LaunchProfileStore &launchProfiles, ConnectionRole role = ConnectionRole::BlockRecognition);
    QStringList toArguments(const gladllm::ServerCapabilities &caps) const;
    QString toDisplayCommand(const gladllm::ServerCapabilities &caps) const;

    QString program;
    QString modelPath;
    QString mmprojPath;
    QString draftPath;
    QString modelAlias;
    QString host = QStringLiteral("127.0.0.1");
    int port = 0;  // 0 = auto-pick (no --port passed / caller allocates)

    QList<gladllm::LaunchParameter> parameters;

    bool operator==(const ServerLaunchConfig &other) const;
    bool operator!=(const ServerLaunchConfig &other) const { return !(*this == other); }
};

}  // namespace gladocr
