#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "FakeRuntimeSettings.h"
#include "gladllm/InstalledState.h"

class TestInstalledState : public QObject
{
    Q_OBJECT

private slots:
    void followsThePathsOfTheSettings();
};

void TestInstalledState::followsThePathsOfTheSettings()
{
    QTemporaryDir dir;
    QTemporaryDir other;
    FakeRuntimeSettings settings;
    settings.runtimeRootDir_ = dir.path();
    settings.runtimeModelsDir_ = dir.filePath(QStringLiteral("models"));
    gladllm::InstalledState state(settings);
    QSignalSpy spy(&state, &gladllm::InstalledState::pathsChanged);
    QCOMPARE(state.paths().runtimeDir(), QDir(dir.path()).filePath(QStringLiteral("runtime")));

    settings.runtimeRootDir_ = other.path();
    settings.touch();
    QCOMPARE(state.paths().runtimeDir(), QDir(other.path()).filePath(QStringLiteral("runtime")));
    QCOMPARE(spy.count(), 1);
}

QTEST_MAIN(TestInstalledState)
#include "test_installed_state.moc"
