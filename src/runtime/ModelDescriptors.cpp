#include "runtime/ModelDescriptors.h"

#include <QJsonObject>

using gladllm::ModelDescriptor;
using gladllm::ModelFiles;
using gladllm::ModelMemoryCard;
using gladllm::ModelModule;
using gladllm::ModelQuantization;
using gladllm::ModelTaskBinding;

namespace gladocr {

namespace {

ModelModule toModelModule(const ModelProfiles::Module &module)
{
    ModelModule out;
    out.id = module.id;
    out.file = module.file;
    out.sha256 = module.sha256;
    out.repo = module.repo;
    out.revision = module.revision;
    out.sizeBytes = module.sizeBytes;
    return out;
}

ModelFiles toModelFiles(const ModelProfiles::Files &files)
{
    ModelFiles out;
    out.repo = files.repo;
    out.revision = files.revision;
    out.quants.reserve(files.quants.size());
    for (const ModelProfiles::Quant &quant : files.quants) {
        ModelQuantization item;
        item.id = quant.id;
        item.file = quant.file;
        item.sha256 = quant.sha256;
        item.sizeBytes = quant.sizeBytes;
        out.quants.append(item);
    }
    out.projector = toModelModule(files.mmproj);
    out.draft = toModelModule(files.mtp);
    return out;
}

ModelMemoryCard toModelMemoryCard(const ModelProfiles::Memory &memory)
{
    ModelMemoryCard out;
    out.nLayer = memory.nLayer;
    out.nKvLayers = memory.nKvLayers;
    out.nHead = memory.nHead;
    out.nKvHead = memory.nKvHead;
    out.headDim = memory.headDim;
    out.nEmbd = memory.nEmbd;
    out.nFf = memory.nFf;
    out.nMoeLayers = memory.nMoeLayers;
    out.nExpertUsed = memory.nExpertUsed;
    out.nExpertFf = memory.nExpertFf;
    out.visionTokens = memory.visionTokens;
    out.visionBytesPerToken = memory.visionBytesPerToken;
    out.visionBufferBytes = memory.visionBufferBytes;
    out.draftBytes = memory.draftBytes;
    out.draftKvBytesPerToken = memory.draftKvBytesPerToken;
    out.draftContextBytes = memory.draftContextBytes;
    out.workingSetBytesPerToken = memory.workingSetBytesPerToken;
    out.workingSetContextBytes = memory.workingSetContextBytes;
    out.kvBytesPerToken = memory.kvBytesPerToken;
    out.kvBytesFixed = memory.kvBytesFixed;
    out.cpuOffload = memory.cpuOffload;
    out.ramHeadroomBytes = memory.ramHeadroomBytes;
    out.valid = memory.valid;
    return out;
}

}  // namespace

QList<ModelDescriptor> modelDescriptorsFromProfiles(const QList<ModelProfiles::Profile> &profiles)
{
    QList<ModelDescriptor> out;
    out.reserve(profiles.size());
    for (const ModelProfiles::Profile &profile : profiles) {
        ModelDescriptor descriptor;
        descriptor.id = profile.id;
        descriptor.title = profile.title;
        descriptor.minBuild = profile.minBuild;
        descriptor.license = profile.license;
        descriptor.runtimeNote = profile.runtimeNote;
        descriptor.provenance = ModelProfiles::provenanceLine(profile);
        descriptor.externalOnly = profile.externalOnly;
        descriptor.files = toModelFiles(profile.files);
        descriptor.memory = toModelMemoryCard(profile.memory);

        for (auto it = profile.roles.constBegin(); it != profile.roles.constEnd(); ++it) {
            ModelTaskBinding binding;
            binding.alias = it.value().alias;
            binding.launch = it.value().launch;
            binding.isDefault = it.value().isDefault || profile.isDefault;
            binding.fullVisionBudget = (it.key() == QLatin1String("layout"));
            binding.appFields = QJsonObject{{QStringLiteral("parser"), it.value().parser}};
            descriptor.tasks.insert(it.key(), binding);
        }
        out.append(std::move(descriptor));
    }
    return out;
}

}  // namespace gladocr
