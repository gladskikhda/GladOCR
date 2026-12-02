# GladOCR: the rename of LLocr

> A design note of 2 December 2026. It covers the rename of the repository,
> the build, the C++ namespace, the QML module, the application identity, the
> assets and the documents. The durable record is in the ADR log
> (`docs/07-glossary.md`, ADR 355).

## The problem

The project's name lived in six places at once, and only one of them was the
repository on GitHub:

- the build called the project `LLocr` and produced an executable `llocr`
  (seven layer targets, `llocr_core` … `llocr_app`);
- the C++ code lived in `namespace llocr`, and every class carried the
  `llocr::` prefix;
- the QML tree was the module `LLocr`, and every QML file opened with
  `import LLocr`;
- the application told the OS that it is organization `llocr`, application
  `LLM OCR`, and the secret store knew it as `org.llocr.app`;
- the assets were named after the project (`llocr-16.png` … `llocr-1024.png`,
  `llocr.icns`, `llocr.rc`, `llocr.ico`, `llocr.desktop.in`,
  `resources/i18n/llocr_ru.ts`, `scripts/llocr-launcher.in`);
- the documents called the product «LLocr» in the architecture notes and
  «LLM OCR» in the interface, and the two names never agreed.

Renaming only the GitHub repository would have left the other five saying the
old name. The rename goes through all of them, and it is a clean break: the
new identity does not read the old one.

## What is decided

### 1. The vocabulary

| Layer | Was | Becomes |
| --- | --- | --- |
| GitHub repository | `gladskikhda/LLocr` | `gladskikhda/GladOCR` |
| Local folder | `…\GitHub\LLocr` | `…\GitHub\GladOCR` |
| CMake project | `LLocr` | `GladOCR` |
| CMake targets | `llocr_core`, `llocr_config`, `llocr_models`, `llocr_parsers`, `llocr_runtime`, `llocr_app`, `llocr` | `gladocr_core`, `gladocr_config`, `gladocr_models`, `gladocr_parsers`, `gladocr_runtime`, `gladocr_app`, `gladocr` (`gladocr.exe`) |
| CMake options and variables | `LLOCR_BUILD_TESTS`, `LLOCR_WITH_DJVU`, `LLOCR_MACOS_APP_BUNDLE`, `LLOCR_QML_FILES`, `LLOCR_DJVU_AVAILABLE`, `LLOCR_ZLIB_RUNTIME_DLL`, `LLOCR_QM_FILE`, `LLOCR_EXECUTABLE` | `GLADOCR_*` |
| Compile definition | `LLOCR_HAVE_DJVU` | `GLADOCR_HAVE_DJVU` |
| Test helper function | `llocr_add_profile_resources` | `gladocr_add_profile_resources` |
| C++ namespace | `llocr` | `gladocr` |
| QML module URI | `LLocr` | `GladOCR` |
| QML entry point | `qrc:/qt/qml/LLocr/Main.qml` | `qrc:/qt/qml/GladOCR/Main.qml` |
| QSettings organization / application | `llocr` / `LLM OCR` | `gladocr` / `GladOCR` |
| Secret store (macOS, Linux) | `org.llocr.app`, `org.llocr.app/probe` | `org.gladocr.app`, `org.gladocr.app/probe` |
| Secret store (Windows) | target `LLocr:<id>`, user `LLocr` | target `GladOCR:<id>`, user `GladOCR` |
| Project file format | `.llocr` | `.gladocr` |
| Icons and assets (23 tracked files) | `llocr-16.png` … `llocr-1024.png`, `llocr.ico`, `llocr.icns`, `llocr.rc`, `llocr.desktop.in`, `hicolor/*/apps/llocr.png` | `gladocr-*`, `gladocr.ico`, `gladocr.icns`, `gladocr.rc`, `gladocr.desktop.in`, `hicolor/*/apps/gladocr.png` |
| Translation catalog | `resources/i18n/llocr_ru.ts` → `llocr_ru.qm` | `resources/i18n/gladocr_ru.ts` → `gladocr_ru.qm` |
| DjVu context name | `ddjvu_context_create("LLocr")` | `ddjvu_context_create("GladOCR")` |
| macOS dev launcher | `scripts/llocr-launcher.in` | `scripts/gladocr-launcher.in` |
| Preset display names | `LLocr dev (macOS, Unix Makefiles)`, `LLocr dev (MSVC 2022 x64, Ninja)` | `GladOCR dev (…)` |
| Interface brand | «LLM OCR» | «GladOCR» |

The rules that keep the rename honest:

- the QML module URI is `GladOCR` with the repository's spelling, and the
  module path in the resources follows it (`qrc:/qt/qml/GladOCR/…`); the URI
  is case-sensitive, so the module name and the folder name are the same
  string;
- the C++ namespace is lower-case (`gladocr`) while the CMake targets are
  lower-case too (`gladocr_core`), and the project and the executable carry
  the camel-case spelling (`GladOCR`, `gladocr.exe` on Windows);
- the C++ namespace has no second spelling. `llocr::` disappears from the
  sources rather than staying as an alias.

### 2. The identity breaks cleanly

The application tells the OS that it is `gladocr` / `GladOCR`
(`main.cpp`, and the fallback in `SettingsStore::makeSettings()`), so the
settings move to a new place: the registry branch `HKCU\Software\gladocr\GladOCR`
on Windows, `~/Library/Preferences/gladocr/GladOCR.plist` on macOS,
`~/.config/gladocr/GladOCR.conf` on Linux.

The secret store moves with it. The macOS Keychain item and the Linux Secret
Service item are stored under `org.gladocr.app`, and the Windows Credential
Manager target becomes `GladOCR:<id>`. The old entries are **not** deleted —
the old name simply stops being written, and the owner may remove them by
hand. The app keeps its refusal semantics unchanged: a store that refuses the
write still travels with the connection (ADR 233), and a store that has no key
still answers «no key» rather than «refused» (ADR 227).

The project file format follows the name: `ProjectStore::suffix()` returns
`.gladocr`, the file dialogs filter `*.gladocr`, and the export default
suffix becomes `gladocr`. A `.llocr` project is **not** opened any more. The
format itself (a ZIP with `sources/` and the verdicts) does not change —
only the extension the app writes and expects.

The interface says «GladOCR»: the window title, the first screen of the setup
wizard, and the default suffix of a new project. The string is a translation
entry, so `resources/i18n/gladocr_ru.ts` carries the new wording, and the app
loads the compiled catalog from `:/i18n/gladocr_ru.qm` (`I18n.cpp`).

### 3. The work lands in five commits, each one green

The rename is mechanical, but it is not one commit: a single sweep over 552
files would be unreviewable and unbisectable, and a mistake inside it would be
hunted through the whole diff. The work is split by layer, and the tree is
rebuilt and retested between the layers, so every commit is a working state
and `git bisect` lands on a layer, not on a line.

1. **The build.** `project(GladOCR)`, the seven targets, the `GLADOCR_*`
   options and variables, `GLADOCR_HAVE_DJVU`, the executable name, the
   resource targets, the 23 asset files (`git mv`), the translation catalog,
   the launcher, `CMakePresets.json`, `.qmllint.ini`, `.clang-format`, the CI
   workflow.
2. **The code.** `namespace llocr` → `namespace gladocr` and every `llocr::`
   prefix, in `src/` and in `tests/`.
3. **The QML tree.** The module URI, `import GladOCR` in every QML file, the
   resource path in `main.cpp`, and the `qmlRegisterSingletonInstance` /
   `qmlRegisterType` calls that register the module's types by name. While the
   workflow file is open, its stale `resources/qml` path in the qmllint step
   is corrected to `src/qml` — the QML tree moved there in ADR 176 and the
   step has been looking in the wrong place since.
4. **The identity.** The QSettings organization and application name, the
   three secret-store backends, the project file extension, the dialog
   filters, the interface brand, and the translation entry.
5. **The documents.** `README.md` and `README.ru.md`, `AGENTS.md`, the 19
   bilingual documents under `docs/` (each pair together, so the English and
   the Russian mirror stay in step), the ADR entry, and a note in
   `archive/README.md`.

### 4. The archive and the history do not move

`archive/` is a frozen snapshot of the code and the manuals that were cut
(ADR 251). It is not built, and its mentions of `llocr` are historical
records of what those files said when they were cut. They stay as they are,
and `archive/README.md` says so, so the next reader does not read them as an
oversight.

The git history is not rewritten either. The rename is an ordinary commit; the
old names stay in the history, where they belong, and the old tags and
branches keep their names.

### 5. Two steps belong to the owner

- **The GitHub repository.** `gh` is not installed on this machine, so the
  repository is renamed in the web interface (Settings → General → Repository
  name → Rename). GitHub keeps redirecting the old URL, so the remote is then
  pointed at the new name locally:
  `git remote set-url origin https://github.com/gladskikhda/GladOCR.git`.
- **The local folder.** `…\GitHub\LLocr` → `…\GitHub\GladOCR`, last, after the
  commits are in. The CMake cache holds absolute paths, so the build tree is
  re-configured after the move.

## What the break costs the user

The clean break is a decision about the user's data, so it is written down
here rather than discovered later:

- **The settings are new.** The wizard runs again; the profiles, the endpoint
  settings and the runtime choices are entered again.
- **The API keys are entered again.** The stored keys stay in the OS store
  under the old name; the app looks under the new one and finds nothing. The
  old entries can be removed by hand.
- **The data directory moves.** `RuntimePaths::defaultRootDir()` is
  `QStandardPaths::AppDataLocation`, which is derived from the identity, so the
  runtime and the downloaded models move with it:
  `%LOCALAPPDATA%\llocr\LLM OCR` → `%LOCALAPPDATA%\gladocr\GladOCR`. The
  installed llama.cpp and the models stay in the old folder and are not found
  by the new one. On the development machine the folder does not exist, so
  nothing is lost there; on a machine with a populated runtime this means
  downloading it again.
- **The macOS key needs the identity again.** The ad-hoc signature binds the
  Keychain item to the code hash (ADR 232), and the rebuild changes that hash,
  so the key has to be entered again after
  `scripts/macos-dev-sign.sh --create`.
- **The old projects do not open.** `.llocr` files are not recognised any
  more.

## How the rename is verified

Each of the five commits is verified the same way, and the tree must be green
before the next layer starts:

```
cmake --preset dev-win
cmake --build --preset dev-win
set PATH=C:\Qt\6.10.3\msvc2022_64\bin;%PATH%
ctest --test-dir build\win-msvc2022 -j 4
```

plus `clang-format --dry-run` over `src/` and `tests/`, and `qmllint` over
`src/qml` (the CI gate, ADR 100). The suite covers the layers the rename
touches: the settings store and the secret store have their own tests, the
project store test writes and reads a `.gladocr` project, and the editor test
reads the built `gladocr_ru.qm` catalog.

After the folder is moved, the build tree is re-configured from scratch
(the cache holds the old absolute paths) and the same sequence runs once
more.

## The ADR

The decision is recorded in the ADR log (`docs/07-glossary.md`, ADR 355, in
the «Stack & build» group): the project is GladOCR, the rename is a clean
break, the archive and the history stay where they are.
