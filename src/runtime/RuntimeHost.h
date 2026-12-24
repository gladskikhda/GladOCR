#pragma once

#include <QString>

#include "gladllm/RuntimeController.h"
#include "gladllm/SecretProvider.h"

namespace gladllm {
class TaskRegistry;
}  // namespace gladllm

namespace gladocr {

gladllm::SecretProvider secretProvider();
void registerTasks(gladllm::TaskRegistry &tasks);
QString taskMessage(gladllm::TaskMessage kind, const QString &task, const QString &detail);

}  // namespace gladocr
