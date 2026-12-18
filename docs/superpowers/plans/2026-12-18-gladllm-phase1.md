# GladLLM, phase 1: decouple the runtime layer inside GladOCR Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The managed-runtime code of GladOCR becomes the self-contained static library `gladllm` under `extern/gladllm/`: it builds and passes its tests alone, knows no task, no settings key and no OCR, and GladOCR runs on it with the same behavior, the same settings keys, the same files on disk and the same QML names.

**Architecture:** The task-free code moves first, in five clusters. Then the three seams become interfaces the host fills: `RuntimeSettings` (GladOCR implements it over `SettingsStore`), model descriptors held by `KnownModels` (GladOCR builds them from `ModelProfiles::Profile`), and a `TaskRegistry` the host fills with its tasks. Secrets, the application name and the twelve task-worded messages arrive through callbacks. The tests of module classes follow them into `extern/gladllm/tests/`, against a fake of the settings interface.

**Tech Stack:** Qt 6.10 (Core, Gui, Network, Concurrent, Test, LinguistTools), C++20, CMake ≥ 3.21, zlib, ctest.

**Spec:** `docs/superpowers/specs/2026-12-18-shared-runtime-module-design.md` (Russian mirror: `…-design.ru.md`). This plan implements sections 6, 7, 10, 11 and 12 of the spec. Phase 2 (section 8) is a separate plan, written after the author verifies the exit criteria on macOS.

## Global Constraints

- The stack does not change: Qt 6.10, C++20, CMake, zlib. GladOCR stays on the `dev-win` tree `build/win-msvc2022`.
- **The module** is the static library `gladllm` in `extern/gladllm/`. Its sources and headers live under `extern/gladllm/gladllm/`, its include root is `extern/gladllm` (the include prefix is `gladllm/`), its namespace is `gladllm`. It links **Qt Core, Gui, Network, Concurrent and zlib only** — never Qt Qml, Qt Quick, or a GladOCR target.
- **The boundary is enforced by the include root.** No file under `extern/gladllm/` includes a GladOCR header from outside it.
- **Outside the module a moved type is spelled `gladllm::Name`.** Where old code used the bare name, add a file-local `using gladllm::Name;`. No `using namespace`, no forwarding headers that keep an old include path alive.
- **Nothing new borrows the name of a known application** (no "llama", "ggml", "Ollama"). The existing names `LlamaClient`, `LlamaServerProcess` and `mock_llama_server` stay.
- **No settings key and no file under the app's data folder changes** (spec 6.8). No QML name changes except the two exceptions of spec 6.7: the four list properties of `ModelInstaller` become `quantModel(task)`, and `AppBusyState::Recognizing` and `canRecognize()` are dropped.
- **GladOCR's twelve task-worded messages stay byte-identical**, in English and in Russian.
- **No test is dropped or weakened.** A test function that exercises only module classes ends in `extern/gladllm/tests/` against the fake settings; one that exercises an app-side class stays in `tests/`.
- Comments only where the code cannot be understood from the names (AGENTS.md rule 7). No commented-out code.
- Secrets never go into `QSettings` and never reach a log (AGENTS.md rule 8).
- The docs are bilingual (`*.ru.md`); every decision is an ADR in `docs/07-glossary.md` and its mirror.
- The branch is `feature/gladllm-phase1`, cut from `main`. Every commit goes there. One commit per task.
- **Phase 2 is not in this plan.**

### The baseline, before any change

At commit `3cfd2e7b`, on the Windows machine this plan was written on, 89 tests run and **81 pass**. Eight fail before anyone touches anything, and none of them is about the runtime layer:

| Test | Why it fails here |
| --- | --- |
| `test_editor_page`, `test_editor_pull`, `test_editor_qml`, `test_preview_page`, `test_export_renderer` | Qt WebEngine: `ASSERT: "gpuInfo.IsInitialized()"` — the session has no GPU for it |
| `test_det_parser` | `otslTableGridIsClamped`: a Debug-build timing assertion (`gfmMs < 5000`) |
| `test_task_models_table_qml` | three slots about widths (22 of 25 slots pass) |
| `test_settings_nav_qml` | `testdata ../../resources/icons/ui/monitor.svg could not be located` |

**Green means:** every other test passes, every module test passes, and these eight fail in exactly the same way. A ninth failure is this plan's doing. Do not fix the eight here.

### How to build and test (Windows, MSVC 2022 x64)

`cmake`, `ninja` and `cl` are not on `PATH` outside a Developer Command Prompt. Task 1 adds `scripts\msvcenv.cmd`, which loads that environment and runs what it is given. From the repository root, from any shell:

```bat
scripts\msvcenv.cmd cmake --preset dev-win
scripts\msvcenv.cmd cmake --build --preset dev-win
scripts\msvcenv.cmd ctest --test-dir build/win-msvc2022 -j 8 --output-on-failure
```

Under Git Bash the same commands are spelled `cmd.exe //c 'scripts\msvcenv.cmd cmake --build --preset dev-win'`. The wrapper passes its arguments to `cmd`, so **no `|` and no `>` in them**: run one test at a time by name.

Short names used below:

| Name | Command |
| --- | --- |
| **CONF** | `scripts\msvcenv.cmd cmake --preset dev-win` — after every change to a `CMakeLists.txt` |
| **BUILD** | `scripts\msvcenv.cmd cmake --build --preset dev-win` |
| **TEST** | `scripts\msvcenv.cmd ctest --test-dir build/win-msvc2022 -j 8 --output-on-failure` |
| **ONE** `t` | BUILD `--target t`, then `scripts\msvcenv.cmd ctest --test-dir build/win-msvc2022 --output-on-failure -R t` |
| **MODCONF** | `scripts\msvcenv.cmd cmake -S extern/gladllm -B build/gladllm -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=C:/Qt/6.10.3/msvc2022_64 -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake` |
| **MODTEST** | `scripts\msvcenv.cmd cmake --build build/gladllm -j 8` then `scripts\msvcenv.cmd ctest --test-dir build/gladllm -j 8 --output-on-failure` — expected: `100% tests passed` |

The module's tests are registered in the GladOCR build too (the module is added with its tests on), so **TEST** runs everything.

**The move pattern.** Every task that moves files follows these five steps; the tasks below list only what is special:

1. `git mv` each file to `extern/gladllm/gladllm/` (a test: `extern/gladllm/tests/`).
2. In each moved file replace `namespace gladocr {` and `}  // namespace gladocr` by `gladllm`; rewrite its includes of already-moved headers to `gladllm/…`; from Task 4 on, a literal application name in a message becomes `applicationName()`.
3. Rewrite every include of the moved headers across `src/`, `tests/` and the moved tests (`grep -rn` the old spelling), and fix the references the compiler reports by the spelling rule above.
4. Move the source lists: out of `src/CMakeLists.txt` (`gladocr_core`, `gladocr_config`, `gladocr_models`, `gladocr_runtime`), into `extern/gladllm/CMakeLists.txt`; the moved test declarations out of `tests/CMakeLists.txt` into `extern/gladllm/tests/CMakeLists.txt`.
5. **CONF**, **BUILD**, **TEST** — green by the baseline rule.

**A test file that splits** (Tasks 14–16): the slots that move join a module test named for the subject — the old name when the whole behavior goes; the slots that stay in `tests/` keep, or take, a name that says what they assert. Two targets in one build never share a name.

## Review Focus

Five conditions the spec implies but no moved test exercises. Each has the test that pins it, in the task that owns the code.

1. **An `index.json` a user already has** (written by today's GladOCR, `parser` at the top level of an entry) must load with `parser` intact and keep being written that way — Task 9, `anEntryKeepsTheFieldsItDoesNotKnow`.
2. **The linker drops the resources of a static library** — then the packaged app has no launch profiles and the runtime's messages are English — Task 13, `theLaunchProfilesAndTheCatalogAreLinkedIn`.
3. **The secret store refuses the key** — the request must not go out without it (ADR 233) — Task 11, `aRefusedKeyStopsTheRequest`.
4. **A task id nobody registered** (a stale QML caller) must be refused, not silently turned into the default task — Task 11, `anUnregisteredTaskIsRefused`; Task 12, `quantModelOfAnUnknownTaskIsNull`.
5. **A setting changes after a connection was resolved** — an external endpoint is edited — the next resolve must go to the new address, not serve the stale connection — Task 14, `aSettingsChangeInvalidatesTheResolvedConnection`.

## The file map

| File | What it is after this plan |
| --- | --- |
| `scripts/msvcenv.cmd` | the MSVC environment and one command, for agents without a Developer Prompt |
| `extern/gladllm/CMakeLists.txt` | the `gladllm` target, its platform sources, its resources, its catalog |
| `extern/gladllm/tests/CMakeLists.txt` | the module's tests, `mock_llama_server`, the test defaults (timeouts, offscreen) |
| `extern/gladllm/tests/FakeRuntimeSettings.h` | the fake of the settings interface: data members, setters, `touch()` |
| `extern/gladllm/gladllm/RuntimeSettings.h` | seam 1: the abstract interface (Task 6) |
| `extern/gladllm/gladllm/ModelDescriptor.h`, `KnownModels.h/.cpp` | seam 2: the descriptor and the holder (Task 7) |
| `extern/gladllm/gladllm/TaskRegistry.h/.cpp` | seam 3: the host's tasks (Task 9) |
| `extern/gladllm/gladllm/HostInfo.h/.cpp`, `SecretProvider.h` | the application name, the alias fallback; the key-provider callback |
| `extern/gladllm/gladllm/ModuleResources.h/.cpp` | `gladllmInitResources()`: pulls the module's resources into a static build |
| `extern/gladllm/resources/serverLaunch.json`, `extern/gladllm/i18n/gladllm_ru.ts` | the module's resource and its Russian catalog |
| `extern/gladllm/README.md` | what the module is, the seams, how a host wires it up |
| `src/runtime/RuntimeSettingsAdapter.h/.cpp` | GladOCR's implementation of `RuntimeSettings` over `SettingsStore` |
| `src/runtime/ModelDescriptors.h/.cpp` | `modelDescriptorsFromProfiles`: the bridge from `ModelProfiles::Profile` |
| `src/runtime/RuntimeHost.h/.cpp` | what GladOCR tells the module: its tasks, the twelve messages, its keys |
| `src/runtime/SelfTestController.*`, `RuntimeLog.*`, `LogDocumentSync.*` | stay — the app's side of the runtime |
| `src/main.cpp`, `src/CMakeLists.txt`, `CMakeLists.txt` | the wiring; `add_subdirectory(extern/gladllm)` before `src` |
| `scripts/check.sh` | formats `extern/`, refuses a GladOCR include inside the module |
| `src/qml/RoleProfiles.qml` | four lines: `ModelInstaller.quantModel("…")` |

---

### Task 1: Skeleton — the wrapper, the target, the first cluster

**Files:**
- Create: `scripts/msvcenv.cmd`, `extern/gladllm/CMakeLists.txt`, `extern/gladllm/tests/CMakeLists.txt`, `extern/gladllm/README.md` (one paragraph until Task 17)
- Move: `src/runtime/{ArchiveExtractor,ZipWriter,FileDigest,StagedInstall,InstallLockGuard}.{h,cpp}`, `src/runtime/{ConnectionMode,RuntimeState}.h`, `src/core/{ByteSize.h,ByteSize.cpp}` → `extern/gladllm/gladllm/`
- Move: `tests/test_archive_extractor.cpp`, `tests/test_staged_install.cpp` → `extern/gladllm/tests/`
- Modify: `CMakeLists.txt` (root), `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `scripts/check.sh`, `src/app/ProjectStore.cpp`, `tests/test_app_import.cpp`, `tests/test_project_store.cpp`, `src/config/SettingsStore.h`

**Interfaces:**
- Produces: the CMake target `gladllm` (STATIC, `PUBLIC` include dir `${CMAKE_CURRENT_SOURCE_DIR}`, `PUBLIC` links `Qt6::Core Qt6::Gui Qt6::Network Qt6::Concurrent ZLIB::ZLIB`); the option `GLADLLM_BUILD_TESTS` (default `ON`; GladOCR passes `${GLADOCR_BUILD_TESTS}`); the CMake helper `gladllm_add_test(NAME <name> SOURCES <file> [LIBS …])` in `extern/gladllm/tests/CMakeLists.txt`; the test target `mock_llama_server` arrives in Task 3.

- [ ] **Step 1: Add `scripts/msvcenv.cmd`**

```bat
@echo off
rem The MSVC 2022 x64 environment and one command in it: the build tools of
rem the dev-win preset are not on PATH outside a Developer Command Prompt.
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "GLADLLM_VS=%%i"
call "%GLADLLM_VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if errorlevel 1 exit /b 1
set "PATH=C:\Qt\6.10.3\msvc2022_64\bin;%GLADLLM_VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%GLADLLM_VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
%*
```

Run `scripts\msvcenv.cmd cmake --version`. Expected: `cmake version 3.31.6-msvc6`.

- [ ] **Step 2: Create `extern/gladllm/CMakeLists.txt`**

`cmake_minimum_required(VERSION 3.21)`; standalone it is a project (`project(GladLLM LANGUAGES CXX)`, `qt_standard_project_setup(REQUIRES 6.10)`, `find_package(Qt6 … Core Gui Network Concurrent)`, `find_package(ZLIB REQUIRED)`); under GladOCR those are already done and must not repeat — guard them with `if(NOT TARGET gladocr_core)`. Set the warnings and the C++ standard exactly as the root `CMakeLists.txt` does. Exes go to `CMAKE_RUNTIME_OUTPUT_DIRECTORY`; standalone it is `${CMAKE_BINARY_DIR}/bin`. Add `tests/` when `GLADLLM_BUILD_TESTS`, with `enable_testing()` only when standalone.

- [ ] **Step 3: Create `extern/gladllm/tests/CMakeLists.txt`**

`gladllm_add_test` builds `qt_add_executable`, links `Qt6::Test` and `gladllm`, calls `add_test`. At the end apply the directory-wide defaults the way `tests/CMakeLists.txt` does (`TIMEOUT 300`, `QT_QPA_PLATFORM=offscreen`). On Windows copy the zlib runtime DLL beside the exes after each test links (the same lookup `src/CMakeLists.txt` uses for `gladocr`).

- [ ] **Step 4: Wire GladOCR**

Root `CMakeLists.txt`: `set(GLADLLM_BUILD_TESTS "${GLADOCR_BUILD_TESTS}")` and `add_subdirectory(extern/gladllm)` before `add_subdirectory(src)`. `src/CMakeLists.txt`: `gladocr_core` links `gladllm` PUBLIC; `gladocr_runtime` links `gladocr_core` (it reaches `gladllm` through it). `scripts/check.sh`: the clang-format `find` also takes `"$ROOT/extern"`.

- [ ] **Step 5: Move the cluster** by the move pattern. The include pairs: `runtime/ConnectionMode.h` → `gladllm/ConnectionMode.h` (its one outside user is `src/config/SettingsStore.h`), `runtime/RuntimeState.h`, `runtime/ArchiveExtractor.h`, `runtime/ZipWriter.h` (`src/app/ProjectStore.cpp`), `core/ByteSize.h` → `gladllm/ByteSize.h`, and `runtime/{FileDigest,StagedInstall,InstallLockGuard}.h`.

- [ ] **Step 6: Verify** — **CONF**, **BUILD**, **TEST** (green by the baseline rule: 89 tests, the eight known failures). Then **MODCONF**, **MODTEST**: expected `100% tests passed, 0 tests failed out of 2`. If the standalone configure cannot find zlib, add `extern/gladllm/vcpkg.json` with the same `zlib` feature and baseline as the root manifest.

- [ ] **Step 7: Commit** — `refactor: the gladllm module skeleton and the archive cluster`

### Task 2: The network cluster

**Files:**
- Move: `src/runtime/{HttpClient,DownloadTask,DownloadManager,DownloadGroup}.{h,cpp}` → `extern/gladllm/gladllm/`
- Move: `tests/test_http_client.cpp`, `tests/test_download_manager.cpp` → `extern/gladllm/tests/`

**Interfaces:**
- Produces: `gladllm::HttpClient`, `gladllm::DownloadTask` (`Request`, `State`, `start`, `cancel`, `abortDownload`, `setFreeBytesQuery`, `setRetryDelaysMs`, `setAllowLoopbackHttp`), `gladllm::DownloadManager`, `gladllm::DownloadGroup`, `gladllm::sanitizeFileName` — signatures unchanged.

- [ ] **Step 1: Make the redirect test able to fail.** In `TwoHopServer` (`extern/gladllm/tests/test_http_client.cpp`, after the move) keep the bytes the first `readAll()` took in a `QByteArray m_request` member and test `m_request` for `Authorization`, instead of calling `readAll()` a second time on an empty buffer.

- [ ] **Step 2: Prove it fails for the wrong reason.** Comment out, for one run, the line in `HttpClient::get` that clears `options.authorization` when `redirect.crossHost`. **ONE** `test_http_client`: expected FAIL at `QVERIFY2(!server.sawAuthorization, …)`. Restore the line. Expected: PASS.

- [ ] **Step 3: Move the cluster** by the move pattern; **CONF**, **BUILD**, **TEST** green; **MODTEST** `100% tests passed, 0 tests failed out of 4`.

- [ ] **Step 4: Commit** — `refactor: the downloads and the http client move to gladllm`

### Task 3: The transport cluster and the mock server

**Files:**
- Move: `src/core/ConnectionConfig.h`, `src/core/{RequestJournal,LlamaClient}.{h,cpp}`, `src/models/ChatExchange.h` → `extern/gladllm/gladllm/`
- Move: `tests/test_llama_server` is not a test: move `tests/mock_llama_server.cpp` → `extern/gladllm/tests/`; declare `mock_llama_server` in `extern/gladllm/tests/CMakeLists.txt` (links `Qt6::Core Qt6::Network`, not registered with `add_test`)
- Move: `tests/test_llama_client.cpp` → `extern/gladllm/tests/`

**Interfaces:**
- Produces: `gladllm::ConnectionConfig`, `gladllm::HttpResponse`, `gladllm::LlamaClient`, `gladllm::RequestJournal`, `gladllm::runChatExchange` — signatures unchanged. The mock server's environment knobs are renamed `GLADOCR_MOCK_*` → `GLADLLM_MOCK_*`; module tests define `GLADLLM_MOCK_SERVER="$<TARGET_FILE:mock_llama_server>"`, GladOCR's tests keep their `GLADOCR_MOCK_SERVER`.

- [ ] **Step 1: Move the mock server** and rename its knobs in the mock and in every setter (`grep -rn GLADOCR_MOCK_ tests/ src/`).

- [ ] **Step 2: Move the cluster** by the move pattern. Outside users: `src/models/{OcrModel,DecisionModel,VisionChatModel}.{h,cpp}`, `src/models/{BlockRecognitionModel,FixModel,LayoutModel}.cpp`, `tests/test_external_runtime.cpp`. `src/CMakeLists.txt`: `gladocr_core` and `gladocr_models` reach `gladllm` through `gladocr_core`.

- [ ] **Step 3: Verify** — **CONF**, **BUILD**, **TEST** green; **MODTEST** `out of 5`.

- [ ] **Step 4: Commit** — `refactor: the request transport and the mock server move to gladllm`

### Task 4: The server process cluster and `HostInfo`

**Files:**
- Move: `src/runtime/{ProcessGuard.h,ProcessGuard_win.cpp,ProcessGuard_mac.cpp,ProcessGuard_linux.cpp,ServerOwner,SingleInstanceGuard,ServerCapabilities,RuntimeLocator,LlamaServerProcess}.{h,cpp}` (the three `ProcessGuard_*.cpp` have no header of their own) → `extern/gladllm/gladllm/`
- Move: `src/core/{LaunchProfile.h,LaunchProfile.cpp}` → `extern/gladllm/gladllm/`
- Move: `tests/test_capabilities.cpp`, `tests/test_runtime_locator.cpp`, `tests/test_server_process.cpp` → `extern/gladllm/tests/`
- Create: `extern/gladllm/gladllm/HostInfo.{h,cpp}`, `extern/gladllm/tests/test_host_info.cpp`
- Modify: `src/core/ModelProfiles.h`, `src/core/ModelProfiles.cpp`, `src/main.cpp`, `extern/gladllm/CMakeLists.txt`

**Interfaces:**
- Produces: `namespace gladllm { void setApplicationName(const QString &name); QString applicationName(); void setManagedAlias(const QString &alias); QString managedAlias(); }` — both default to empty; the managed alias falls back to `QStringLiteral("local")` when empty.
- `SingleInstanceGuard::tryAcquire` words its message `tr("Another %1 instance is already running; local server operations are disabled.").arg(applicationName())`. Its Russian entry becomes the same sentence with `%1`.
- The module CMake takes the platform sources and the macOS Metal framework link that `src/CMakeLists.txt` had.

- [ ] **Step 1: Write the failing test** in `extern/gladllm/tests/test_host_info.cpp`

```cpp
void applicationNameReachesTheLockMessage()
{
    gladllm::setApplicationName(QStringLiteral("GladOCR"));
    QTemporaryDir dir;
    QLockFile holder(dir.filePath("instance.lock"));
    QVERIFY(holder.tryLock(0));
    gladllm::SingleInstanceGuard second(dir.filePath("instance.lock"));
    QString error;
    QVERIFY(!second.tryAcquire(error));
    QVERIFY2(error.contains(QStringLiteral("GladOCR")), qPrintable(error));
}
```

- [ ] **Step 2: ONE `test_host_info`** — expected: fails to link, `setApplicationName` and `applicationName` undefined.

- [ ] **Step 3: Implement `HostInfo`**, replace the literal in `SingleInstanceGuard.cpp` and the other `GladOCR` literals of moved files by `applicationName()` (`grep -rn GladOCR extern/gladllm/gladllm` is empty afterwards — the ones in files still in `src/runtime/` wait for their tasks). **ONE `test_host_info`**: PASS.

- [ ] **Step 4: `src/main.cpp`:** after `setApplicationName`, `gladllm::setApplicationName(QStringLiteral("GladOCR"));`.

- [ ] **Step 5: Move the cluster** by the move pattern. `LaunchProfile::kBuiltInPath` still reads `:/profiles/serverLaunch.json` until Task 13. Outside users of `LaunchProfile.h`: `src/core/ModelProfiles.{h,cpp}`, `tests/test_launch_profile.cpp`, `tests/test_server_process.cpp` (moved). **CONF**, **BUILD**, **TEST** green; **MODTEST** `out of 9`.

- [ ] **Step 6: Commit** — `refactor: the server process and the launch parameter model move to gladllm`

### Task 5: The runtime install cluster

**Files:**
- Move: `src/config/{RuntimePaths.h,RuntimePaths.cpp}`, `src/runtime/{ReleaseAsset.h,ReleaseCatalog,HardwareInfo,InstallTransaction}.{h,cpp}`, `src/runtime/HardwareInfo_{win.cpp,mac.mm,linux.cpp}` → `extern/gladllm/gladllm/`
- Move: `tests/test_release_catalog.cpp`, `tests/test_hardware_info.cpp` → `extern/gladllm/tests/`
- Modify: `src/runtime/InstalledState.cpp`, `src/runtime/RuntimeController.cpp`, `src/runtime/LaunchProfileStore.cpp`, `src/config/RequestProfileStore.cpp`, `src/app/VerificationPromptStore.cpp`, `src/main.cpp`, `tests/{test_ensure_connection,test_launch_profile,test_install_transaction,test_install_lock,test_launch_config}.cpp`

**Interfaces:**
- `RuntimePaths` loses `static RuntimePaths fromSettings(const SettingsStore &)`. Its callers write `gladllm::RuntimePaths(settings.runtimeRootDir(), settings.runtimeModelsDir())` until Task 6 gives them the interface.
- Produces: `gladllm::RuntimePaths`, `gladllm::PlatformInfo`, `gladllm::ReleaseCatalog`, `gladllm::HardwareReport`, `gladllm::InstallTransaction` — everything else unchanged.

- [ ] **Step 1: Remove `RuntimePaths::fromSettings`** and rewrite its callers by the line above (no behavior change).

- [ ] **Step 2: Move the cluster** by the move pattern; the hardware platform sources move to the module CMake. `grep -rn 'config/' extern/gladllm/gladllm` is empty afterwards. **CONF**, **BUILD**, **TEST** green; **MODTEST** `out of 11`.

- [ ] **Step 3: Commit** — `refactor: the runtime paths, the release catalog and the install transaction move to gladllm`

### Task 6: Seam 1 — the settings interface, its fake, GladOCR's adapter

**Files:**
- Create: `extern/gladllm/gladllm/RuntimeSettings.h`, `extern/gladllm/tests/FakeRuntimeSettings.h`, `extern/gladllm/tests/test_fake_settings.cpp`
- Create: `src/runtime/RuntimeSettingsAdapter.h`, `src/runtime/RuntimeSettingsAdapter.cpp`, `tests/test_runtime_settings_adapter.cpp`
- Modify: `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `src/main.cpp`

**Interfaces:**
- Produces: `class gladllm::RuntimeSettings : public QObject` with signal `void changed()` and pure virtuals, grouped as today's `SettingsStore` members:
  - paths: `QString runtimeRootDir() const`, `QString runtimeModelsDir() const`
  - build: `serverPath()/setServerPath(const QString &)`, `runtimeBackend()/setRuntimeBackend(const QString &)`, `installedBuild()/setInstalledBuild(const QString &)`, `runtimeChannel()/setRuntimeChannel(const QString &)`, `installedTag()/setInstalledTag(const QString &)`
  - launch: `launchProfileId()/setLaunchProfileId(const QString &)`, `launchHost() const`, `int launchPort() const`, `int startupTimeoutMs() const`, `autoStart()`, `startOnDemand()`, `stopOnExit()`, `autoRestart()`, `allowNonLoopback()` — all `bool … () const`
  - timeouts: `int connectionTimeoutMs() const`, `int responseTimeoutMs() const`
  - tasks: `QStringList managedTasks() const`, `bool isManagedTask(const QString &) const`, `modelIdForTask(const QString &) const`, `modelNameForTask(…)`, `baseUrlForTask(…)`, `modelPathForTask(…)`, `setModelPathForTask(const QString &task, const QString &path)`, `projectorPathForTask(…)`, `setProjectorPathForTask(…)`, `draftPathForTask(…)`, `setDraftPathForTask(…)` — `QString` getters
  - models: `selectedQuant(const QString &modelId) const`, `setSelectedQuant(const QString &modelId, const QString &quantId)`, `activateRepository(const QString &repo, const QString &task)`, `save()`
- Produces: `class FakeRuntimeSettings : public gladllm::RuntimeSettings` — every getter reads a public data member named after it (`fake.launchPort`, `fake.autoStart`, `fake.managedTasks`…); a getter with a task or model argument reads a `QHash<QString, QString>` of that name (`fake.modelPathForTask`, `fake.baseUrlForTask`, `fake.selectedQuant`…), an absent key answering `QString()`; the interface's setters store into them; `activateRepository` records `activatedRepository[task] = repo` and `save()` counts in `int saveCount`; `bool isManagedTask` is `managedTasks.contains(id)`; `void touch()` emits `changed()`.
- Produces: `class gladocr::RuntimeSettingsAdapter : public gladllm::RuntimeSettings` with `explicit RuntimeSettingsAdapter(SettingsStore &settings, QObject *parent = nullptr)`, member for member: `managedTasks()` is `managedRoles()`, `modelIdForTask(t)` is `requestProfileIdForRole(t)`, `projectorPathForTask` is `launchMmprojPathForRole`, `baseUrlForTask` is `effectiveBaseUrlForRole`, `activateRepository` is `selectModelProfile`, `save` is `forceSave`. It forwards every `*Changed` signal of `SettingsStore` to `changed()` — the loop that `RuntimeController.cpp` uses today (`connectEveryChangeSignal`, lines 106–134) moves into it.

- [ ] **Step 1: Write the failing tests.** Module, `test_fake_settings.cpp`:

```cpp
void aSetterIsWhatTheGetterAnswers()
{
    FakeRuntimeSettings fake;
    fake.setServerPath(QStringLiteral("/srv/server"));
    QCOMPARE(fake.serverPath(), QStringLiteral("/srv/server"));
    QVERIFY(!fake.isManagedTask(QStringLiteral("translate")));
    fake.managedTasks = {QStringLiteral("translate")};
    QVERIFY(fake.isManagedTask(QStringLiteral("translate")));
    QSignalSpy spy(&fake, &gladllm::RuntimeSettings::changed);
    fake.touch();
    QCOMPARE(spy.count(), 1);
}
```

GladOCR, `tests/test_runtime_settings_adapter.cpp` — the class declares `TestSettingsIsolation m_settingsIsolation;` as its first member:

```cpp
void settersWriteTheStoreReadersReadIt()
{
    gladocr::SettingsStore settings;
    gladocr::RuntimeSettingsAdapter adapter(settings);
    adapter.setServerPath(QStringLiteral("C:/r/server.exe"));
    QCOMPARE(settings.serverPath(), QStringLiteral("C:/r/server.exe"));
    adapter.setInstalledBuild(QStringLiteral("b1234"));
    QCOMPARE(settings.installedBuild(), QStringLiteral("b1234"));
    adapter.setRuntimeChannel(QStringLiteral("beta"));
    QCOMPARE(settings.runtimeChannel(), QStringLiteral("beta"));
    adapter.setModelPathForTask(QStringLiteral("decision"), QStringLiteral("C:/m.gguf"));
    QCOMPARE(settings.decisionLaunchModelPath(), QStringLiteral("C:/m.gguf"));
    adapter.setProjectorPathForTask(QStringLiteral("layout"), QStringLiteral("C:/p.gguf"));
    QCOMPARE(settings.layoutLaunchMmprojPath(), QStringLiteral("C:/p.gguf"));
    settings.setAutoStart(true);
    QVERIFY(adapter.autoStart());
    settings.setRuntimeModeForRole(QStringLiteral("decision"), QStringLiteral("managed"));
    QCOMPARE(adapter.managedTasks(), settings.managedRoles());
    QCOMPARE(adapter.modelIdForTask(QStringLiteral("fix")), settings.requestProfileIdForRole(QStringLiteral("fix")));
}
```

plus two more slots: `aStoreChangeAnnouncesChanged` (`QSignalSpy` on `RuntimeSettings::changed`; `settings.setServerPath(…)` → `count() >= 1`) and `activationSelectsTheProfile` (`adapter.activateRepository(QStringLiteral("gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF"), QStringLiteral("decision"))` → `settings.decisionRequestProfileId() == QStringLiteral("mineru")`; the test target gets `gladocr_add_profile_resources`).

- [ ] **Step 2: ONE `test_runtime_settings_adapter`, ONE `test_fake_settings`** — expected: fail to compile, the types do not exist.

- [ ] **Step 3: Implement** the interface, the fake and the adapter. **ONE** both: PASS.

- [ ] **Step 4:** `src/main.cpp` constructs the adapter after the store; nothing uses it yet. **BUILD**, **TEST** green.

- [ ] **Step 5: Commit** — `feat: the settings interface of gladllm and GladOCR's adapter`

### Task 7: Seam 2 — the model descriptor, `KnownModels`, GladOCR's bridge

**Files:**
- Create: `extern/gladllm/gladllm/ModelDescriptor.h`, `extern/gladllm/gladllm/KnownModels.{h,cpp}`, `extern/gladllm/tests/test_known_models.cpp`
- Create: `src/runtime/ModelDescriptors.h`, `src/runtime/ModelDescriptors.cpp`, `tests/test_model_descriptors.cpp`
- Modify: `src/CMakeLists.txt`, `tests/CMakeLists.txt`

**Interfaces:**
- Produces (`extern/gladllm/gladllm/ModelDescriptor.h`): `ModelQuantization` (= today's `ModelProfiles::Quant`), `ModelModule` (= `Module`), `ModelFiles` (= `Files`, with `projector` for `mmproj` and `draft` for `mtp`), `ModelMemoryCard` (= `ModelProfiles::Memory`, `valid` included), and

```cpp
struct ModelTaskBinding {
    QString alias;
    QList<LaunchParameter> launch;
    bool isDefault = false;     // the task's recommended model (ADR 169)
    bool wholePage = false;     // the task sends a whole page: the image budget is the model's maximum
    QJsonObject appFields;      // the host's own data; carried into the registry entry
};

struct ModelDescriptor {
    QString id, title, minBuild, license, runtimeNote, provenance;
    bool externalOnly = false;
    ModelFiles files;
    ModelMemoryCard memory;
    QHash<QString, ModelTaskBinding> tasks;
};
```

- Produces (`KnownModels.h`): `class KnownModels { void set(const QList<ModelDescriptor> &models); const ModelDescriptor *find(const QString &id) const; QString idForRepo(const QString &repo) const; QString quantIdForFile(const QString &repo, const QString &fileName) const; QString defaultIdForTask(const QString &task) const; QList<const ModelDescriptor *> forTask(const QString &task) const; const ModelTaskBinding *binding(const QString &modelId, const QString &task) const; int visionTokensFor(const ModelDescriptor &model, const QString &task) const; }`. The logic is today's `ModelProfiles::{idForRepo,quantIdForFile,defaultIdForRole,forRole,launchFor}` and `visionTokensFor`, where `role == "layout" || role == "all"` becomes `binding->wholePage`.
- Produces (`src/runtime/ModelDescriptors.h`): `QList<gladllm::ModelDescriptor> gladocr::modelDescriptorsFromProfiles(const QList<ModelProfiles::Profile> &profiles);` — `provenance` is `ModelProfiles::provenanceLine(profile)`; per role: `isDefault = role->isDefault`, `wholePage = (key == QLatin1String("layout"))`, `appFields = QJsonObject{{"parser", role->parser}}`.

- [ ] **Step 1: Write the failing module test** `extern/gladllm/tests/test_known_models.cpp`

```cpp
void visionTokensFollowTheTaskAndTheModel()
{
    using gladllm::ModelDescriptor;
    using gladllm::ModelTaskBinding;
    ModelDescriptor model;
    model.memory.visionTokens = 2000;
    ModelTaskBinding page;
    page.wholePage = true;
    page.launch << parameter(QStringLiteral("image-max-tokens"), 3000);
    ModelTaskBinding crop;
    crop.launch << parameter(QStringLiteral("image-min-tokens"), 700);
    model.tasks = { { QStringLiteral("markup"), page }, { QStringLiteral("check"), crop } };
    gladllm::KnownModels models;
    models.set({ model });
    QCOMPARE(models.visionTokensFor(model, QStringLiteral("markup")), 3000);
    QCOMPARE(models.visionTokensFor(model, QStringLiteral("check")), 700);
    page.launch.clear();
    crop.launch.clear();
    model.tasks = { { QStringLiteral("markup"), page }, { QStringLiteral("check"), crop } };
    models.set({ model });
    QCOMPARE(models.visionTokensFor(model, QStringLiteral("markup")), 2000);
    QCOMPARE(models.visionTokensFor(model, QStringLiteral("check")), 512);
    model.memory.visionTokens = 0;
    models.set({ model });
    QCOMPARE(models.visionTokensFor(model, QStringLiteral("markup")), 4096);
}
```

(`parameter(name, value)` is a file-local helper building a `LaunchParameter` of kind `Number`.) A second slot, `defaultsAndReposAnswerWhatTheProfilesAnswer`, covers `defaultIdForTask` (the binding with `isDefault`, then the first descriptor for the task, an `externalOnly` one never) and `quantIdForFile` (`"model-Q4_K_M.gguf"` in `org/unknown` → `"Q4_K_M"`).

- [ ] **Step 2: Write the failing GladOCR test** `tests/test_model_descriptors.cpp` (target gets `gladocr_add_profile_resources`)

```cpp
void theBridgeAnswersWhatTheProfilesAnswer()
{
    const QList<gladocr::ModelProfiles::Profile> profiles = gladocr::ModelProfiles::instance();
    gladllm::KnownModels models;
    models.set(gladocr::modelDescriptorsFromProfiles(profiles));
    QCOMPARE(models.quantIdForFile(QStringLiteral("unsloth/gemma-4-12B-it-qat-GGUF"), QStringLiteral("gemma-4-12B-it-qat-UD-Q4_K_XL.gguf")), QStringLiteral("Q4_K_XL"));
    for (const QString &task : gladocr::connectionRoleIds()) {
        QCOMPARE(models.defaultIdForTask(task), gladocr::ModelProfiles::defaultIdForRole(profiles, task));
        for (const gladocr::ModelProfiles::Profile &profile : profiles) {
            const gladllm::ModelDescriptor *descriptor = models.find(profile.id);
            QVERIFY(descriptor);
            QCOMPARE(models.visionTokensFor(*descriptor, task), gladocr::ModelProfiles::visionTokensFor(profile, task));
            QCOMPARE(descriptor->provenance, gladocr::ModelProfiles::provenanceLine(profile));
        }
    }
    QVERIFY(models.binding(QStringLiteral("mineru"), QStringLiteral("layout"))->wholePage);
    QVERIFY(!models.binding(QStringLiteral("mineru"), QStringLiteral("decision"))->wholePage);
}
```

- [ ] **Step 3: ONE** the three tests — expected: fail to compile.

- [ ] **Step 4: Implement** the descriptor, `KnownModels` and the bridge. **ONE** the three: PASS. **BUILD**, **TEST** green.

- [ ] **Step 5: Commit** — `feat: model descriptors and their holder in gladllm, the bridge in GladOCR`

### Task 8: The installer, the installed state and the probe onto seam 1

**Files:**
- Move: `src/runtime/{InstalledState,InstalledBuildsModel,RuntimeInstaller,ConnectionProbe}.{h,cpp}` → `extern/gladllm/gladllm/`
- Create: `extern/gladllm/gladllm/SecretProvider.h`, `extern/gladllm/tests/test_installed_state.cpp`
- Modify: the callers of the four constructors — `src/main.cpp`, `src/runtime/{ModelInstaller.cpp,ModelInstallTransaction.cpp}`, `tests/{test_runtime_installer,test_install_lock,test_install_transaction,test_connection_probe,test_ensure_connection,test_model_installer}.cpp`

**Interfaces:**
- Produces (`SecretProvider.h`): `enum class SecretKind { ModelHubToken, EndpointKey }; enum class SecretStatus { Ok, NotFound, Refused, Unavailable, Failed }; struct SecretValue { QString value; QString error; SecretStatus status = SecretStatus::Ok; }; using SecretProvider = std::function<SecretValue(SecretKind kind, const QString &task)>;` — an empty `task` means the shared key.
- Constructors: `InstalledState(RuntimeSettings &settings, QObject *parent = nullptr)`, `InstalledBuildsModel(RuntimeSettings &settings, QObject *parent = nullptr)`, `RuntimeInstaller(RuntimeSettings &settings, InstalledState &state, QObject *parent = nullptr, const QString &catalogApiBase = QString())`, `ConnectionProbe(RuntimeSettings &settings, QObject *parent = nullptr)` with `void setSecretProvider(const SecretProvider &provider)`. `ConnectionProbe` reads the shared key through the provider, in the worker it already uses. `ConnectionProbe` and the installer take `tr()` messages unchanged.
- The GladOCR tests of these classes keep passing in `tests/` for now: each builds a `RuntimeSettingsAdapter` over its `SettingsStore` and passes the adapter. Their move to the fake is Task 15.

- [ ] **Step 1: Write the failing test** `extern/gladllm/tests/test_installed_state.cpp`

```cpp
void followsThePathsOfTheSettings()
{
    QTemporaryDir dir;
    QTemporaryDir other;
    FakeRuntimeSettings settings;
    settings.runtimeRootDir = dir.path();
    settings.runtimeModelsDir = dir.filePath(QStringLiteral("models"));
    gladllm::InstalledState state(settings);
    QCOMPARE(state.paths().runtimeDir(), QDir(dir.path()).filePath(QStringLiteral("runtime")));
    settings.runtimeRootDir = other.path();
    settings.touch();
    QCOMPARE(state.paths().runtimeDir(), QDir(other.path()).filePath(QStringLiteral("runtime")));
}
```

- [ ] **Step 2: ONE `test_installed_state`** — expected: fails to compile.

- [ ] **Step 3: Move and convert** the four classes by the move pattern, replacing `SettingsStore` by `RuntimeSettings`. `grep -rn 'SettingsStore' extern/gladllm/gladllm/{InstalledState,InstalledBuildsModel,RuntimeInstaller,ConnectionProbe}.*` is empty. `src/main.cpp` passes the adapter to the four. **ONE `test_installed_state`**: PASS. **BUILD**, **TEST** green; **MODTEST** `out of 14`.

- [ ] **Step 4: Commit** — `refactor: the runtime installer, the installed state and the connection probe read the settings interface`

### Task 9: Seam 3 — the task registry; the registry, the presets, the catalog, the estimator, the model install transaction

**Files:**
- Create: `extern/gladllm/gladllm/TaskRegistry.{h,cpp}`, `extern/gladllm/tests/test_task_registry.cpp`, `extern/gladllm/tests/test_model_registry.cpp` (new file with one slot; Task 16 merges the old one into it), `src/runtime/RuntimeHost.h`, `src/runtime/RuntimeHost.cpp`
- Move: `src/runtime/{ModelCatalog,ModelPreset,ModelPresetCatalog,ModelRegistry,InstalledReconcile,ModelMemoryEstimator,ModelInstallTransaction}.{h,cpp}` → `extern/gladllm/gladllm/`
- Modify: `src/runtime/{ModelInstaller,ModelQuantModel,InstalledFilesModel,LaunchProfileStore,RuntimeController}.cpp`, `tests/{test_model_catalog,test_model_preset_catalog,test_model_installer,test_model_install_transaction,test_model_memory_estimator,test_model_registry}.cpp`, `src/main.cpp`

**Interfaces:**
- Produces (`TaskRegistry.h`): `class TaskRegistry { void registerTask(const QString &id, const QString &displayName, const QStringList &formerIds = {}); void setDefaultTask(const QString &id); QStringList taskIds() const; QString displayName(const QString &id) const; bool contains(const QString &id) const; QString canonical(const QString &idOrFormerId) const; QString defaultTask() const; }` — registration order is the table order.
- `ModelEntry` loses `QString parser` and gains `QJsonObject appFields`: every key of the entry's JSON that the module does not know, written back at the top level. `roles` is `tasks` in C++ and stays `"roles"` in the file.
- `ModelPreset::profileId` is `modelId` in C++ and stays `"profileId"` in the file; `parserFor` is removed.
- `static QString ModelCatalog::quantizationForFile(const KnownModels &models, const QString &repo, const QString &fileName)`.
- `ModelMemoryShape shapeFromCard(const ModelMemoryCard &card)` replaces `shapeFromProfile`.
- `QList<ModelPreset> ModelPresetCatalog::expand(const QList<ModelDescriptor> &models)`.
- Every `ModelRegistry` function that reads or writes `roles` takes `const TaskRegistry &tasks` first and stores `canonical(id)`. The former name `"check"` is GladOCR's: it registers it in Task 11.
- `ModelInstallTransaction(RuntimeSettings &settings, InstalledState &state, const KnownModels &models, const TaskRegistry &tasks, QObject *parent = nullptr)`, `void setSecretProvider(const SecretProvider &provider)`. On completion a new entry takes `appFields` from the binding of its task.
- `ModelInstaller(RuntimeSettings &settings, RuntimeController &runtime, InstalledState &state, const TaskRegistry &tasks, const KnownModels &models, QObject *parent = nullptr)` — it builds the transaction and expands the presets from `models`; Task 12 moves it with this signature.
- Produces (`src/runtime/RuntimeHost.h`): `namespace gladocr { void registerTasks(gladllm::TaskRegistry &tasks); }` — the four ids of `connectionRoleIds()` with the titles of `RoleProfiles.qml`, `formerIds` `{ "check" }` for `blockRecognition`, `blockRecognition` as the default. Task 11 adds the messages and the keys to this file.
- The GladOCR tests of these classes keep passing in `tests/` for now, on the adapter and on a `KnownModels`/`TaskRegistry` built in the test (the four tasks of `connectionRoleIds()`, `formerIds` `{ "check" }` for `blockRecognition`). Their move is Task 16.

- [ ] **Step 1: Write the failing tests.** `test_task_registry.cpp`:

```cpp
void aFormerNameResolvesToItsTask()
{
    gladllm::TaskRegistry tasks;
    tasks.registerTask(QStringLiteral("blockRecognition"), QStringLiteral("Block recognition"), { QStringLiteral("check") });
    tasks.registerTask(QStringLiteral("decision"), QStringLiteral("Verification"));
    QCOMPARE(tasks.canonical(QStringLiteral("check")), QStringLiteral("blockRecognition"));
    QCOMPARE(tasks.canonical(QStringLiteral("decision")), QStringLiteral("decision"));
    QVERIFY(tasks.canonical(QStringLiteral("layout")).isEmpty());
    QCOMPARE(tasks.taskIds(), (QStringList { QStringLiteral("blockRecognition"), QStringLiteral("decision") }));
    tasks.setDefaultTask(QStringLiteral("decision"));
    QCOMPARE(tasks.defaultTask(), QStringLiteral("decision"));
}
```

`test_model_registry.cpp`:

```cpp
void anEntryKeepsTheFieldsItDoesNotKnow()
{
    QTemporaryDir dir;
    gladllm::ModelEntry entry;
    entry.id = QStringLiteral("org__repo");
    entry.modelPath = dir.filePath(QStringLiteral("m.gguf"));
    entry.origin = gladllm::ModelOrigin::External;
    entry.appFields = QJsonObject { { QStringLiteral("parser"), QStringLiteral("mineru-layout") } };
    QString error;
    QVERIFY2(gladllm::ModelRegistry::save(dir.path(), { entry }, error), qPrintable(error));
    QFile file(gladllm::ModelRegistry::indexPathFor(dir.path()));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QJsonArray written = QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("models")).toArray();
    QCOMPARE(written.first().toObject().value(QStringLiteral("parser")).toString(), QStringLiteral("mineru-layout"));
    bool rebuilt = false;
    gladllm::TaskRegistry tasks;
    tasks.registerTask(QStringLiteral("translate"), QStringLiteral("Translate"));
    const QList<gladllm::ModelEntry> loaded = gladllm::ModelRegistry::load(tasks, dir.path(), rebuilt, error);
    QCOMPARE(loaded.size(), 1);
    QCOMPARE(loaded.first().appFields.value(QStringLiteral("parser")).toString(), QStringLiteral("mineru-layout"));
}
```

- [ ] **Step 2: ONE** the two — expected: fail to compile.

- [ ] **Step 3: Implement `TaskRegistry`**; **ONE `test_task_registry`**: PASS.

- [ ] **Step 4: Move and convert** the seven classes by the move pattern. `grep -rn 'ModelProfiles\|ConnectionRole\|SettingsStore\|core/' extern/gladllm/gladllm/{ModelCatalog,ModelPreset,ModelPresetCatalog,ModelRegistry,InstalledReconcile,ModelMemoryEstimator,ModelInstallTransaction}.*` is empty. **ONE `test_model_registry`**: PASS. `src/main.cpp`: `gladllm::TaskRegistry tasks; gladocr::registerTasks(tasks); gladllm::KnownModels models; models.set(gladocr::modelDescriptorsFromProfiles(modelProfiles));`, and both go to `ModelInstaller`. **BUILD**, **TEST** green; **MODTEST** `out of 16`.

- [ ] **Step 5: Commit** — `refactor: the task registry; the model registry, presets and install transaction move to gladllm`

### Task 10: The launch store and the launch config onto the seams

**Files:**
- Move: `src/config/{ProfileStorage.h,ProfileStorage.cpp,ProfileStore.h}` → `extern/gladllm/gladllm/`
- Move: `src/runtime/{LaunchProfileStore,LaunchParametersModel,ServerLaunchConfig}.{h,cpp}` → `extern/gladllm/gladllm/`
- Modify: `src/config/RequestProfileStore.{h,cpp}`, `src/app/VerificationPromptStore.cpp`, every file that includes `config/ProfileStore.h` (`grep -rlF 'ProfileStore.h"' src tests`), `src/main.cpp`, `tests/test_profile_storage.cpp` (→ `extern/gladllm/tests/`; it uses no settings)

**Interfaces:**
- `LaunchProfileStore(RuntimeSettings &settings, const KnownModels &models, const QString &builtInPath = QString(), QObject *parent = nullptr)`; `setModelProfiles` is gone; `activeProfile(modelId, task)` and `modelRuntimeNoteForRole(task)` (a QML name, kept) read `models`. The per-task `modelIdForRole(task)` is `settings.modelIdForTask(task)`.
- `static ServerLaunchConfig ServerLaunchConfig::fromSettings(const RuntimeSettings &settings, const LaunchProfileStore &launchProfiles, const QString &task)`.
- All QML-facing names of `LaunchProfileStore` and `LaunchParametersModel` stay.

- [ ] **Step 1: Move** by the move pattern and convert the two classes. `src/main.cpp`: `gladllm::LaunchProfileStore launchProfiles(adapter, models);` — `setModelProfiles` is gone. **CONF**, **BUILD**, **TEST** green; **MODTEST** `out of 17`.

- [ ] **Step 2: Commit** — `refactor: the launch store and the launch config read the seams`

### Task 11: `RuntimeController` — the last seam; the messages; the keys; the log decoupled

**Files:**
- Move: `src/core/CheckFailure.h`, `src/runtime/ResolvedConnection.h`, `src/runtime/{RuntimeController.h,RuntimeController.cpp}` → `extern/gladllm/gladllm/`
- Create: `tests/test_runtime_messages.cpp`, `extern/gladllm/tests/test_runtime_controller.cpp`
- Modify: `src/runtime/RuntimeHost.{h,cpp}`, `src/runtime/SelfTestController.{h,cpp}`, `src/runtime/RuntimeLog.h`, `src/app/{ModelRequestController.cpp,AvailabilityPresenter.cpp,AppController.h,FixController.cpp}`, `tests/{test_ensure_connection,test_runtime_lifetime,test_footer_banner_qml,test_settings_window_qml,test_layout_controller,test_auto_pipeline,test_availability_presenter,test_app_import}.cpp`, `src/main.cpp`

**Interfaces:**
- `ResolvedConnection.h` carries `ResolvedConnection` and `CheckFailure` only; `struct SelfTestResult` moves to `src/runtime/SelfTestController.h`. `CheckFailure` keeps its name.
- Produces (`RuntimeController.h`): `enum class TaskMessage { ModelNotSelected, ModelFileNotFound, SwitchingToModel }; using TaskMessageHandler = std::function<QString(TaskMessage kind, const QString &task, const QString &detail)>;`
- `explicit RuntimeController(RuntimeSettings &settings, LaunchProfileStore &launchProfiles, const TaskRegistry &tasks, const KnownModels &models, InstalledState *state = nullptr, QObject *parent = nullptr)`; `void setSecretProvider(const SecretProvider &provider);` `void setTaskMessageHandler(const TaskMessageHandler &handler);`
- `void ensureConnectionReady(const QString &task, const std::function<void(const ResolvedConnection &)> &onResolved);` and the `QObject *context` overload; the two overloads without a task use `tasks.defaultTask()`.
- **Removed:** `setLogTarget`, `canRecognize`, `AppBusyState::Recognizing`. **Added:** `LlamaServerProcess *server() const` and `void serverChanged()`. `buildManagedConnection` falls back to `managedAlias()` where the literal `gladocr-local` stands today.
- The QML names stay, `firstManagedRole`, `selfTestRole`, `estimateModelMemory(path, task)` and `hasManagedTasks` included; the default of `task` is the default task.
- `detail` is the model path for `ModelFileNotFound` and empty otherwise. Without a handler the module words a generic message from `tasks.displayName(task)`.
- `src/runtime/RuntimeHost.h` gains `QString taskMessage(gladllm::TaskMessage kind, const QString &task, const QString &detail)` and `gladllm::SecretProvider secretProvider()` beside the `registerTasks` of Task 9: `taskMessage` returns the twelve sentences with `tr()` (context `gladocr::RuntimeHost`); `secretProvider` calls `SecretStore::readFirst` on the task's `secretIdsForRole` and maps `SecretStore::Status` to `SecretStatus`.

- [ ] **Step 1: Write the failing tests.** `tests/test_runtime_messages.cpp` — `theTwelveSentencesAreTheOnesToday`, with the twelve literals of `RuntimeController.cpp` lines 428–473 and 790–793 as data:

```cpp
void theSentencesOfTheDecisionTaskAreUnchanged()
{
    gladllm::TaskRegistry tasks;
    gladocr::registerTasks(tasks);
    using gladllm::TaskMessage;
    const QString decision = QStringLiteral("decision");
    QCOMPARE(gladocr::taskMessage(TaskMessage::ModelNotSelected, decision, QString()),
             QStringLiteral("Decision model is not selected — pick a model in Settings → Decision model"));
    QCOMPARE(gladocr::taskMessage(TaskMessage::ModelFileNotFound, decision, QStringLiteral("C:/m.gguf")),
             QStringLiteral("Decision model file not found: C:/m.gguf — re-select the model in Settings → Decision model"));
    QCOMPARE(gladocr::taskMessage(TaskMessage::SwitchingToModel, decision, QString()), QStringLiteral("Switching to the decision model…"));
}
```

and the same for `layout`, `fix` and `blockRecognition` (`"Layout model is not selected — pick a model in Settings → Layout model"`, `"Fix model is not selected — pick a model in Settings → Models"`, `"Block OCR model is not selected — pick a model in Settings → Block OCR model"`, the two "file not found" and two "Switching" sentences with the same pattern). `extern/gladllm/tests/test_runtime_controller.cpp` — one managed task `translate`, the mock server as `serverPath`, `FakeRuntimeSettings`:

```cpp
void anUnregisteredTaskIsRefused()
{
    gladllm::RuntimeController controller(m_settings, *m_launch, *m_tasks, *m_models, m_state);
    gladllm::ResolvedConnection conn;
    bool answered = false;
    controller.ensureConnectionReady(QStringLiteral("nobodyRegisteredMe"), [&conn, &answered](const gladllm::ResolvedConnection &c) { conn = c; answered = true; });
    QTRY_VERIFY(answered);
    QVERIFY(!conn.error.isEmpty());
    QVERIFY(controller.server() == nullptr);
}

void aRefusedKeyStopsTheRequest()
{
    m_settings.managedTasks = {};        // every task external
    m_settings.baseUrlForTask = {{ QStringLiteral("translate"), QStringLiteral("http://127.0.0.1:59999") }};
    m_settings.modelNameForTask = {{ QStringLiteral("translate"), QStringLiteral("m") }};
    gladllm::RuntimeController controller(m_settings, *m_launch, *m_tasks, *m_models, m_state);
    controller.setSecretProvider([](gladllm::SecretKind, const QString &) {
        gladllm::SecretValue value;
        value.error = QStringLiteral("the item belongs to another build");
        value.status = gladllm::SecretStatus::Refused;
        return value;
    });
    … ensureConnectionReady("translate") …
    QVERIFY(conn.error.contains(QStringLiteral("the item belongs to another build")));
    QCOMPARE(conn.failure, gladllm::CheckFailure::RequestRejected);
}
```

- [ ] **Step 2: ONE** the two — expected: fail to compile.

- [ ] **Step 3: Implement** `RuntimeHost`, convert and move `RuntimeController`. The `switch (role)` blocks become lookups: `m_taskModels` is `QHash<QString, bool>`, the resolve cache `QHash<QString, ResolvedConnection>`. `RuntimeLog`: replace `setLogTarget` by `server()`/`serverChanged()`. `SelfTestController` calls `ensureConnectionReady(this, roleName, …)` without `connectionRoleFromName`. Move the twelve messages' Russian entries in `resources/i18n/gladocr_ru.ts` from context `gladocr::RuntimeController` to `gladocr::RuntimeHost`; delete the fakes' `canRecognize` (`test_settings_window_qml.cpp:511`) and `Recognizing` (`test_footer_banner_qml.cpp:144`). **ONE** the two: PASS. **BUILD**, **TEST** green (the three width slots of `test_task_models_table_qml` still fail, as at the baseline); **MODTEST** `out of 18`.

- [ ] **Step 4: `src/main.cpp`:** the `tasks` and `models` of Task 9 go to `RuntimeController`; `gladllm::setManagedAlias(QStringLiteral("gladocr-local"));` beside `setApplicationName`; `runtimeController.setSecretProvider(gladocr::secretProvider()); runtimeController.setTaskMessageHandler(gladocr::taskMessage);`; `connect(&runtimeController, &gladllm::RuntimeController::serverChanged, &runtimeLog, [&] { runtimeLog.setServer(runtimeController.server()); });`.

- [ ] **Step 5: Commit** — `refactor: RuntimeController moves to gladllm; the host supplies tasks, messages and keys`

### Task 12: `ModelInstaller` and its list models; the one QML change

**Files:**
- Move: `src/runtime/{ModelInstaller,ModelQuantModel,InstalledFilesModel}.{h,cpp}` → `extern/gladllm/gladllm/`
- Create: `extern/gladllm/tests/test_model_installer_tasks.cpp`
- Modify: `src/qml/RoleProfiles.qml`, `tests/{test_settings_window_qml,test_setup_wizard_qml,test_task_models_table_qml}.cpp` (their `FakeModelInstaller`), `tests/test_model_installer.cpp`, `src/main.cpp`

**Interfaces:**
- `ModelInstaller(RuntimeSettings &settings, gladllm::RuntimeController &runtime, InstalledState &state, const TaskRegistry &tasks, const KnownModels &models, QObject *parent = nullptr)`.
- `Q_INVOKABLE QObject *quantModel(const QString &task) const` replaces the four properties `checkQuantModels`, `decisionQuantModels`, `layoutQuantModels`, `fixQuantModels`; the object of a task is created at construction and never changes. `QObject *allQuantModel() const` replaces the task name `"all"`; `Q_PROPERTY allModels` stays. An unknown task answers `nullptr`.
- `ModelQuantModel(ModelInstaller &installer, const RuntimeSettings &settings, const KnownModels &models, QString task, QObject *parent = nullptr)` — an empty `task` is the management list.

- [ ] **Step 1: Write the failing test** `extern/gladllm/tests/test_model_installer_tasks.cpp`

```cpp
void quantModelOfAnUnknownTaskIsNull()
{
    QCOMPARE(m_installer.quantModel(QStringLiteral("translate")), m_installer.quantModel(QStringLiteral("translate")));   // stable
    QVERIFY(m_installer.quantModel(QStringLiteral("translate")) != nullptr);
    QVERIFY(m_installer.quantModel(QStringLiteral("nobody")) == nullptr);
    QVERIFY(m_installer.allQuantModel() != m_installer.quantModel(QStringLiteral("translate")));
}
```

- [ ] **Step 2: ONE `test_model_installer_tasks`** — expected: fail to compile.

- [ ] **Step 3: Move and convert** the three classes. **ONE `test_model_installer_tasks`**: PASS.

- [ ] **Step 4: The QML contract.** `RoleProfiles.qml`: lines 21, 29, 37, 45 become `return ModelInstaller.quantModel("blockRecognition")`, `("decision")`, `("layout")`, `("fix")`. The three `FakeModelInstaller` classes replace their four properties by `Q_INVOKABLE QObject *quantModel(const QString &) const` returning their one model. **ONE** `test_task_models_table_qml` (22 of 25 slots pass, as at the baseline), `test_settings_window_qml`, `test_setup_wizard_qml`, `test_task_status_qml`. **BUILD**, **TEST** green; **MODTEST** `out of 19`.

- [ ] **Step 5: Commit** — `refactor: ModelInstaller moves to gladllm; one quant model access by task`

### Task 13: The module's resource and its Russian catalog

**Files:**
- Move: `resources/profiles/serverLaunch.json` → `extern/gladllm/resources/serverLaunch.json`
- Create: `extern/gladllm/gladllm/ModuleResources.{h,cpp}`, `extern/gladllm/i18n/gladllm_ru.ts`, `extern/gladllm/tests/test_module_resources.cpp`
- Modify: `extern/gladllm/CMakeLists.txt`, `src/CMakeLists.txt` (the `app_profiles` resource keeps `labels.json` only), `src/main.cpp`, `src/app/I18n.{h,cpp}`, `resources/i18n/gladocr_ru.ts`

**Interfaces:**
- `LaunchProfile::kBuiltInPath = ":/gladllm/serverLaunch.json"` (resource `gladllm_launch`, prefix `/gladllm`). The catalog is resource `gladllm_translations` at `:/gladllm/i18n/gladllm_ru.qm`, built with `qt_add_lrelease` + `qt_add_resources` on `gladllm` (the `.qm` path is fixed by this plan, so `QM_FILES_OUTPUT_VARIABLE` is the right switch here).
- Produces: `void gladllmInitResources();` at global scope (`extern/gladllm/gladllm/ModuleResources.h`) — calls `Q_INIT_RESOURCE(gladllm_launch)` and `Q_INIT_RESOURCE(gladllm_translations)`. `LaunchProfileStore`'s constructor calls it first; a host that loads the catalog itself calls it after `QCoreApplication` exists.
- `I18n` installs a second translator for the module's catalog beside its own, and removes it with the others.

- [ ] **Step 1: Write the failing test** `extern/gladllm/tests/test_module_resources.cpp` (the test links `gladllm` and nothing else — that is the point)

```cpp
void theLaunchProfilesAndTheCatalogAreLinkedIn()
{
    QTemporaryDir dir;
    FakeRuntimeSettings settings;
    settings.runtimeRootDir = dir.path();
    gladllm::KnownModels models;
    gladllm::LaunchProfileStore store(settings, models);
    QVERIFY(QFile::exists(QStringLiteral(":/gladllm/serverLaunch.json")));
    QVERIFY(!store.activeProfileId().isEmpty());
    QTranslator translator;
    QVERIFY2(translator.load(QStringLiteral(":/gladllm/i18n/gladllm_ru.qm")), "the module's Russian catalog is missing");
    QCoreApplication::installTranslator(&translator);
    QCOMPARE(QCoreApplication::translate("gladllm::RuntimeController", "Starting server…"), QString::fromUtf8("Запуск сервера…"));
    QCoreApplication::removeTranslator(&translator);
}
```

A second slot, `everyMovedClassSpeaksRussian`, asserts one (context, source, Russian) pair per context that left `gladocr_ru.ts` — `gladllm::RuntimeInstaller`, `gladllm::ModelInstaller`, `gladllm::ModelInstallTransaction`, `gladllm::ConnectionProbe`, `gladllm::InstallTransaction`, `gladllm::InstalledFilesModel`, `gladllm::SingleInstanceGuard` — the pairs taken from the old catalog.

- [ ] **Step 2: ONE `test_module_resources`** — expected: FAIL, the resource does not exist.

- [ ] **Step 3: Move the resource and add the init function.** **ONE `test_module_resources`**: the catalog half still fails.

- [ ] **Step 4: Build the catalog.** `C:\Qt\6.10.3\msvc2022_64\bin\lupdate.exe extern/gladllm/gladllm -ts extern/gladllm/i18n/gladllm_ru.ts`. Fill it: for every message whose source text also stands in `resources/i18n/gladocr_ru.ts` copy that translation (a throwaway script, not committed, or by hand); write Russian for the module's new messages (the generic task messages, the lock message). `lrelease.exe extern/gladllm/i18n/gladllm_ru.ts` prints `0 unfinished`. Then `lupdate.exe src -ts resources/i18n/gladocr_ru.ts` drops the contexts that left GladOCR. **ONE `test_module_resources`**: PASS. **BUILD**, **TEST** green; **MODTEST** `out of 20`.

- [ ] **Step 5: Commit** — `feat: gladllm ships its launch profiles and its Russian catalog`

### Task 14: The controller's tests follow it

**Files:**
- Move: the 45 slots of `tests/test_ensure_connection.cpp` that drive `RuntimeController` → `extern/gladllm/tests/test_runtime_controller.cpp`
- Move: `tests/test_runtime_lifetime.cpp` → `extern/gladllm/tests/`; the slots of `tests/test_external_runtime.cpp` that touch only `LlamaClient`, `RequestJournal` or `ConnectionMode` → `extern/gladllm/tests/test_llama_client.cpp`
- Modify: `tests/test_ensure_connection.cpp` (three slots remain), `tests/CMakeLists.txt`, `extern/gladllm/tests/CMakeLists.txt`

**Interfaces:**
- Consumes: `FakeRuntimeSettings` (Task 6), `KnownModels` (Task 7), `TaskRegistry` (Task 9). The file-local fixtures: `oneManagedTask(FakeRuntimeSettings &, const QString &serverPath)` registers one task `translate`, managed, with the mock server as its model-less start; `descriptor(id, alias, minBuild)` builds a `ModelDescriptor` by hand. The fixture sets the managed alias to `gladocr-local`, the model the mock advertises.

- [ ] **Step 1:** Copy the test to the module; delete from the copy the three slots that use `CheckController` or `SelfTestController` — `stoppingACheckLeavesTheManagedServerRunning`, `runSelfTestSucceeds`, `theSelfTestProbesTheManagedTask`. They stay in `tests/test_ensure_connection.cpp`, whose target is renamed `test_runtime_selftest`.

- [ ] **Step 2:** Rewrite the copy: `TestSettingsIsolation` and `SettingsStore` → `FakeRuntimeSettings`; the four roles → four tasks registered by id in the test (`layout`, `blockRecognition`, `decision`, `fix`; `check` a former name of `blockRecognition`) — plain strings, since the module's test cannot include `core/ConnectionRole.h`; `ModelProfiles::…` → a `KnownModels` of hand-built descriptors; `SelfTestController` → gone; the real secret store → a provider lambda. Add one slot, `aSettingsChangeInvalidatesTheResolvedConnection`: no task is managed and the mock is the external endpoint of `translate`; resolve → `conn.error` is empty; `fake.baseUrlForTask["translate"] = "http://127.0.0.1:59999"; fake.touch();`; resolve again → `conn.error` is not empty — the stale answer was not served.

- [ ] **Step 3: ONE** `test_runtime_controller` — expected: 46 slots pass (the 45 and the new one). **ONE** `test_runtime_selftest` — its 3 slots. **BUILD**, **TEST** green; **MODTEST** `out of 21`.

- [ ] **Step 4: Commit** — `test: the controller's tests run in gladllm against the fake settings`

### Task 15: The installer's tests follow it

**Files:**
- Move, module slots only: `tests/{test_runtime_installer,test_install_lock,test_install_transaction,test_connection_probe,test_launch_profile,test_launch_config}.cpp` → `extern/gladllm/tests/`
- Modify: the six files, `tests/CMakeLists.txt`, `extern/gladllm/tests/CMakeLists.txt`

- [ ] **Step 1:** For each file, the slots that construct an app-side class stay in `tests/` under a name that says what they assert. One file is expected to split: `test_launch_config` — its slots that read the shipped profiles through `gladocr_add_profile_resources` stay as `test_launch_config_profiles`; the rest moves under the old name.

- [ ] **Step 2:** Rewrite each moved slot: `TestSettingsIsolation` and `SettingsStore` → `FakeRuntimeSettings`; a shipped profile → a hand-built descriptor; the mock knobs are `GLADLLM_MOCK_*`. What a slot asserted about `SettingsStore` ("after the install `tasks/check/modelPath` holds the file") is asserted on the fake ("after the install `modelPathForTask("blockRecognition")` holds the file") and, for the adapter, already is in `tests/test_runtime_settings_adapter.cpp`.

- [ ] **Step 3: ONE** each moved target: PASS. **BUILD**, **TEST** green; **MODTEST** `out of 27`.

- [ ] **Step 4: Commit** — `test: the installer's and the launch store's tests run in gladllm`

### Task 16: The model tests follow it

**Files:**
- Move, module slots only: `tests/{test_model_installer,test_model_install_transaction,test_model_catalog,test_model_registry,test_model_memory_estimator,test_model_preset_catalog}.cpp` → `extern/gladllm/tests/`
- Modify: the six files, `extern/gladllm/tests/test_model_registry.cpp` (the old file's slots join the one of Task 9), `tests/CMakeLists.txt`, `extern/gladllm/tests/CMakeLists.txt`

- [ ] **Step 1:** The slots that stay in `tests/` are the ones about the shipped data: `shippedProfilesAreTheOnesTheDocsDescribe` and its neighbours → `test_model_preset_catalog_shipped`; the calibration of the nine models → `test_model_memory_estimator_calibration`. The three `quantizationForFile` answers of `test_model_catalog.cpp` (lines 218–222) move into `tests/test_model_descriptors.cpp`, asserted against the same literals through the bridge.

- [ ] **Step 2:** Rewrite the moved slots as in Task 15. `test_model_installer.cpp`'s twelve uses of the four list properties become `quantModel("…")`.

- [ ] **Step 3: ONE** each moved target: PASS. **BUILD**, **TEST** green; **MODTEST** `out of 32`.

- [ ] **Step 4: Commit** — `test: the model tests run in gladllm against hand-built descriptors`

### Task 17: The gate — the boundary check, the README, the documents

**Files:**
- Modify: `scripts/check.sh`, `extern/gladllm/README.md`, `docs/03-architecture.md`, `docs/04-components.md`, `docs/06-dev-setup.md`, `docs/07-glossary.md`, `docs/19-testing.md`, `AGENTS.md`, `README.md` — each with its `*.ru.md`
- Modify: `extern/gladllm/CMakeLists.txt` (export the target with `BUILD_INTERFACE`/`INSTALL_INTERFACE` include dirs)

- [ ] **Step 1: The boundary check in `scripts/check.sh`**, after the format check:

```sh
leak=$(grep -rnE '#include "(config|core|models|parsers|app|runtime)/' "$ROOT/extern/gladllm" || true)
[ -z "$leak" ] || { echo "gladllm includes a GladOCR header:" >&2; echo "$leak" >&2; exit 1; }
```

Run `sh scripts/check.sh --format-only` under Git Bash after Task 1's wrapper put the tools on `PATH` — expected: `clang-format: clean` and no leak.

- [ ] **Step 2: `extern/gladllm/README.md`** — what the module is; the three seams with the constructor signatures of Tasks 6–12; how a host wires it up (the five steps of spec 7, with `gladllmInitResources()` first); the standalone build (the **MODCONF** line for Windows, `cmake -S extern/gladllm -B build/gladllm` elsewhere); the rule that a fix travels (spec 9).

- [ ] **Step 3: The documents.** `07-glossary.md`: the ADRs of spec 11 — the shared module and the amended ADR 106; the three seams; `ConnectionRole` stays GladOCR's and is registered into `TaskRegistry` (with `check` as a former name); the module's own catalog and its init function; one runtime folder per app for now and the three mechanisms that would have to change; how a fix travels; the twelve messages through one callback; the two QML exceptions; the test rule (per test function). `03-architecture.md`: the layer diagram gains `gladllm` below `gladocr_core`, and the managed-runtime section points at the module. `04-components.md` §4.16–4.17, `06-dev-setup.md` (`extern/gladllm`, `scripts\msvcenv.cmd`, the standalone configure), `19-testing.md` (the moved targets), `AGENTS.md` (the module in the layer list and the build section), `README.md`.

- [ ] **Step 4: The exit criteria of spec 7**, each run and each result written into the commit message:
  1. **MODCONF**, **MODTEST** — `100% tests passed`.
  2. The leak check of Step 1 — empty; and `grep -nE 'Qt6::(Qml|Quick|WebEngine|Pdf)|gladocr_' extern/gladllm/CMakeLists.txt` is empty (the library links what Global Constraints allow).
  3. **BUILD**, **TEST** — green by the baseline rule; `qmllint` over `src/qml` with `-I build/win-msvc2022/src` is clean (the invocation is the one `scripts/check.sh` uses).
  4. `git diff --stat main -- src/qml` shows `RoleProfiles.qml` only.
  5. `git diff main -- resources/profiles src/config/SettingsStore.cpp` shows no settings key and no profile change but the moved file.
  6. The documents of Step 3 exist in both languages.

- [ ] **Step 5: Commit** — `docs: gladllm — the module, its README and its decisions`

- [ ] **Step 6: Hand over to the author:** the macOS run of **BUILD**/**TEST** and **MODCONF**/**MODTEST** (`scripts/check.sh --configure` and `cmake -S extern/gladllm -B build/gladllm`), then the phase-2 plan.
