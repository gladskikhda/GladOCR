# GladLLM: the shared runtime module

> Design of the module that installs the llama.cpp runtime, downloads the
> models, launches the server with a model and talks to it — extracted from
> GladOCR so that GladOCR and the sibling apps run one implementation. Russian
> version: `docs/superpowers/specs/2026-12-18-shared-runtime-module-design.ru.md`.

## 1. Intent and why

GladOCR manages a local llama.cpp server. It installs the runtime from GitHub
Releases, downloads GGUF models from Hugging Face, launches `llama-server`
with a model and sends requests to it. The next apps — programs that each
solve one narrow task with a local model, such as a translator or an
image-to-SVG converter — need the same four things.

Written once per app, every fix would have to be repeated in each of them, and
the hardest-won code would drift apart: the resumable downloads, the hardened
archive extraction, the no-orphan process guarding, the transactional
installs, the memory estimate, the stable/beta release channel.

The goal is **one implementation that every app consumes**: an improvement or
a fix lands once and reaches all of them.

What the author decided in the conversation:

- The module is a **C++ library on the stack the apps share** — Qt 6, C++,
  CMake.
- The first stage carries **C++ only**. The QML stays in each app; what else
  goes into the module is decided by real development.
- The module covers installing the runtime, downloading models, launching
  models **and talking to the model**. Prompts, reply parsing and the
  request-parameter tables stay in each app.
- **Each app keeps its own runtime folder** for now. A shared install is not
  designed here.
- The module's name is **GladLLM**. It does not borrow the name of a known
  application.

## 2. Goals, non-goals, anti-goals

**Goals**

1. One source of truth for the four functions; a second app takes it without
   copying code.
2. GladOCR does not change for the user: the same behavior, the same settings
   keys, the same files on disk, the same QML names.
3. A new app with one task and its own model catalog uses the module without
   changing it.
4. The module builds and passes its tests on its own, without any GladOCR
   source, on Windows (MSVC), macOS and Linux.

**Non-goals of the first stage**

- QML inside the module, and a shared theme with it.
- One runtime install shared by several apps.
- Consumers that are not C++/Qt.
- Prompts, reply formats and parsers, the request-parameter profiles, the OCR
  half of the model profiles, the OCR self-test.
- Any change of the on-disk layout or of the settings keys.
- A prebuilt binary, a vcpkg or Conan package, an installed CMake package.
- `SecretStore` inside the module.

**Anti-goals — a failure even if it works**

- A copy of the runtime code in another project.
- The module learning GladOCR's vocabulary: a task name, an OCR string, a
  settings key.
- A second settings file written by the module.
- Tests dropped or weakened to make the move pass.
- A settings interface so wide that the host adapter is as large as the code
  it replaces.

## 3. What exists today

The facts the design rests on; the line counts are approximate.

- **The candidate is the layer `gladocr_runtime`**: `src/runtime/`, 86 files,
  about 14,400 lines. It is a CMake target (ADR 106) but not a standalone one:
  it links `gladocr_config`, `gladocr_core` and `gladocr_models`, and it reads
  resources embedded in the `gladocr` executable (`serverLaunch.json`, the
  model profiles).
- **By its coupling to OCR the layer splits three ways** (`.cpp` lines):
  - about 4,600 know nothing of OCR — the downloads, the archives, the server
    process, the release catalog, the Hugging Face catalog, the hardware
    probe, the memory estimate;
  - about 3,800 take a few values from the settings — the runtime installer,
    the model install transaction, the registry;
  - about 3,200 depend on the four tasks — `RuntimeController`,
    `ModelInstaller`, `LaunchProfileStore`, `ServerLaunchConfig`,
    `ModelQuantModel`.
- **Three seams bind the layer to the app:**
  1. `SettingsStore`: the layer uses at least 43 of its members, reading and
     writing, and subscribes reflectively to every `*Changed` signal.
  2. The task vocabulary `ConnectionRole`: hardcoded in nine layer files, in
     four QML properties (one per task) and in default arguments
     (`"blockRecognition"`).
  3. The model profiles: one JSON per model mixes the files to download, the
     launch parameters and the OCR prompts. The layer needs the first two.
- **The layer reaches `QSettings`, `QStandardPaths` and the application name
  only through `RuntimePaths` and `SettingsStore`**; it has no direct use of
  its own.
- **Outside the layer, GladOCR uses it narrowly.** The app's C++ goes through
  `RuntimeController` (`ensureConnectionReady`, `startedConfig`,
  `taskModelAvailable`, four signals) and three generic helpers (`ZipWriter`
  and `ArchiveExtractor` for the project file, `LogDocumentSync` for the
  problem log); `main.cpp` wires eight QML singletons.
- **The QML:** about 2,100 lines in 13 files are only about the runtime and
  the models; about 4,000 lines in 12 more files mix them with the task table
  and OCR. All of it sits on the app's `Theme` and `Settings`.
- **The transport is already generic and lives below the layer:**
  `LlamaClient`, `RequestJournal` and `ConnectionConfig` in `gladocr_core`,
  `ChatExchange` in `gladocr_models`.
- **The tests:** 90 registered tests; 28 link the layer directly, and 25 of
  them touch nothing of the app's C++ or QML. Six QML tests declare
  hand-written fakes that restate the layer's QML API. No gate checks that
  every source string has a translation.
- **Three mechanisms assume one owner per folder:** the instance lock
  `.instance.lock`, the server record `owner.json`, the cleanup of unused
  builds. This is why a shared folder cannot simply be configured in.

## 4. Constraints

- The stack does not change (AGENTS.md, rule 1): Qt 6.10 from the official
  installer packages, one installation per build; C++20; MSVC 2022 x64,
  Apple Clang, GCC; zlib (vcpkg on Windows).
- The module is a **static library built from source inside each app**, so it
  shares the host's exact Qt build.
- The rules of `AGENTS.md` apply to the module's code as well: a comment only
  where the code cannot speak for itself, decisions recorded as ADRs,
  documents in both languages.
- ADR 106 is amended: the module is not a GladOCR layer but a dependency
  below the lowest one.

## 5. Approaches

### 5.1 How much of the layer leaves

**A. The task-free core (about 8,000 lines).** Everything that knows no task:
the downloads, the archives, the runtime installer, the Hugging Face catalog,
the model install transaction, the registry, the memory estimate, the hardware
probe. `RuntimeController`, `ModelInstaller` and `LaunchProfileStore` stay in
GladOCR. The smallest and the safest cut — but the launch under a task and the
install queue stay in the OCR project, so another app writes them again and
fixes do not reach them. It works against the why.

**B. The whole layer as a library behind three seams.** A plus the
controllers. The three seams become interfaces that the host fills. Another
app gets the install, the launch and the transport ready-made; fixes reach
everywhere. More work, and the module gains an API to version.

**C. A separate helper process** that the apps drive over a protocol. It fits
any language; but it needs a protocol, its versioning and a binary to ship,
and GladOCR's singleton wiring is rebuilt. Worth it only for consumers that
are not C++/Qt.

### 5.2 How the code is shared

**X. Decouple in-tree first, then lift the directory out.** Inside GladOCR the
layer becomes a self-contained directory that builds alone, with every test
green; then the directory moves to its own repository with its history and
comes back as a submodule pinned to a tag.

**Y. A separate repository from the start.** Real reuse at once; but the
decoupling is done across two repositories and two builds, and every step
needs a pointer bump.

**Z. A prebuilt or packaged binary** (an installed CMake package, a vcpkg
port). It ties every app to one exact Qt build and MSVC runtime, and vcpkg's
Qt is not the Qt these apps use.

### 5.3 The decision

**B with X.**

- **B**, because the most valuable and the most fragile logic — the launch
  under a task, the install queue, the release channel — sits in the
  controllers that A leaves behind.
- The author confirmed that the consumers are apps of the same kind on the
  same stack, which removes C.
- **X**, because the layer cannot build without GladOCR today: the decoupling
  has to precede any move, and inside one tree every step is verified by the
  tests that already exist.
- A is not an alternative to B here; it is its first half.

## 6. The module

The module is **GladLLM**: repository `GladLLM`, CMake target `gladllm`,
namespace `gladllm`, directory `extern/gladllm`. The name is the author's and
is final.

The name does not borrow that of a known application — no "llama", no "ggml",
no "Ollama". The module has a name of its own; the engine it installs is one
of its inputs.

### 6.1 What moves into it

| From | What | Why |
| --- | --- | --- |
| `src/runtime` | everything except the three classes of 6.2 | the layer itself |
| `src/core` | `LlamaClient`, `RequestJournal`, `ConnectionConfig`, `CheckFailure`, `LaunchProfile`, `ByteSize` | the transport, the launch parameter model, the failure vocabulary — no OCR in them |
| `src/models` | `ChatExchange` | the generic exchange template |
| `src/config` | `RuntimePaths`, `ProfileStorage`, `ProfileStore` | the layer's path helper, and the profile persistence its launch store needs |

About 15,000 lines of sources and headers.

The module depends on **Qt Core, Gui (`QDesktopServices`), Network, Concurrent
and zlib — not on Qt Qml or Qt Quick.** The `<QQmlEngine>` includes in the two
headers that move are vestigial.

`ProfileStore` moves although GladOCR uses it widely: the module's launch store
needs it, and a second copy would drift. GladOCR includes it from the module.

### 6.2 What stays in GladOCR

- **`SelfTestController`.** The wizard's check sends an OCR request through
  `OcrModel`; it keeps using `ensureConnectionReady()`.
- **`RuntimeLog` and `LogDocumentSync`.** The QML log view mirrors two sources
  into `QQuickTextDocument`s and needs the app's `SettingsStore` and Qt Quick.
  They are rebuilt on the module's ring buffer and request journal.
- **The host adapters:** the settings interface over `SettingsStore`, the
  descriptor bridge from `ModelProfiles::Profile`, the task registration.
- **Everything OCR:** the prompts, the parsers, the request-parameter
  profiles, the model profiles' JSON, the QML.

These form the thin remainder of `gladocr_runtime` — the app's side of the
runtime, between `gladocr_app` and the module.

### 6.3 The three seams

**Settings.** The module reads and writes its configuration through one
abstract interface that the host implements (working name `RuntimeSettings`).
GladOCR implements it over `SettingsStore`, member for member: **no settings
key changes and nothing is migrated.** The interface carries:

- the paths;
- the server binary, the installed build, the backend, the tag, the channel;
- the launch profile id, the host, the port, the timeouts, the start and stop
  flags, the non-loopback permission;
- the connection and the response timeouts;
- per task: the mode (managed or external), the model, the projector and the
  draft paths, the model id, the external endpoint and model name;
- per model: the selected quantization;
- the activation of a repository for a task after an install, and "save now".

One `changed()` signal replaces the reflective subscription to every
`*Changed` signal of `SettingsStore`: the module recomputes its derived state
on any change, as it does today.

**Tasks.** The module knows no task. The host registers its tasks, in order,
with a display name; a task is a string id. Everything that was
`ConnectionRole` — the enum, the `std::array<bool, connectionRoleCount>`, a
property per task — becomes a lookup by id. GladOCR registers the four tasks
of `connectionRoleIds()`; an app with one task registers one.

The module has a **default task**: the one that answers when no task is
named. GladOCR sets it to `blockRecognition`, which is what its overloads
default to today.

The task-worded messages go through one optional host callback: the module
passes the message kind and the task id, the host returns the sentence.
Without a callback the module words a generic message with the task's display
name. GladOCR supplies the callback and returns today's twelve sentences — the
four "not selected", the four "file not found", the four "switching" — so its
texts stay byte-identical in every language. One display name could not do
that: Russian declines the task's name differently in each sentence.

**Models.** The module receives **model descriptors**: the install-and-launch
half of today's profile.

- the files: the repository, the revision, the quantizations with their
  digests and sizes, the projector, the draft;
- the minimum build, the license, the runtime note;
- a provenance line, worded by the host;
- the memory shape;
- per task, the alias and the launch parameters.

Prompts, parsers, request parameters and block tables stay in
`ModelProfiles::Profile`. One JSON file per model stays as it is, and the app
turns each profile into a descriptor. The module holds the list it is given;
there is no static singleton inside it.

### 6.4 What else the host supplies

- **Secrets.** A key-provider callback that the module runs off the GUI
  thread, the way it runs the secret-store read today: the Hugging Face token
  and the API key of an external endpoint. `SecretStore` stays in GladOCR for
  now.
- **The application name**, for the messages that name the app ("Another
  GladOCR instance is already running").
- **The alias fallback** of a managed connection (`gladocr-local` today).

### 6.5 Talking to the model

The module gives the host three things:

- a **ready connection** — `ResolvedConnection` with its `ConnectionConfig`:
  the base URL, the key, the model id, the timeouts, the context window;
- the **transport** — `LlamaClient`: one JSON POST with authorization, two
  timeouts, abort, the size cap, no redirects;
- the **request journal**.

What the host sends and how it reads the reply is the host's.

A typed helper — messages in, reply text out — is **not** built now: today's
version is entangled with the OCR request types, and its generic shape is
better seen from the second app.

### 6.6 Translations

The module owns its catalog. The Russian contexts of the moved classes leave
`gladocr_ru.ts` for the module's `.ts`, under the new namespace, and are
compiled into the module's resources; the host installs that catalog next to
its own. No Russian string may regress.

### 6.7 The QML contract

The module's controllers stay QML-facing (`Q_PROPERTY`, `Q_INVOKABLE`,
`Q_ENUM`). For GladOCR's QML **every singleton name, property, invokable and
enum value stays as it is**, with two exceptions, neither of them used by the
QML that ships.

The four list properties of `ModelInstaller` — `checkQuantModels`,
`decisionQuantModels`, `layoutQuantModels`, `fixQuantModels` — cannot live in
a module that knows no task. They become one access by task id. That touches
`RoleProfiles.qml` (four lines) and the three QML tests whose fakes restate
them.

`AppBusyState::Recognizing` and the invokable `canRecognize()` do not enter
the module: they are OCR vocabulary, nothing sets the value, and nothing
calls the invokable outside a test fake.

### 6.8 On-disk compatibility

Nothing changes under the app's data folder: the settings keys, the runtime
folders (`runtime/<tag>/`), `models/index.json`, `models/catalog.json`,
`profiles/serverLaunch.json`, the logs, the caches, the lock files.

The registry entry keeps an application-owned field for what GladOCR adds to
a model (today `parser`), so the module's entry and GladOCR's read the same
`index.json`.

## 7. Phase 1 — decouple inside GladOCR

The module is a self-contained directory inside GladOCR, at the path it will
have as a submodule:

```
extern/gladllm/
  CMakeLists.txt      builds gladllm; adds its tests when asked to
  README.md           what it is, how a host wires it up
  …                   the sources and the public headers (include prefix gladllm/)
  resources/          serverLaunch.json
  i18n/               the module's .ts
  tests/              its tests and mock_llama_server
```

**The include root of the module is its own directory.** A stray
`#include "config/SettingsStore.h"` does not compile: that is what enforces
the boundary, not a convention. GladOCR's include spelling changes from
`runtime/…` — and from `core/…`, `config/…`, `models/…` for the moved files —
to `gladllm/…`.

The target graph after phase 1:

```
gladllm              Qt Core, Gui, Network, Concurrent; zlib
  └ gladocr_core         adds gladllm (LlamaClient, LaunchProfile, …)
      └ gladocr_config   SettingsStore takes ConnectionMode from the module
          └ gladocr_models · gladocr_parsers
              └ gladocr_runtime   the thin remainder: the adapters, SelfTest,
                  │                RuntimeLog, LogDocumentSync
                  └ gladocr_app → gladocr
```

How a host wires it up — the order `main.cpp` has today:

1. Create the settings store and the adapter over it.
2. Register the tasks.
3. Create `InstalledState`, `LaunchProfileStore` (with the descriptors),
   `RuntimeController`, `RuntimeInstaller`, `ModelInstaller`.
4. Set the default task, the key provider and the application name.
5. Register the QML singletons by hand, under the names they have.

**Tests.** The rule applies per test function, not per file. A test function
moves with the module when it exercises only module classes — rewritten
against the fake settings and hand-built descriptors; it stays when it
exercises an app-side class. `ModelProfiles` is replaced in the tests by
descriptors, the same way `SettingsStore` is replaced by the interface. The
tests that today raise a real `SettingsStore` use a fake of the interface.

`test_ensure_connection` is the large case: of its 48 slots, the 45 that
drive `RuntimeController` move, and the three that use `CheckController` or
`SelfTestController` stay. The seven tests that read the shipped profiles
split the same way: the behavior moves with hand-built descriptors, and the
assertions about the shipped data — the memory calibration of the nine
models, the catalog of shipped profiles — stay in GladOCR through the
descriptor bridge.

The module's suite covers the module's classes: a fix made for another app is
verified there, not in GladOCR.

An integration that a moved slot covered is covered twice after the split: in
the module, against the fake ("the module asked for the model path of the
task"); in GladOCR, for the adapter ("the adapter wrote the key it always
wrote").

About two dozen test targets and `mock_llama_server` move or are split. Three
areas get new tests: the fake settings, a host with a single task, the
adapters.

`scripts/check.sh` must format and lint `extern/` too: today it covers only
`src/` and `tests/`.

**Exit criteria** — each one verifiable:

1. `gladllm` configures, builds and passes its tests from a standalone
   configure (`cmake -S extern/gladllm -B build/gladllm`), with no GladOCR
   source on its include path.
2. No file under `extern/gladllm/` includes a GladOCR header from outside
   it — a check in `scripts/check.sh`.
3. GladOCR: `scripts/check.sh --configure` is green — the build, all the
   tests, clang-format, `qmllint`.
4. The QML diff is the two exceptions of 6.7.
5. Every test function that exercises only module classes runs in the
   module's suite.
6. The settings keys and the files on disk are unchanged.
7. The documents of section 11 are updated.

## 8. Phase 2 — lift it out

Phase 2 starts only when phase 1's exit criteria are verified on every
platform the author builds for — at least Windows and macOS. Only the Windows
build can be verified from the machine this design was written on. A break
found after the split is fixed across two repositories and a pointer bump
instead of one tree.

1. Tag GladOCR at the end of phase 1. The tag reaches every line of the
   module's earlier history, the way `archive/pre-cleanup` does.
2. Create the repository `GladLLM` and push the directory's history
   (`git subtree split -P extern/gladllm`). The module's README points to
   the tag for the history before the split.
3. In GladOCR: remove the directory, add the submodule at the same path, pin
   the first tag (`v0.1.0`). Same path, same include prefix — nothing else
   moves.
4. The bootstrap script and `docs/06-dev-setup.md` learn the submodule. An
   uninitialized submodule stops the configure with a message that says what
   to run, the way a missing zlib does.
5. The module gets its own `check.sh` and its CI on the two tiers GladOCR
   uses (ADR 121).

## 9. Versioning, and how a fix travels

Tags `vX.Y.Z` on the module. An app pins a tag and bumps the pointer on
purpose. A fix goes to the module first, then every app bumps — the bump is
the proof that the fix arrived. An API change is a new minor or major tag,
never a silent edit of an old one. While the module is young, an app may
track a branch of the module between releases.

## 10. Verification

- Phase 1 is verified by what exists: the module's own tests, run from its
  standalone configure, and GladOCR's full `scripts/check.sh`.
- Behavior is compared, not assumed: the launch command preview, the settings
  an install writes, the QML names — covered by tests before the move and
  kept after it.
- Translations: the module's Russian catalog loads in GladOCR, and a message
  of each moved class shows in Russian.

## 11. The documents

- `docs/07-glossary.md`: the new decisions — the shared module, the three
  seams, the module's own catalog, one runtime per app for now, how a fix
  travels.
- `docs/03-architecture.md`: the layer diagram and the managed-runtime section
  point at the module.
- `docs/04-components.md` §4.16–4.17; `docs/06-dev-setup.md` (the submodule);
  `docs/19-testing.md` (the test map loses the moved targets); `AGENTS.md`;
  `README.md`.
- The module's `README.md`: what it is, the seams, how a host wires it up.
- All of them in both languages, as the repository does.

## 12. Risks

| Risk | Answer |
| --- | --- |
| Phase 1 changes behavior while rewiring about 7,000 lines | Small steps, `check.sh` after each; the tests that already cover the layer stay the gate |
| About 2,000 lines of test code are rewritten against the fake settings | Mechanical: the fake carries the interface's setters, and the slots keep their names and their assertions |
| The settings interface becomes a mirror of `SettingsStore` | Accepted for now — the goal is no change. It is trimmed when the second app shows what it needs |
| A Russian string regresses | The contexts are moved, not retyped; the check of section 10 |
| The linker drops the resources of a static library | The module's catalog and `serverLaunch.json` are verified in the running app on MSVC first |
| Two repositories while the module is young | An app tracks a branch between releases; tags for what ships |
| Blame stops at the split | The tag of phase 1 reaches the earlier history |

## 13. Out of scope, and what may follow

- QML, and a shared theme, in the module — when the second app shows what
  repeats.
- One runtime install for several apps. What it takes is known: the instance
  lock, the server record and the build cleanup have to become per-app.
- `SecretStore` in the module; a typed chat helper; an installed CMake
  package.

## 14. Calls made without the author

All approved by the author on 2026-12-18, together with the design:

1. `RuntimeLog`, `LogDocumentSync` and `SelfTestController` stay in GladOCR.
2. `ProfileStore` and `ProfileStorage` move into the module.
3. One `changed()` signal for all settings changes.
4. The module owns its translation catalog.
5. The four list properties of `ModelInstaller` become one access by task id.
6. Phase 2 does not start until phase 1's exit criteria are verified on macOS
   as well as on Windows. It goes by `git subtree split`, with a tag for the
   earlier history; the repository lives under the account that hosts GladOCR.
7. The test partition is per test function, by the rule of section 7.
8. The twelve task-worded messages come from the host through one callback;
   GladOCR's texts stay byte-identical.
9. `AppBusyState::Recognizing` and `canRecognize()` do not enter the module.

## 15. Left to the builder

- Names and signatures: the settings interface, the descriptor, the task
  registry, the object that holds the descriptors.
- The layout inside the module and the CMake mechanics: the standalone
  configure, the switch for the tests, the resources that survive static
  linking.
- The shape of the message callback; the split of the mixed test files into
  module slots and app slots.
- The fake settings for the module's tests; the adapter tests in GladOCR.
- The order of the commits inside each phase.
