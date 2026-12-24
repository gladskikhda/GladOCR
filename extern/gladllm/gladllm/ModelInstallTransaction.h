#pragma once

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <memory>

#include "gladllm/InstallLockGuard.h"
#include "gladllm/ModelCatalog.h"
#include "gladllm/ModelPreset.h"
#include "gladllm/ModelRegistry.h"
#include "gladllm/SecretProvider.h"
#include "gladllm/StagedInstall.h"

namespace gladllm {

class DownloadGroup;
class DownloadManager;
class InstalledState;
class KnownModels;
class RuntimeSettings;
class TaskRegistry;

class ModelInstallTransaction : public QObject
{
    Q_OBJECT

public:
    enum State : int { Idle = 0, Fetching = 1, ReadyToDownload = 2, Downloading = 3, Error = 4 };
    Q_ENUM(State)

    explicit ModelInstallTransaction(RuntimeSettings &settings, InstalledState &state, const KnownModels &models, const TaskRegistry &tasks, QObject *parent = nullptr);
    ~ModelInstallTransaction() override;

    void setSecretProvider(const SecretProvider &provider);
    void shutdown();

    State state() const { return m_state; }
    bool busy() const { return m_busy; }
    double progress() const { return m_progress; }
    const QString &statusMessage() const { return m_statusMessage; }

    void setInstalled(const QList<ModelEntry> &installed) { m_installed = installed; }

    void prepare(const ModelPreset &preset, const QString &role);
    void installPrepared();
    void cancel();
    void retranslate();

    static QString repoDirName(const QString &repo);
    static void selectModelFiles(const QList<HfFile> &tree, const QString &prefer, const QString &preferMmproj, QStringList *modelPaths, QString &mmprojRel);
    static bool preserveExistingFiles(const QString &finalDir, const QString &stagingDir, const QStringList &writtenNames, QString *error = nullptr);
    static bool moduleAlreadyOnDisk(const QString &dir, const QString &relPath, const QString &expected, const QString &revision, const QList<ModelEntry> &installed, QString ModelEntry::*which);

signals:
    void stateChanged(int state);
    void busyChanged(bool busy);
    void progressChanged(double progress);
    void statusMessageChanged(const QString &message);
    void installedListReplaced(const QList<gladllm::ModelEntry> &installed);

private:
    struct InstallPlan {
        QString repo;
        QString revision;
        QString title;
        QString license;
        QJsonObject appFields;
        int ctxSize = 0;
        QString presetId;
        QString dir;                         // <modelsDir>/<org>__<repo>
        QString modelPath;                   // absolute first part after install
        QString mmprojRel;                   // repo-relative projector path, or empty
        QString mtpRel;                      // repo-relative draft path, or empty
        QString mtpRepo;                     // the draft's repo (differs from repo for DSpark)
        QString mtpRevision;                 // pinned draft-repo commit, or empty
        QStringList modelNames;              // repo-relative model file paths (all parts)
        QHash<QString, QString> fileSha256;  // preset-pinned digest per file name (lowercased)
        QList<HfFile> files;                 // full candidate file list for the repo
    };

    void setState(State next);
    void setBusy(bool busy);
    void setProgress(double p);
    void setStatusMessage(const QString &msg);

    void beginPrepare(const ModelPreset &preset);
    void onPrepareDone(const InstallPlan &p, const QString &err);
    void beginDownload();
    void enqueueModelFiles(bool mmprojOnDisk, bool mtpOnDisk);
    void enqueueFile(const QString &repoPath, const QString &repo, const QString &commitSha);
    QString expectedShaFor(const QString &repoPath) const;
    bool preservePendingFiles(QString *error);
    void maybeFinishDownloads();
    QString hubToken() const;
    void completeInstall();
    void releaseInstallLock();

    RuntimeSettings &m_settings;
    InstalledState &m_installState;
    const KnownModels &m_models;
    const TaskRegistry &m_tasks;
    SecretProvider m_secretProvider;
    DownloadManager *m_downloads = nullptr;
    DownloadGroup *m_group = nullptr;

    State m_state = Idle;
    bool m_busy = false;
    double m_progress = 0.0;
    QString m_statusMessage;

    InstallPlan m_pending;
    QString m_installDir;
    std::unique_ptr<StagedInstall> m_staging;
    std::unique_ptr<InstallLockGuard> m_lock;
    QString m_pendingRole;  // install auto-activates this task
    int m_prepareGeneration = 0;
    QList<ModelEntry> m_installed;
};

}  // namespace gladllm
