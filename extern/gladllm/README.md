# GladLLM

**GladLLM** is a shared C++/Qt 6 static library (`gladllm`, namespace `gladllm`,
include prefix `gladllm/`) for applications that manage a local `llama.cpp`
server and talk to local or OpenAI-compatible LLM endpoints. It covers four
responsibilities:

1. **Installing the runtime** — GitHub Releases catalog (stable/beta channels),
   platform/backend detection, resumable sha256-verified downloads, hardened
   ZIP/`.tar.gz` extraction, and transactional installs (`RuntimeInstaller`).
2. **Downloading and managing models** — Hugging Face tree API with commit-SHA
   pinning, multi-part GGUF and projector/draft support, preset catalogs,
   VRAM/RAM estimation, and a guarded on-disk registry (`ModelInstaller`,
   `ModelMemoryEstimator`).
3. **Launching and supervising the server** — argv-only `QProcess` launch,
   platform no-orphan guards, single-instance locking, health/alias polling,
   crash restart, and per-task model switching (`RuntimeController`,
   `LaunchProfileStore`, `ServerLaunchConfig`, `LlamaServerProcess`).
4. **Talking to the model** — thin JSON POST transport with bearer auth,
   timeouts, abort, size cap, and an in-memory request journal (`LlamaClient`,
   `ConnectionConfig`, `ChatExchange`, `RequestJournal`).

Prompts, reply parsers, request-parameter profiles, secrets storage, and QML
stay in the host application.

`gladllm` links **Qt6::Core, Qt6::Gui, Qt6::Network, Qt6::Concurrent, and
ZLIB::ZLIB** only — never `Qt6::Qml`, `Qt6::Quick`, or any host header. The
boundary is enforced by its include root (`extern/gladllm`).

## The three seams

The module knows nothing about the host application's settings format, task
vocabulary, or model catalog. A host connects to it through three seams plus
three small host hooks:

### 1. Settings — `gladllm::RuntimeSettings` (`gladllm/RuntimeSettings.h`)

An abstract `QObject` interface with one `changed()` signal. The host implements
it over its own settings store (e.g. `QSettings`) without changing any existing
settings keys:

- runtime and models directory paths (`runtimeRootDir()`, `runtimeModelsDir()`)
- server binary, installed build/tag, backend, release channel
- launch profile id, host, port, startup/connection/response timeouts, start/stop/restart flags, non-loopback permission
- per-task mode (`managedTasks()`, `isManagedTask(task)`), model/projector/draft paths, model id, external endpoint/model name
- per-model selected quantization (`selectedQuant`, `setSelectedQuant`), post-install activation (`activateRepository`), and `save()`

### 2. Models — `gladllm::ModelDescriptor` & `gladllm::KnownModels` (`gladllm/ModelDescriptor.h`, `gladllm/KnownModels.h`)

`ModelDescriptor` carries the install-and-launch half of a model profile:
`ModelFiles` (repo, revision, quantizations with sha256 and sizes, projector,
draft), `ModelMemoryCard`, `minBuild`, `license`, `runtimeNote`, `provenance`,
and per-task `ModelTaskBinding` (alias, launch parameters, default flag,
whole-page flag, and opaque `appFields` JSON preserved in `index.json`).

The host converts its own profiles into descriptors and loads them into a
`KnownModels` instance (`models.set(descriptors)`). There is no global model
singleton inside the module.

### 3. Tasks — `gladllm::TaskRegistry` (`gladllm/TaskRegistry.h`)

Tasks are opaque string ids registered by the host in display order:

```cpp
gladllm::TaskRegistry tasks;
tasks.registerTask(QStringLiteral("translate"), tr("Translation"));
tasks.setDefaultTask(QStringLiteral("translate"));
```

`registerTask(id, displayName, formerIds)` also accepts legacy task ids so
existing files on disk (for example `check` → `blockRecognition`) keep working.

### Host hooks

- **Secrets** (`gladllm/SecretProvider.h`):
  `using SecretProvider = std::function<SecretValue(SecretKind kind, const QString &task)>;`
  Called off the GUI thread for `SecretKind::ModelHubToken` (Hugging Face token)
  and `SecretKind::EndpointKey` (external API key). Distinguishes `Ok`,
  `NotFound`, `Refused`, `Unavailable`, and `Failed`.
- **Host identity** (`gladllm/HostInfo.h`):
  `gladllm::setApplicationName(name)` (used in user-facing messages such as the
  single-instance lock notice) and `gladllm::setManagedAlias(alias)` (fallback
  model alias for a managed server).
- **Task-worded messages** (`gladllm/RuntimeController.h`):
  `using TaskMessageHandler = std::function<QString(TaskMessage kind, const QString &task, const QString &detail)>;`
  Optional callback for `ModelNotSelected`, `ModelFileNotFound`, and
  `SwitchingToModel`. When unset (or returning empty), the module formats a
  generic message using the task's registered `displayName`.

## Key service constructors

```cpp
// Installed directories and .install.lock
gladllm::InstalledState(RuntimeSettings &settings, QObject *parent = nullptr);

// Launch parameter profiles (reads :/gladllm/serverLaunch.json by default)
gladllm::LaunchProfileStore(RuntimeSettings &settings,
                            const KnownModels &models,
                            const QString &builtInPath = QString(),
                            QObject *parent = nullptr);

// Launch argv builder
gladllm::ServerLaunchConfig::fromSettings(const RuntimeSettings &settings,
                                          const LaunchProfileStore &launchProfiles,
                                          const QString &task);

// Connection resolution and server lifecycle
gladllm::RuntimeController(RuntimeSettings &settings,
                           LaunchProfileStore &launchProfiles,
                           const TaskRegistry &tasks,
                           const KnownModels &models,
                           InstalledState *state = nullptr,
                           QObject *parent = nullptr);

// GitHub Releases runtime installer
gladllm::RuntimeInstaller(RuntimeSettings &settings,
                          InstalledState &state,
                          QObject *parent = nullptr,
                          const QString &catalogApiBase = QString());

// Model downloads, registry and per-task ModelQuantModel (quantModel(task))
gladllm::ModelInstaller(RuntimeSettings &settings,
                        RuntimeController &runtime,
                        InstalledState &state,
                        const TaskRegistry &tasks,
                        const KnownModels &models,
                        QObject *parent = nullptr);

// External/shared endpoint reachability probe
gladllm::ConnectionProbe(RuntimeSettings &settings, QObject *parent = nullptr);
```

## Wiring a host application

1. **Initialize module resources and host identity** early in `main()` (before
   any `LaunchProfileStore` or translator load, so the linker retains the static
   library's embedded resources):
   ```cpp
   gladllmInitResources();
   gladllm::setApplicationName(QStringLiteral("MyApp"));
   gladllm::setManagedAlias(QStringLiteral("myapp-local"));
   ```
   When loading translations, install `:/gladllm/i18n/gladllm_ru.qm` (when
   Russian is active) alongside the host's own `.qm` catalog.
2. **Create the settings adapter** implementing `gladllm::RuntimeSettings` over
   the host's settings store.
3. **Register tasks and model descriptors** in `gladllm::TaskRegistry` (with
   `setDefaultTask(...)`) and `gladllm::KnownModels`.
4. **Create the module services** in order: `InstalledState`,
   `LaunchProfileStore`, `RuntimeController`, `RuntimeInstaller`,
   `ModelInstaller` (plus `ConnectionProbe`, `HardwareInfo`, and
   `SingleInstanceGuard` if used).
5. **Attach host callbacks and expose to UI**:
   - Call `setSecretProvider(...)` on `RuntimeController`, `ModelInstaller`, and
     `ConnectionProbe`; call `setTaskMessageHandler(...)` on `RuntimeController`
     if custom per-task phrasing is needed.
   - Connect `aboutToQuit` to `SingleInstanceGuard::release`,
     `RuntimeController::shutdownSync`, `RuntimeInstaller::shutdown`, and
     `ModelInstaller::shutdown`.
   - If the host uses QML, register the controller instances as QML singletons
     by hand (`qmlRegisterSingletonInstance`) and call `retranslate()` on
     language changes.

## Host CMake requirements

Add the module from the host's top-level `CMakeLists.txt`:

```cmake
add_subdirectory(extern/gladllm)
target_link_libraries(my_app PRIVATE gladllm)
```

When included via `add_subdirectory`, `gladllm` inherits the C++20 standard,
warning flags, Qt 6.10 (including `Qt6::LinguistTools`, required by
`qt_add_lrelease`), and ZLIB from the host.

- **`GLADLLM_BUILD_TESTS` (default `ON`)**: if left `ON`, the host **must**
  have already found `Qt6::Test` and `Qt6::Qml` (`find_package(Qt6 6.10 REQUIRED
  COMPONENTS ... Test Qml)`) and called `enable_testing()` **before**
  `add_subdirectory(extern/gladllm)`. Pass `-DGLADLLM_BUILD_TESTS=OFF` if the
  host does not want the module's tests registered in its CTest tree.
- The library exports its include directory with
  `$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>` and
  `$<INSTALL_INTERFACE:include>`.

## Standalone build & tests

`gladllm` configures, builds, and runs its 32 unit tests on its own, without any
host sources:

### macOS / Linux

```sh
cmake -S extern/gladllm -B build/gladllm \
  -DCMAKE_PREFIX_PATH=/path/to/Qt/6.10.3/<platform>
cmake --build build/gladllm -j
ctest --test-dir build/gladllm --output-on-failure
```

### Windows (MSVC 2022 x64 + vcpkg)

Run inside an MSVC 2022 x64 Developer Command Prompt (or through
`scripts\msvcenv.cmd` in the GladOCR repository):

```bat
cmake -S extern/gladllm -B build/gladllm -G Ninja ^
  -DCMAKE_PREFIX_PATH=C:/Qt/6.10.3/msvc2022_64 ^
  -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build/gladllm -j
set PATH=C:\Qt\6.10.3\msvc2022_64\bin;%PATH%
ctest --test-dir build/gladllm --output-on-failure
```

## Versioning and how a fix travels

- Releases are tagged `vX.Y.Z`.
- Each consuming application pins a tag and bumps its pointer deliberately.
- **A fix lands in `gladllm` first, then each app bumps** — the pointer bump is
  the proof that the fix arrived. Never copy or patch runtime code inside a host
  app.
- An API change is a new minor or major tag, never a silent edit of an existing
  tag. While the module is young, an app may track a branch between releases.
