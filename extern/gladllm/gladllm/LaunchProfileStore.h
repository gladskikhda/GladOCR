#pragma once

#include <QList>
#include <QObject>
#include <QString>

#include "gladllm/KnownModels.h"
#include "gladllm/LaunchParametersModel.h"
#include "gladllm/LaunchProfile.h"
#include "gladllm/ProfileStore.h"

class QAbstractListModel;

namespace gladllm {

class RuntimeSettings;

class LaunchProfileStore : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QAbstractListModel *draftModel READ draftModel CONSTANT)
    Q_PROPERTY(QString draftProfileId READ draftProfileId NOTIFY draftProfileChanged)
    Q_PROPERTY(QString activeProfileId READ activeProfileId NOTIFY activeProfileChanged)
    Q_PROPERTY(bool modelProfileMissing READ modelProfileMissing NOTIFY profileChanged)
    Q_PROPERTY(QString modelRuntimeNote READ modelRuntimeNote NOTIFY profileChanged)

public:
    explicit LaunchProfileStore(RuntimeSettings &settings, const KnownModels &models, const QString &builtInPath = QString(), QObject *parent = nullptr);

    QAbstractListModel *draftModel() const { return m_model; }
    QString draftProfileId() const { return m_draftProfileId; }
    QString activeProfileId() const;
    LaunchProfile activeProfile() const;
    LaunchProfile activeProfile(const QString &modelId, const QString &task) const;
    const KnownModels &models() const { return m_models; }

    bool modelProfileMissing() const;
    QString modelRuntimeNote() const;
    Q_INVOKABLE bool modelProfileMissingForRole(const QString &task) const;
    Q_INVOKABLE QString modelRuntimeNoteForRole(const QString &task) const;

    Q_INVOKABLE bool hasUserProfile() const;
    Q_INVOKABLE void reloadDraft();
    Q_INVOKABLE bool setDraftValue(int row, const QString &text);
    Q_INVOKABLE bool draftHasSecretLikeParameter() const;
    Q_INVOKABLE void saveDraft();
    Q_INVOKABLE void loadDefaultDraft();
    Q_INVOKABLE void resetToDefaults();

signals:
    void profileChanged();
    void draftProfileChanged();
    void activeProfileChanged();

private:
    static constexpr int kSchemaVersion = 1;

    const LaunchProfile *findPreset(const QString &id) const;
    bool ensureProfileResolved();
    bool presetMatches(const LaunchProfile &preset, const QString &backend, const QString &osTag) const;
    LaunchProfile compose(const LaunchProfile &profile, const QString &modelId, const QString &task) const;
    bool modelNotInCatalog(const QString &modelId) const;
    QString targetBackend() const;

    QString modelIdForRole(const QString &task) const;
    void composeDraft();

    RuntimeSettings &m_settings;
    const KnownModels &m_models;
    ProfileStore<LaunchProfile> m_profiles;
    QList<LaunchParameter> m_policy;
    QString m_draftProfileId;
    LaunchParametersModel *m_model = nullptr;
    bool m_resolving = false;
};

}  // namespace gladllm
