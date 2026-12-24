#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>
#include <QTranslator>
#include <QtTest>

#include "FakeRuntimeSettings.h"
#include "gladllm/KnownModels.h"
#include "gladllm/LaunchProfileStore.h"

namespace {

struct TranslatorGuard {
    QTranslator translator;
    bool installed = false;

    bool loadAndInstall(const QString &path)
    {
        if (!translator.load(path))
            return false;
        installed = QCoreApplication::installTranslator(&translator);
        return installed;
    }

    ~TranslatorGuard()
    {
        if (installed)
            QCoreApplication::removeTranslator(&translator);
    }
};

}  // namespace

class TestModuleResources : public QObject
{
    Q_OBJECT

private slots:
    void theLaunchProfilesAndTheCatalogAreLinkedIn()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = dir.filePath(QStringLiteral("models"));

        gladllm::KnownModels models;
        gladllm::LaunchProfileStore store(settings, models);

        QVERIFY(QFile::exists(QStringLiteral(":/gladllm/serverLaunch.json")));
        QVERIFY(!store.activeProfileId().isEmpty());

        TranslatorGuard guard;
        QVERIFY(guard.loadAndInstall(QStringLiteral(":/gladllm/i18n/gladllm_ru.qm")));
        QCOMPARE(QCoreApplication::translate("gladllm::RuntimeController", "Starting server…"), QString::fromUtf8("Запуск сервера…"));
    }

    void everyMovedClassSpeaksRussian()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = dir.filePath(QStringLiteral("models"));

        gladllm::KnownModels models;
        gladllm::LaunchProfileStore store(settings, models);
        Q_UNUSED(store);

        TranslatorGuard guard;
        QVERIFY(guard.loadAndInstall(QStringLiteral(":/gladllm/i18n/gladllm_ru.qm")));

        struct Case {
            const char *context;
            const char *source;
            const char *expected;
        };
        const Case cases[] = {
            {"LlamaClient", "Request timed out after %1 ms", "Превышено время ожидания запроса (%1 мс)"},
            {"gladllm::RuntimeInstaller", "Checking for updates…", "Проверка обновлений…"},
            {"gladllm::ModelInstaller", "Invalid model selection", "Неверный выбор модели"},
            {"gladllm::ModelInstallTransaction", "Nothing prepared to install", "Ничего не подготовлено к установке"},
            {"gladllm::ConnectionProbe", "No server address", "Не указан адрес сервера"},
            {"gladllm::InstallTransaction",
             "Cannot tell which build is in use — nothing was removed. Install or activate a build first.",
             "Не удалось определить, какая сборка используется — ничего не удалено. Сначала установите или активируйте сборку."},
            {"gladllm::InstalledFilesModel", "Not used", "Не используется"},
            {"gladllm::SingleInstanceGuard",
             "Another %1 instance is already running; local server operations are disabled.",
             "Другой экземпляр %1 уже запущен; операции с локальным сервером отключены."},
        };

        for (const Case &c : cases)
            QCOMPARE(QCoreApplication::translate(c.context, c.source), QString::fromUtf8(c.expected));
    }
};

QTEST_GUILESS_MAIN(TestModuleResources)
#include "test_module_resources.moc"
