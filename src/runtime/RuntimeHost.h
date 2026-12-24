#pragma once

#include "gladllm/SecretProvider.h"

namespace gladllm {
class TaskRegistry;
}  // namespace gladllm

namespace gladocr {

gladllm::SecretProvider secretProvider();
void registerTasks(gladllm::TaskRegistry &tasks);

}  // namespace gladocr
