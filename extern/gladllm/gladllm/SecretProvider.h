#pragma once

#include <functional>

#include <QString>

namespace gladllm {

enum class SecretKind {
    ModelHubToken,
    EndpointKey,
};

enum class SecretStatus {
    Ok,
    NotFound,
    Refused,
    Unavailable,
    Failed,
};

struct SecretValue {
    QString value;
    QString error;
    SecretStatus status = SecretStatus::Ok;
};

using SecretProvider = std::function<SecretValue(SecretKind kind, const QString &task)>;

}  // namespace gladllm
