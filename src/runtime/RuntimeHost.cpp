#include "runtime/RuntimeHost.h"

#include <QCoreApplication>
#include <QStringList>

#include "config/SecretStore.h"
#include "config/SettingsStore.h"
#include "core/ConnectionRole.h"
#include "gladllm/TaskRegistry.h"

namespace gladocr {

namespace {

gladllm::SecretStatus toSecretStatus(SecretStore::Status status)
{
    switch (status) {
    case SecretStore::Status::Ok:
        return gladllm::SecretStatus::Ok;
    case SecretStore::Status::NotFound:
        return gladllm::SecretStatus::NotFound;
    case SecretStore::Status::Refused:
        return gladllm::SecretStatus::Refused;
    case SecretStore::Status::Unavailable:
        return gladllm::SecretStatus::Unavailable;
    case SecretStore::Status::Failed:
        return gladllm::SecretStatus::Failed;
    }
    return gladllm::SecretStatus::Failed;
}

QString taskKeyName(const QString &task)
{
    return task == QLatin1String("blockRecognition") ? QStringLiteral("check") : task;
}

}  // namespace

gladllm::SecretProvider secretProvider()
{
    return [](gladllm::SecretKind kind, const QString &task) -> gladllm::SecretValue {
        const QString ns = SettingsStore::secretNamespace();
        gladllm::SecretValue result;
        if (kind == gladllm::SecretKind::ModelHubToken) {
            SecretStore::read(ns + QStringLiteral("hf/token"), &result.value, &result.error);
            result.status = toSecretStatus(SecretStore::lastStatus());
            return result;
        }
        if (task.isEmpty()) {
            SecretStore::read(ns + QStringLiteral("provider/apiKey"), &result.value, &result.error);
            result.status = toSecretStatus(SecretStore::lastStatus());
            return result;
        }
        const QStringList ids = {
            ns + QStringLiteral("provider/apiKey/") + taskKeyName(task),
            ns + QStringLiteral("provider/apiKey"),
        };
        SecretStore::readFirst(ids, &result.value, &result.error);
        result.status = toSecretStatus(SecretStore::lastStatus());
        return result;
    };
}

void registerTasks(gladllm::TaskRegistry &tasks)
{
    for (const ConnectionRole role : connectionRoles) {
        switch (role) {
        case ConnectionRole::Layout:
            tasks.registerTask(connectionRoleName(role), QCoreApplication::translate("RoleProfiles", "Markup"));
            break;
        case ConnectionRole::BlockRecognition:
            tasks.registerTask(connectionRoleName(role), QCoreApplication::translate("RoleProfiles", "Block recognition"), {QStringLiteral("check")});
            break;
        case ConnectionRole::Decision:
            tasks.registerTask(connectionRoleName(role), QCoreApplication::translate("RoleProfiles", "Verification"));
            break;
        case ConnectionRole::Fix:
            tasks.registerTask(connectionRoleName(role), QCoreApplication::translate("RoleProfiles", "Block fix"));
            break;
        }
    }
    tasks.setDefaultTask(connectionRoleName(ConnectionRole::BlockRecognition));
}

}  // namespace gladocr
