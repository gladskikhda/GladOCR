#include <QFont>
#include <QGuiApplication>
#include <QIcon>
#include <QLibraryInfo>
#include <QLockFile>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QtWebEngineQuick/qtwebenginequickglobal.h>

#include "app/AppController.h"
#include "app/EditorBridge.h"
#include "app/I18n.h"
#include "app/OcrImageProvider.h"
#include "app/ProblemLog.h"
#include "app/UiController.h"
#include "app/VerificationPromptStore.h"
#include "app/WindowPlacement.h"
#include "config/RequestProfileStore.h"
#include "config/SettingsStore.h"
#include "core/ModelProfiles.h"
#include "gladllm/ConnectionProbe.h"
#include "gladllm/HardwareInfo.h"
#include "gladllm/HostInfo.h"
#include "gladllm/InstalledState.h"
#include "gladllm/InstallTransaction.h"
#include "gladllm/KnownModels.h"
#include "gladllm/LaunchProfileStore.h"
#include "gladllm/ModelInstaller.h"
#include "gladllm/ModuleResources.h"
#include "gladllm/RuntimeController.h"
#include "gladllm/RuntimeInstaller.h"
#include "gladllm/RuntimePaths.h"
#include "gladllm/SecretStore.h"
#include "gladllm/SingleInstanceGuard.h"
#include "gladllm/TaskRegistry.h"
#include "runtime/ModelDescriptors.h"
#include "runtime/RuntimeHost.h"
#include "runtime/RuntimeLog.h"
#include "runtime/RuntimeSettingsAdapter.h"
#include "runtime/SelfTestController.h"

namespace {

void setApplicationIdentity()
{
    QCoreApplication::setOrganizationName(QStringLiteral("gladocr"));
    QCoreApplication::setApplicationName(QStringLiteral("GladOCR"));
    gladllm::setApplicationName(QStringLiteral("GladOCR"));
    gladllm::setManagedAlias(QStringLiteral("gladocr-local"));
    gladllm::SecretStore::setServiceName(QStringLiteral("org.gladocr.app"));
    gladllm::SecretStore::setCredentialPrefix(QStringLiteral("GladOCR"));
}

QIcon makeWindowIcon()
{
#ifdef Q_OS_MACOS
    // macOS HIG uses an 824x824 squircle inside 1024x1024 (~80.5%);
    // setWindowIcon overrides the bundle .icns in the Dock, so full-size PNGs look oversized.
    const QString pattern = QStringLiteral(":/icons/macos/gladocr-%1.png");
#else
    const QString pattern = QStringLiteral(":/icons/gladocr-%1.png");
#endif
    QIcon windowIcon;
    for (const auto size : {16, 24, 32, 48, 64, 128, 256, 512, 1024})
        windowIcon.addFile(pattern.arg(size), QSize(size, size));
    return windowIcon;
}

// The system UI stack, the first family that exists wins (QFont::setFamilies).
// Set on the application font so it reaches plain Text as well — QML controls
// inherit the window font, but a bare Text reads the application font.
void applyUiFont(QGuiApplication &app)
{
#ifdef Q_OS_MACOS
    const QStringList families = {QStringLiteral("SF Pro Text"), QStringLiteral("SF Pro Display")};
#elif defined(Q_OS_WIN)
    const QStringList families = {QStringLiteral("Segoe UI")};
#else
    const QStringList families = {QStringLiteral("Ubuntu"), QStringLiteral("Cantarell"), QStringLiteral("Roboto")};
#endif
    QFont uiFont;
    uiFont.setFamilies(families);
    app.setFont(uiFont);
}

void applyVisualStyle(QGuiApplication &app)
{
    app.setWindowIcon(makeWindowIcon());
    QQuickStyle::setStyle(QStringLiteral("Fusion"));
    applyUiFont(app);
}

void prepareRuntimeDirectories(const gladllm::RuntimePaths &paths)
{
    const QString dirError = paths.ensureDirectories();
    if (!dirError.isEmpty())
        qWarning().noquote() << dirError;

    QLockFile installLock(paths.installLockPath());
    installLock.setStaleLockTime(30 * 1000);
    if (installLock.tryLock(0)) {
        gladllm::InstallTransaction::cleanupStaging(paths, false);
        installLock.unlock();
    } else {
        gladllm::InstallTransaction::cleanupStaging(paths);
    }
}

void connectShutdownHandlers(QGuiApplication &app,
                             gladllm::SingleInstanceGuard &instanceGuard,
                             gladllm::RuntimeController &runtimeController,
                             gladllm::RuntimeInstaller &runtimeInstaller,
                             gladllm::ModelInstaller &modelInstaller)
{
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &instanceGuard, &gladllm::SingleInstanceGuard::release);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &runtimeController, &gladllm::RuntimeController::shutdownSync);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &runtimeInstaller, &gladllm::RuntimeInstaller::shutdown);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &modelInstaller, &gladllm::ModelInstaller::shutdown);
}

void setupQmlEngine(QQmlApplicationEngine &engine, gladocr::AppController &appController, gladocr::UiController &uiController, gladocr::WindowPlacement &windowPlacement)
{
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "Controller", &appController);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "UiController", &uiController);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "WindowPlacement", &windowPlacement);
    // The editor wrapper instantiates its bridge per view; a bare type name
    // inside WebChannel.registeredObjects resolves to null.
    qmlRegisterType<gladocr::EditorBridge>("GladOCR", 1, 0, "EditorBridge");

    engine.addImageProvider(QStringLiteral("ocr"), new gladocr::OcrImageProvider(&appController));
}

}  // namespace

int main(int argc, char *argv[])
{
    qInfo() << "runtime Qt:" << qVersion() << QLibraryInfo::path(QLibraryInfo::LibrariesPath);

    QtWebEngineQuick::initialize();
    QGuiApplication app(argc, argv);

    setApplicationIdentity();
    gladllmInitResources();
    applyVisualStyle(app);

    gladocr::SettingsStore settingsStore;
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "Settings", &settingsStore);

    gladocr::RuntimeSettingsAdapter runtimeSettings(settingsStore);

    gladocr::I18n i18n(settingsStore);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "I18n", &i18n);

    const QList<gladocr::ModelProfiles::Profile> modelProfiles = gladocr::ModelProfiles::instance();

    gladocr::RequestProfileStore requestProfilesBlock(settingsStore, gladocr::ConnectionRole::BlockRecognition);
    requestProfilesBlock.setModelProfiles(modelProfiles);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "RequestProfilesBlock", &requestProfilesBlock);

    gladocr::RequestProfileStore requestProfilesDecision(settingsStore, gladocr::ConnectionRole::Decision);
    requestProfilesDecision.setModelProfiles(modelProfiles);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "RequestProfilesDecision", &requestProfilesDecision);

    gladocr::RequestProfileStore requestProfilesLayout(settingsStore, gladocr::ConnectionRole::Layout);
    requestProfilesLayout.setModelProfiles(modelProfiles);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "RequestProfilesLayout", &requestProfilesLayout);

    gladocr::RequestProfileStore requestProfilesFix(settingsStore, gladocr::ConnectionRole::Fix);
    requestProfilesFix.setModelProfiles(modelProfiles);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "RequestProfilesFix", &requestProfilesFix);

    gladocr::VerificationPromptStore verificationPrompts(settingsStore);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "Verification", &verificationPrompts);

    gladllm::KnownModels knownModels;
    knownModels.set(gladocr::modelDescriptorsFromProfiles(modelProfiles));

    gladllm::LaunchProfileStore launchProfiles(runtimeSettings, knownModels);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "LaunchProfiles", &launchProfiles);

    gladllm::TaskRegistry taskRegistry;
    gladocr::registerTasks(taskRegistry);

    gladllm::InstalledState installedState(runtimeSettings);

    // Loggers outlive their owners by construction: declared first so the
    // owners' teardown cannot touch a dead log target.
    gladocr::RuntimeLog runtimeLog(runtimeSettings);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "RuntimeLog", &runtimeLog);

    gladllm::RuntimePaths runtimePaths(settingsStore.runtimeRootDir(), settingsStore.runtimeModelsDir());
    prepareRuntimeDirectories(runtimePaths);

    gladllm::SingleInstanceGuard instanceGuard(runtimePaths.instanceLockPath());
    QString guardError;
    const bool soleInstance = instanceGuard.tryAcquire(guardError);
    if (!soleInstance)
        qWarning().noquote() << guardError;

    gladllm::RuntimeController runtimeController(runtimeSettings, launchProfiles, taskRegistry, knownModels, &installedState);
    runtimeController.setSecretProvider(gladocr::secretProvider());
    runtimeController.setTaskMessageHandler(gladocr::taskMessage);
    runtimeController.setSingleInstanceHeld(!soleInstance);
    runtimeController.bindSingleInstanceGuard(&instanceGuard);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "Runtime", &runtimeController);
    QObject::connect(&runtimeController, &gladllm::RuntimeController::serverChanged, &runtimeLog, [&runtimeLog, &runtimeController]() { runtimeLog.setServer(runtimeController.server()); });
    runtimeLog.setServer(runtimeController.server());

    // The settings ask the server whether it answers: the check belongs to
    // the runtime layer, so the UI does not touch the network itself.
    gladllm::ConnectionProbe connectionProbe(runtimeSettings);
    connectionProbe.setSecretProvider(gladocr::secretProvider());
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "ConnectionProbe", &connectionProbe);

    gladocr::SelfTestController selfTestController(settingsStore, runtimeController, requestProfilesBlock);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "SelfTest", &selfTestController);

    gladllm::RuntimeInstaller runtimeInstaller(runtimeSettings, installedState);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "RuntimeInstaller", &runtimeInstaller);

    gladllm::HardwareInfo hardwareInfo;
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "HardwareInfo", &hardwareInfo);

    gladllm::ModelInstaller modelInstaller(runtimeSettings, runtimeController, installedState, taskRegistry, knownModels);
    modelInstaller.setSecretProvider(gladocr::secretProvider());
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "ModelInstaller", &modelInstaller);

    connectShutdownHandlers(app, instanceGuard, runtimeController, runtimeInstaller, modelInstaller);

    gladocr::ProblemLog problemLog;
    gladocr::AppController appController(settingsStore, runtimeController, requestProfilesBlock, requestProfilesLayout, requestProfilesFix, verificationPrompts);
    appController.setProblemLog(&problemLog);
    qmlRegisterSingletonInstance("GladOCR", 1, 0, "Log", &problemLog);
    gladocr::UiController uiController(settingsStore);
    gladocr::WindowPlacement windowPlacement;

    QQmlApplicationEngine engine;

    QObject::connect(&i18n, &gladocr::I18n::languageApplied, &engine, [&engine]() { engine.retranslate(); });
    QObject::connect(&i18n, &gladocr::I18n::languageApplied, &runtimeController, &gladllm::RuntimeController::retranslate);
    QObject::connect(&i18n, &gladocr::I18n::languageApplied, &runtimeInstaller, &gladllm::RuntimeInstaller::retranslate);
    QObject::connect(&i18n, &gladocr::I18n::languageApplied, &modelInstaller, &gladllm::ModelInstaller::retranslate);
    QObject::connect(&i18n, &gladocr::I18n::languageApplied, &selfTestController, &gladocr::SelfTestController::retranslate);
    QObject::connect(&i18n, &gladocr::I18n::languageApplied, &appController, &gladocr::AppController::retranslate);
    QObject::connect(&i18n, &gladocr::I18n::languageApplied, &problemLog, &gladocr::ProblemLog::retranslate);

    setupQmlEngine(engine, appController, uiController, windowPlacement);
    // A missing catalog leaves the whole interface in English: the app says
    // so in its log rather than failing quietly.
    QObject::connect(&i18n, &gladocr::I18n::catalogMissing, &problemLog, [&problemLog]() {
        problemLog.report(gladocr::StatusMessage::literal(QStringLiteral("The Russian translation catalog is missing from the app: the interface stays in English.")), gladocr::ProblemLog::Warning);
    });

    i18n.applyInitial();

    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, []() { QCoreApplication::exit(-1); }, Qt::QueuedConnection);

    engine.load(QUrl(QStringLiteral("qrc:/qt/qml/GladOCR/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return -1;

    return app.exec();
}
