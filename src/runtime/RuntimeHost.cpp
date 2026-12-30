#include "runtime/RuntimeHost.h"

#include <QCoreApplication>

#include "config/SettingsStore.h"
#include "core/ConnectionRole.h"
#include "gladllm/SecretStore.h"
#include "gladllm/TaskRegistry.h"

namespace gladocr {

namespace {

QString taskKeyName(const QString &task)
{
    return task == QLatin1String("blockRecognition") ? QStringLiteral("check") : task;
}

}  // namespace

gladllm::SecretProvider secretProvider()
{
    return gladllm::SecretStore::makeDefaultProvider(SettingsStore::secretNamespace(), [](const QString &task) { return taskKeyName(task); });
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

QString taskMessage(gladllm::TaskMessage kind, const QString &task, const QString &detail)
{
    constexpr const char *kCtx = "gladocr::RuntimeHost";
    const auto trHost = [kCtx](const char *text) { return QCoreApplication::translate(kCtx, text); };

    switch (kind) {
    case gladllm::TaskMessage::ModelNotSelected:
        if (task == QLatin1String("decision"))
            return trHost("Decision model is not selected — pick a model in Settings → Decision model");
        if (task == QLatin1String("layout"))
            return trHost("Layout model is not selected — pick a model in Settings → Layout model");
        if (task == QLatin1String("fix"))
            return trHost("Fix model is not selected — pick a model in Settings → Models");
        if (task == QLatin1String("blockRecognition"))
            return trHost("Block OCR model is not selected — pick a model in Settings → Block OCR model");
        return {};
    case gladllm::TaskMessage::ModelFileNotFound:
        if (task == QLatin1String("decision"))
            return trHost("Decision model file not found: %1 — re-select the model in Settings → Decision model").arg(detail);
        if (task == QLatin1String("layout"))
            return trHost("Layout model file not found: %1 — re-select the model in Settings → Layout model").arg(detail);
        if (task == QLatin1String("fix"))
            return trHost("Fix model file not found: %1 — re-select the model in Settings → Models").arg(detail);
        if (task == QLatin1String("blockRecognition"))
            return trHost("Block OCR model file not found: %1 — re-select the model in Settings → Block OCR model").arg(detail);
        return {};
    case gladllm::TaskMessage::SwitchingToModel:
        if (task == QLatin1String("decision"))
            return trHost("Switching to the decision model…");
        if (task == QLatin1String("layout"))
            return trHost("Switching to the layout model…");
        if (task == QLatin1String("fix"))
            return trHost("Switching to the fix model…");
        if (task == QLatin1String("blockRecognition"))
            return trHost("Switching to the block OCR model…");
        return {};
    }
    return {};
}

}  // namespace gladocr
