#include <QDir>
#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QtTest>

#include "FakeRuntimeSettings.h"
#include "gladllm/KnownModels.h"
#include "gladllm/LaunchProfileStore.h"
#include "gladllm/RuntimeController.h"
#include "gladllm/TaskRegistry.h"

using gladllm::KnownModels;
using gladllm::LaunchProfileStore;
using gladllm::RuntimeController;
using gladllm::TaskRegistry;

namespace {

QString writeEmptyLaunchCatalog(const QTemporaryDir &dir)
{
    const QString path = QDir(dir.path()).filePath(QStringLiteral("launch-presets.json"));
    QFile f(path);
    if (f.open(QIODevice::WriteOnly))
        f.write(QByteArrayLiteral("{ \"schemaVersion\": 1, \"profiles\": [] }").constData());
    return path;
}

}  // namespace

class TestRuntimeLifetime : public QObject
{
    Q_OBJECT

private slots:
    void qmlSingletonReturnsSameInstance()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());

        FakeRuntimeSettings settings;
        settings.runtimeRootDir_ = dir.path();
        settings.runtimeModelsDir_ = QDir(dir.path()).filePath(QStringLiteral("models"));
        KnownModels models;
        TaskRegistry tasks;
        tasks.registerTask(QStringLiteral("translate"), QStringLiteral("Translation"));
        tasks.setDefaultTask(QStringLiteral("translate"));
        LaunchProfileStore launchProfiles(settings, models, writeEmptyLaunchCatalog(dir));
        RuntimeController runtime(settings, launchProfiles, tasks, models);

        QQmlEngine engine;
        qmlRegisterSingletonInstance("TestHost", 1, 0, "Runtime", &runtime);

        QQmlComponent component(&engine);
        component.setData(QByteArray("import TestHost 1.0\n"
                                     "import QtQml 2.0\n"
                                     "QtObject { property var rt: Runtime }\n"),
                          QUrl(QStringLiteral("qrc:/test/instance.qml")));
        QVERIFY2(component.isReady(), qPrintable(component.errorString()));

        QScopedPointer<QObject> obj(component.create());
        QVERIFY(obj != nullptr);
        QVERIFY(obj->property("rt").isValid());

        QObject *fromQml = qvariant_cast<QObject *>(obj->property("rt"));
        QVERIFY(fromQml != nullptr);
        QCOMPARE(fromQml, static_cast<QObject *>(&runtime));
    }
};

QTEST_MAIN(TestRuntimeLifetime)
#include "test_runtime_lifetime.moc"
