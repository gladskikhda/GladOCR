#pragma once

#include <QList>

#include "core/ModelProfiles.h"
#include "gladllm/ModelDescriptor.h"

namespace gladocr {

QList<gladllm::ModelDescriptor> modelDescriptorsFromProfiles(const QList<ModelProfiles::Profile> &profiles);

}  // namespace gladocr
