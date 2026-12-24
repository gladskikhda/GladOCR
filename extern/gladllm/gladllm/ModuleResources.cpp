#include "gladllm/ModuleResources.h"

#include <QtGlobal>

#include <mutex>

void gladllmInitResources()
{
    static std::mutex mutex;
    std::lock_guard<std::mutex> lock(mutex);
    static bool initialized = false;
    if (initialized)
        return;
    initialized = true;
    Q_INIT_RESOURCE(gladllm_launch);
    Q_INIT_RESOURCE(gladllm_translations);
}
