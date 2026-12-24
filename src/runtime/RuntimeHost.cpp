#include "runtime/RuntimeHost.h"

#include <QStringList>

#include "config/SecretStore.h"
#include "config/SettingsStore.h"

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

}  // namespace gladocr
