#include "gladllm/LaunchProfileStore.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>

#include "gladllm/ModuleResources.h"
#include "gladllm/ProfileStore.h"
#include "gladllm/ReleaseCatalog.h"
#include "gladllm/RuntimePaths.h"
#include "gladllm/RuntimeSettings.h"

#include <algorithm>

namespace gladllm {

namespace {
const QString kUserFileName = QStringLiteral("serverLaunch.json");
const QString kLegacyCheckFileName = QStringLiteral("serverLaunchValidate.json");

QString resolvedBuiltInPath(const QString &builtInPath)
{
    gladllmInitResources();
    return builtInPath.isEmpty() ? QString::fromUtf8(LaunchProfile::kBuiltInPath) : builtInPath;
}
}  // namespace

LaunchProfileStore::LaunchProfileStore(RuntimeSettings &settings, const KnownModels &models, const QString &builtInPath, QObject *parent)
    : QObject(parent), m_settings(settings), m_models(models), m_profiles(resolvedBuiltInPath(builtInPath), kSchemaVersion, QStringLiteral("LaunchProfileStore")),
      m_model(new LaunchParametersModel(this))
{
    const QString effectiveBuiltInPath = resolvedBuiltInPath(builtInPath);
    m_profiles.setUserPath(QDir(RuntimePaths(m_settings.runtimeRootDir(), m_settings.runtimeModelsDir()).profilesDir()).filePath(kUserFileName));

    QString readError;
    QJsonParseError parseError{};
    QFile builtIn(effectiveBuiltInPath);
    if (builtIn.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(builtIn.readAll(), &parseError);
        if (parseError.error == QJsonParseError::NoError && doc.isObject())
            m_policy = LaunchProfile::parsePolicy(doc.object(), readError);
        else
            readError = parseError.errorString();
    } else {
        readError = builtIn.errorString();
    }
    if (!readError.isEmpty())
        qWarning("LaunchProfileStore: cannot load the launch profiles %s: %s", qUtf8Printable(effectiveBuiltInPath), qUtf8Printable(readError));

    m_profiles.reloadUserProfiles();

    // The draft (and the user copy) is the platform layer alone: the settings
    // table edits the machine's hardware parameters, everything else the app
    // and the model profiles own. A user copy carrying any other name — a
    // leftover of an older shape, or a hand edit — is dropped wholesale.
    QSet<QString> known;
    for (const LaunchProfile &preset : m_profiles.builtIn()) {
        for (const LaunchParameter &p : preset.parameters)
            known.insert(p.name);
    }
    const int dropped = m_profiles.dropUserProfiles([&known](const QString &, const LaunchProfile &profile) {
        for (const LaunchParameter &p : profile.parameters) {
            if (!known.contains(p.name))
                return true;
        }
        return false;
    });
    if (dropped > 0)
        qWarning("LaunchProfileStore: %d user launch profile(s) carried parameters outside the platform layer (policy, model and generation values are not the user's to store); the stale copies were "
                 "dropped",
                 dropped);

    const QString legacy = QFileInfo(m_profiles.userPath()).absoluteDir().filePath(kLegacyCheckFileName);
    if (QFile::exists(legacy) && !QFile::remove(legacy))
        qWarning("LaunchProfileStore: cannot remove the obsolete %s", qUtf8Printable(legacy));

    connect(&m_settings, &RuntimeSettings::changed, this, [this] {
        if (m_resolving)
            return;
        m_resolving = true;
        const bool emittedProfile = ensureProfileResolved();
        m_resolving = false;
        if (!emittedProfile)
            emit profileChanged();
    });
    ensureProfileResolved();
    reloadDraft();
}

bool LaunchProfileStore::hasUserProfile() const
{
    return m_profiles.hasUserProfile();
}

QString LaunchProfileStore::targetBackend() const
{
    const QString configured = m_settings.runtimeBackend();
    return configured.isEmpty() ? ReleaseCatalog::detectPlatform().backend : configured;
}

const LaunchProfile *LaunchProfileStore::findPreset(const QString &id) const
{
    return m_profiles.findBuiltIn(id);
}

bool LaunchProfileStore::presetMatches(const LaunchProfile &preset, const QString &backend, const QString &osTag) const
{
    const bool backendOk = preset.backend.isEmpty() || preset.backend == backend;
    const bool osOk = preset.os.isEmpty() || preset.os == osTag;
    return backendOk && osOk;
}

LaunchProfile LaunchProfileStore::compose(const LaunchProfile &profile, const QString &modelId, const QString &task) const
{
    LaunchProfile out = profile;

    QList<LaunchParameter> combined = m_policy + profile.parameters;
    if (!modelId.isEmpty()) {
        if (const ModelTaskBinding *binding = m_models.binding(modelId, task)) {
            for (const LaunchParameter &p : binding->launch) {
                bool replaced = false;
                for (LaunchParameter &existing : combined) {
                    if (existing.name == p.name) {
                        existing = p;
                        replaced = true;
                        break;
                    }
                }
                if (!replaced)
                    combined.append(p);
            }
        }
    }

    out.parameters = combined;
    int order = 1;
    for (LaunchParameter &parameter : out.parameters)
        parameter.order = order++;
    out.sortByOrder();
    return out;
}

bool LaunchProfileStore::ensureProfileResolved()
{
    bool emittedProfile = false;
    const QString resolved = activeProfileId();
    if (resolved != m_settings.launchProfileId()) {
        m_settings.setLaunchProfileId(resolved);
        emit activeProfileChanged();
        emit profileChanged();
        emittedProfile = true;
    }
    if (resolved != m_draftProfileId)
        reloadDraft();
    return emittedProfile;
}

QString LaunchProfileStore::activeProfileId() const
{
    const QString stored = m_settings.launchProfileId();
    const PlatformInfo platform = ReleaseCatalog::detectPlatform();
    const QString backend = targetBackend();
    const QString osTag = platform.osTag;

    if (const LaunchProfile *storedPreset = findPreset(stored); storedPreset && presetMatches(*storedPreset, backend, osTag))
        return stored;

    for (const LaunchProfile &p : m_profiles.builtIn()) {
        if (presetMatches(p, backend, osTag))
            return p.id;
    }
    for (const LaunchProfile &p : m_profiles.builtIn()) {
        if (p.backend.isEmpty() || p.backend == backend)
            return p.id;
    }
    return stored;
}

bool LaunchProfileStore::modelNotInCatalog(const QString &modelId) const
{
    return m_models.find(modelId) == nullptr;
}

bool LaunchProfileStore::modelProfileMissing() const
{
    return modelNotInCatalog(m_settings.modelRecipeId());
}

QString LaunchProfileStore::modelRuntimeNote() const
{
    const ModelDescriptor *model = m_models.find(m_settings.modelRecipeId());
    return model ? model->runtimeNote : QString();
}

bool LaunchProfileStore::modelProfileMissingForRole(const QString &task) const
{
    return modelNotInCatalog(modelIdForRole(task));
}

QString LaunchProfileStore::modelRuntimeNoteForRole(const QString &task) const
{
    const ModelDescriptor *model = m_models.find(modelIdForRole(task));
    return model ? model->runtimeNote : QString();
}

QString LaunchProfileStore::modelIdForRole(const QString &task) const
{
    return m_settings.modelIdForTask(task);
}

void LaunchProfileStore::composeDraft()
{
    // The table shows the platform layer alone: the machine's hardware
    // parameters, every row editable. The policy and the model's own rows are
    // the app's and the weights' — they reach the server through compose(),
    // not through the settings.
    m_model->resetFrom(m_profiles.merged(m_draftProfileId).parameters);
}

LaunchProfile LaunchProfileStore::activeProfile() const
{
    return activeProfile(m_settings.modelRecipeId(), QStringLiteral("blockRecognition"));
}

LaunchProfile LaunchProfileStore::activeProfile(const QString &modelId, const QString &task) const
{
    return compose(m_profiles.merged(activeProfileId()), modelId, task);
}

void LaunchProfileStore::reloadDraft()
{
    m_draftProfileId = activeProfileId();
    composeDraft();
    emit draftProfileChanged();
}

bool LaunchProfileStore::setDraftValue(int row, const QString &text)
{
    return m_model->setValue(row, text);
}

bool LaunchProfileStore::draftHasSecretLikeParameter() const
{
    return m_model->hasSecretLikeName();
}

void LaunchProfileStore::saveDraft()
{
    if (m_draftProfileId.isEmpty())
        return;

    LaunchProfile draft;
    draft.id = m_draftProfileId;
    draft.parameters = m_model->parameters();
    draft.sortByOrder();
    if (const LaunchProfile *preset = findPreset(m_draftProfileId)) {
        draft.name = preset->name;
        draft.os = preset->os;
        draft.backend = preset->backend;
        draft.description = preset->description;
    }

    const bool fileChanged = m_profiles.putUserProfile(draft);

    if (m_settings.launchProfileId() != m_draftProfileId) {
        m_settings.setLaunchProfileId(m_draftProfileId);
        emit activeProfileChanged();
    }
    if (fileChanged)
        emit profileChanged();
}

void LaunchProfileStore::loadDefaultDraft()
{
    const LaunchProfile *preset = findPreset(m_draftProfileId);
    if (!preset) {
        m_model->resetFrom(QList<LaunchParameter>());
        return;
    }
    m_model->resetFrom(preset->parameters);
}

void LaunchProfileStore::resetToDefaults()
{
    m_profiles.resetToBuiltIn();
    m_settings.setLaunchProfileId(QString());
    ensureProfileResolved();
    reloadDraft();
    emit profileChanged();
}

}  // namespace gladllm
