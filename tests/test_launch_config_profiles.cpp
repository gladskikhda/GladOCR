#include <QtTest>

#include "config/SettingsStore.h"
#include "core/ModelProfiles.h"
#include "gladllm/KnownModels.h"
#include "gladllm/LaunchProfileStore.h"
#include "gladllm/ServerCapabilities.h"
#include "gladllm/ServerLaunchConfig.h"
#include "runtime/ModelDescriptors.h"
#include "runtime/RuntimeSettingsAdapter.h"
#include "testsettings.h"

using namespace gladocr;
using gladllm::KnownModels;
using gladllm::LaunchProfileStore;
using gladllm::ServerCapabilities;
using gladllm::ServerLaunchConfig;

namespace {

ServerCapabilities modernCaps()
{
    ServerCapabilities caps;
    caps.versionText = QStringLiteral("b10594");
    caps.build = QStringLiteral("b10594");
    caps.supportsFlashAttn = true;
    caps.supportsFlashAttnValue = true;
    caps.supportsAlias = true;
    caps.supportsJinja = true;
    caps.supportsCacheTypeK = true;
    caps.supportsCacheTypeV = true;
    return caps;
}

}  // namespace

class TestLaunchConfigProfiles : public QObject
{
    Q_OBJECT

    TestSettingsIsolation m_settingsIsolation;

private slots:
    // The full managed-start compose — policy, platform profile and the model
    // profile's launch layer, read back through fromSettings. MinerU's reply is
    // unreadable without its layer (the layout markers and the OTSL cell tokens
    // are special vocabulary the server strips from the output by default), so
    // this is the chain a broken merge would silently truncate.
    void fromSettingsCarriesTheModelLaunchLayer()
    {
        SettingsStore settings;
        RuntimeSettingsAdapter runtimeSettings(settings);
        KnownModels models;
        models.set(modelDescriptorsFromProfiles(ModelProfiles::instance()));
        LaunchProfileStore launchProfiles(runtimeSettings, models);
        settings.setLayoutRequestProfileId(QStringLiteral("mineru"));

        const ServerLaunchConfig layout = ServerLaunchConfig::fromSettings(runtimeSettings, launchProfiles, QStringLiteral("layout"));
        const QStringList args = layout.toArguments(modernCaps());
        QVERIFY2(args.contains(QStringLiteral("--special")), qPrintable(args.join(QLatin1Char(' '))));

        settings.setModelRecipeId(QStringLiteral("mineru"));
        const ServerLaunchConfig blocks = ServerLaunchConfig::fromSettings(runtimeSettings, launchProfiles, QStringLiteral("blockRecognition"));
        const QStringList blockArgs = blocks.toArguments(modernCaps());
        QVERIFY2(blockArgs.contains(QStringLiteral("--special")), qPrintable(blockArgs.join(QLatin1Char(' '))));
    }
};

QTEST_MAIN(TestLaunchConfigProfiles)
#include "test_launch_config_profiles.moc"
