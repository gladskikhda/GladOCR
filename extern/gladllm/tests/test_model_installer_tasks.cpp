#include <QTemporaryDir>
#include <QtTest>

#include "FakeRuntimeSettings.h"
#include "gladllm/InstalledState.h"
#include "gladllm/KnownModels.h"
#include "gladllm/LaunchProfileStore.h"
#include "gladllm/ModelDescriptor.h"
#include "gladllm/ModelInstaller.h"
#include "gladllm/ModelQuantModel.h"
#include "gladllm/RuntimeController.h"
#include "gladllm/TaskRegistry.h"

class TestModelInstallerTasks : public QObject
{
    Q_OBJECT

private slots:
    void quantModelOfAnUnknownTaskIsNull()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = dir.filePath(QStringLiteral("models"));
        settings.managedTasks_ = {QStringLiteral("translate")};

        gladllm::TaskRegistry tasks;
        tasks.registerTask(QStringLiteral("translate"), QStringLiteral("Translation"));
        tasks.setDefaultTask(QStringLiteral("translate"));

        gladllm::ModelDescriptor descriptor;
        descriptor.id = QStringLiteral("demo-translator");
        descriptor.title = QStringLiteral("Demo Translator");
        descriptor.files.repo = QStringLiteral("org/demo-translator");
        gladllm::ModelQuantization q;
        q.id = QStringLiteral("Q8_0");
        q.file = QStringLiteral("demo-Q8_0.gguf");
        q.sizeBytes = 1024;
        descriptor.files.quants.append(q);
        gladllm::ModelTaskBinding binding;
        binding.isDefault = true;
        descriptor.tasks.insert(QStringLiteral("translate"), binding);

        gladllm::KnownModels models;
        models.set({descriptor});

        gladllm::InstalledState state(settings);
        gladllm::LaunchProfileStore launchProfiles(settings, models);
        gladllm::RuntimeController runtime(settings, launchProfiles, tasks, models);
        gladllm::ModelInstaller installer(settings, runtime, state, tasks, models);

        QCOMPARE(installer.quantModel(QStringLiteral("translate")), installer.quantModel(QStringLiteral("translate")));
        QVERIFY(installer.quantModel(QStringLiteral("translate")) != nullptr);
        QVERIFY(installer.quantModel(QStringLiteral("nobody")) == nullptr);
        QVERIFY(installer.allQuantModel() != installer.quantModel(QStringLiteral("translate")));
        QCOMPARE(installer.allModels(), installer.allQuantModel());

        auto *translateModel = qobject_cast<gladllm::ModelQuantModel *>(installer.quantModel(QStringLiteral("translate")));
        QVERIFY(translateModel != nullptr);
        QCOMPARE(translateModel->rowCount(), 1);
        QCOMPARE(translateModel->rowIndexOf(QStringLiteral("demo-translator")), 0);
    }
};

QTEST_GUILESS_MAIN(TestModelInstallerTasks)
#include "test_model_installer_tasks.moc"
