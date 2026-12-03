# GladOCR Rename Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Rename the project LLocr to GladOCR across the repository, the build, the C++ namespace, the QML module, the application identity, the assets and the documents — as a clean break, with a green tree after every layer.

**Architecture:** The rename is a mechanical sweep over the git-tracked files, split into six commits by layer (build → code → QML → identity → documents → repository). Each layer applies an explicit, ordered list of literal string replacements to a named file set, plus `git mv` for the 23 named assets. The tree is reconfigured, rebuilt and retested between the layers, so a mistake is isolated to one commit and `git bisect` lands on a layer rather than on a line.

**Tech Stack:** CMake 3.21+, Qt 6.10 (Core/Gui/Network/Concurrent/Qml/Quick/QuickControls2/Pdf/Test/WebChannel/WebEngineQuick/LinguistTools), C++20, QML, MSVC 2022 x64 + Ninja, ctest, clang-format, qmllint, lupdate/lrelease.

**Design note:** `docs/superpowers/specs/2026-12-02-gladocr-rename-design.md` (Russian mirror: `…-design.ru.md`). The ADR entry is ADR 355 in `docs/07-glossary.md`.

## Global Constraints

- The CMake project name is `GladOCR`; the executable is `gladocr` (`gladocr.exe`); the layer targets are `gladocr_core`, `gladocr_config`, `gladocr_models`, `gladocr_parsers`, `gladocr_runtime`, `gladocr_app`.
- Every CMake option and variable that starts with `LLOCR_` starts with `GLADOCR_`; the compile definition is `GLADOCR_HAVE_DJVU`; the test helper function is `gladocr_add_profile_resources()`; the generated translations target is `gladocr_gladocr_translations`.
- The C++ namespace is `gladocr` (lower-case). There is no `llocr::` alias and no second spelling.
- The QML module URI is `GladOCR`; the module's resource path is `qrc:/qt/qml/GladOCR/…`.
- The application identity is organization `gladocr`, application `GladOCR`.
- The secret store service is `org.gladocr.app` (macOS, Linux); the Windows credential target is `GladOCR:<id>` with the user name `GladOCR`.
- The project file extension is `.gladocr`; the format marker inside the file is `gladocr-project`; the schema version stays `2`.
- The interface brand is `GladOCR` (the window title, the setup wizard, the project file dialog).
- `archive/**` is **not** rewritten: it is a frozen snapshot of the cut code and manuals (ADR 251). Only `archive/README.md` gets a note.
- The git history is not rewritten. The rename is six ordinary commits.
- The sweep only touches files listed by `git ls-files`. The build tree, the old IDE kits and every other untracked file are never rewritten.
- The replacement rules, applied **in this order** (the order matters — `llocr_llocr_` must be handled before `llocr_`):

  | # | From | To | Applies to |
  | --- | --- | --- | --- |
  | 1 | `LLOCR_` | `GLADOCR_` | every layer |
  | 2 | `llocr_llocr_` | `gladocr_gladocr_` | every layer |
  | 3 | `llocr_` | `gladocr_` | every layer |
  | 4 | `LLocr` | `GladOCR` | every layer except the QML URI in Task 1 |
  | 5 | `llocr` | `gladocr` | every layer |
  | 6 | `LLM OCR` | `GladOCR` | the identity layer only (Task 4) |

- Files are written as UTF-8 **without** a BOM (`New-Object System.Text.UTF8Encoding $false`). The repository's `.gitattributes` keeps the working copy CRLF; `git` normalises on commit.
- The working copy uses **CRLF** (`core.autocrlf=true`, `.gitattributes: * text=auto`); every file under the tree is CRLF today. A sweep only replaces substrings inside a line, so it never touches a line ending. Every **inserted** line must end with CRLF (`"`r`n"` in PowerShell) — a bare `"`n"` would leave a mixed-ending file.
- Each layer ends green: configure → build → ctest → clang-format dry-run → qmllint.
- **The suite is not green before the rename.** Measured on this machine at `2b96cf6`, the baseline is **76/84**. The 8 failures, by name: `test_editor_page`, `test_editor_pull`, `test_editor_qml`, `test_preview_page`, `test_export_renderer` (QtWebEngine aborts with `ASSERT: gpuInfo.IsInitialized()` — no GPU here), `test_task_models_table_qml`, `test_settings_nav_qml` (font-metric layout assertions — Qt 6.10.3 ships no fonts), `test_det_parser` (OTSL performance thresholds). `test_block_panel_qml` is additionally flaky (a QML `implicitWidth()` measurement) and may fail on its own. **A layer is green when the result is 76/84 with the same 8 names — not when it is 84/84.**

## The toolchain on this machine

| What | Where |
| --- | --- |
| cmake, ctest | `C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\` |
| ninja | `C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe` |
| MSVC environment | `C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\Microsoft.VisualStudio.DevShell.dll` (`Enter-VsDevShell`) |
| clang-format | `C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\Llvm\x64\bin\clang-format.exe` |
| Qt 6.10.3 | `C:\Qt\6.10.3\msvc2022_64\bin\` (qmllint, lupdate, lrelease) |
| vcpkg (ZLIB) | `C:\vcpkg` |

`cl.exe` must be on `PATH` for the build, so every build step loads the MSVC environment first. The PowerShell-native way (no `cmd`):

```powershell
Import-Module 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\Microsoft.VisualStudio.DevShell.dll'
Enter-VsDevShell -VsInstallPath 'C:\Program Files\Microsoft Visual Studio\2022\Community' -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
```

The shell is not persistent between steps, so this line is repeated in every step that builds or tests. The Qt DLLs must be on `PATH` to run any built executable:

```powershell
$env:PATH = 'C:\Qt\6.10.3\msvc2022_64\bin;' + $env:PATH
```

## File map

| Path | Responsibility after the rename |
| --- | --- |
| `CMakeLists.txt` | the project, the options (`GLADOCR_BUILD_TESTS`, `GLADOCR_WITH_DJVU`), the Linux icon/desktop install |
| `src/CMakeLists.txt` | the seven layer targets, the QML module, the resources, the translations, the macOS launcher |
| `tests/CMakeLists.txt` | the test targets, `gladocr_add_profile_resources()`, the global `GLADOCR_QM_FILE`, the timeouts |
| `src/main.cpp` | the application identity, the QML module registrations, the entry point |
| `src/config/SettingsStore.cpp` | the settings identity fallback, the settings themselves |
| `src/config/SecretStore_{win,mac,linux}.cpp` | the three secret-store backends |
| `src/app/ProjectStore.{h,cpp}` | the project file: the `.gladocr` suffix and the `gladocr-project` marker |
| `src/app/DjVuDocument.cpp` | the DjVu context name |
| `src/qml/**` | the QML tree; every file opens with `import GladOCR` |
| `resources/i18n/gladocr_ru.ts` | the Russian catalog, including the brand strings |
| `resources/profiles/models/*.json` | the shipped model profiles and their aliases (`gladocr-layout`, `gladocr-fix`, …) |
| `scripts/*` | the build, measure, sign and settings-reset scripts |
| `docs/**` | the bilingual documentation |
| `archive/**` | **frozen** — the cut code and manuals, not rewritten |

---

### Task 1: The build layer

**Files:**
- Modify: `CMakeLists.txt`, `tests/CMakeLists.txt`, `CMakePresets.json`, `.qmllint.ini`, `.clang-format`, `.github/workflows/ci.yml`, `tests/test_editor_qml.cpp`, `scripts/check.sh`
- Modify (rule set A only — the QML URI stays `LLocr` until Task 3): `src/CMakeLists.txt`
- Rename with `git mv` (23 files): the icons, the desktop entry, the translation catalog, the macOS launcher
- Modify (the build layer's own consequences — see the note below): the C++ files that use a renamed compile definition, and the files that reference a renamed asset

> **The build layer reaches further than the file list above.** Renaming a compile definition or an asset leaves its users behind, and those users break at compile time or at runtime. The layer therefore also touches:
>
> - the C++ files that use a renamed compile definition — `LLOCR_HAVE_DJVU`, `LLOCR_SOURCE_DIR`, `LLOCR_MOCK_SERVER` and the other `LLOCR_*` definitions (14 files; without this the build fails, or `#ifdef LLOCR_HAVE_DJVU` silently disables DjVu);
> - the files that reference a renamed asset — `resources/icons/gladocr.rc` points at the `.ico` (`gladocr.rc` → `gladocr.ico`), `src/app/I18n.cpp` loads `:/i18n/gladocr_ru.qm`, `src/main.cpp` builds the window icon from `:/icons/gladocr-%1.png`.
>
> Find them rather than guessing: `git grep -n 'LLOCR_\|llocr-' -- src tests` after the sweep, and fix every hit that names a renamed symbol or file.

**Interfaces:**
- Consumes: nothing (this is the first layer).
- Produces: the target, option, variable and file names that Tasks 2–4 build on — `gladocr`, `gladocr_core`, `gladocr_config`, `gladocr_models`, `gladocr_parsers`, `gladocr_runtime`, `gladocr_app`, `GLADOCR_*`, `GLADOCR_HAVE_DJVU`, `GLADOCR_QM_FILE`, `gladocr_add_profile_resources()`, `gladocr_gladocr_translations`, `resources/i18n/gladocr_ru.ts`, `resources/icons/gladocr-*`, `scripts/gladocr-launcher.in`.

- [ ] **Step 1: Start from a clean tree**

```powershell
cd C:\Users\gladskih\Documents\GitHub\LLocr
git status --short
git log --oneline -1
```

Expected: no output from `git status` (the tree is clean), and the last commit is `cdda577 docs: the design of the rename to GladOCR`.

- [ ] **Step 2: Rename the 23 tracked assets**

The file list comes from git itself, so it is exact and cannot drift:

```powershell
git ls-files | Where-Object { $_ -match 'llocr' } | ForEach-Object {
    git mv -- $_ ($_ -replace 'llocr', 'gladocr')
}
git status --short
```

Expected: 23 renames (`R` status), covering:

```
resources/i18n/llocr_ru.ts                     → resources/i18n/gladocr_ru.ts
resources/icons/llocr-{16,24,32,48,64,128,256,512,1024}.png → resources/icons/gladocr-*.png
resources/icons/llocr.ico / llocr.icns / llocr.rc          → resources/icons/gladocr.*
resources/icons/llocr.desktop.in                           → resources/icons/gladocr.desktop.in
resources/icons/hicolor/{16x16,24x24,32x32,48x48,64x64,128x128,256x256,512x512}/apps/llocr.png
                                                     → …/apps/gladocr.png
scripts/llocr-launcher.in                     → scripts/gladocr-launcher.in
```

- [ ] **Step 3: Sweep the build files (rules 1–5)**

```powershell
$utf8 = New-Object System.Text.UTF8Encoding $false
$files = @(
    'CMakeLists.txt'
    'tests/CMakeLists.txt'
    'CMakePresets.json'
    '.qmllint.ini'
    '.clang-format'
    '.github/workflows/ci.yml'
    'tests/test_editor_qml.cpp'
    'scripts/check.sh'
)
foreach ($f in $files) {
    $t = [IO.File]::ReadAllText($f)
    $t = $t.Replace('LLOCR_', 'GLADOCR_').Replace('llocr_llocr_', 'gladocr_gladocr_').Replace('llocr_', 'gladocr_').Replace('LLocr', 'GladOCR').Replace('llocr', 'gladocr')
    [IO.File]::WriteAllText($f, $t, $utf8)
}
```

Expected: `project(GladOCR)`, the options `GLADOCR_BUILD_TESTS` / `GLADOCR_WITH_DJVU` / `GLADOCR_MACOS_APP_BUNDLE`, the targets `gladocr_core` … `gladocr_app` and `gladocr`, the function `gladocr_add_profile_resources()`, the property `GLADOCR_QM_FILE`, the target `gladocr_gladocr_translations`, the preset display names `GladOCR dev (…)`, and the CI temp file `/tmp/gladocr-qml-files.txt`.

- [ ] **Step 4: Sweep `src/CMakeLists.txt` with rule 4 withheld**

The QML module URI must not move before the QML files import it (Task 3), so this one file gets rules 1, 2, 3 and 5 only:

```powershell
$f = 'src/CMakeLists.txt'
$t = [IO.File]::ReadAllText($f)
$t = $t.Replace('LLOCR_', 'GLADOCR_').Replace('llocr_llocr_', 'gladocr_gladocr_').Replace('llocr_', 'gladocr_').Replace('llocr', 'gladocr')
[IO.File]::WriteAllText($f, $t, $utf8)
```

Expected in `src/CMakeLists.txt`: `qt_add_qml_module(gladocr` with `URI LLocr` still there, `GLADOCR_QML_FILES`, `GLADOCR_DJVU_AVAILABLE`, `GLADOCR_ZLIB_RUNTIME_DLL`, `GLADOCR_QM_FILE`, `gladocr_ru.qm`, `gladocr-launcher.in`, `gladocr-[0-9]*.png`, `gladocr.rc`, `gladocr.icns`.

- [ ] **Step 5: Verify the layer's spellings**

```powershell
Select-String -Path 'src/CMakeLists.txt' -Pattern 'LLocr' | ForEach-Object { "$($_.LineNumber): $($_.Line.Trim())" }
Select-String -Path 'CMakeLists.txt','tests/CMakeLists.txt' -Pattern 'llocr' -CaseSensitive | ForEach-Object { "$($_.Filename):$($_.LineNumber): $($_.Line.Trim())" }
```

Expected: the first command prints **only** the `URI LLocr` line and the comments that name the module path (`qrc:/qt/qml/LLocr/…`) — those move in Task 3. The second command prints **nothing**.

- [ ] **Step 6: Configure, build and test**

```powershell
Import-Module 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\Microsoft.VisualStudio.DevShell.dll'
Enter-VsDevShell -VsInstallPath 'C:\Program Files\Microsoft Visual Studio\2022\Community' -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
$env:PATH = 'C:\Qt\6.10.3\msvc2022_64\bin;' + $env:PATH
$cmake = 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$ctest = 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe'
& $cmake --preset dev-win
if ($LASTEXITCODE -ne 0) { throw "configure failed" }
& $cmake --build --preset dev-win
if ($LASTEXITCODE -ne 0) { throw "build failed" }
& $ctest --test-dir build\win-msvc2022 -j 4
```

Expected: the configure prints `GladOCR` as the project, the build produces `build\win-msvc2022\bin\gladocr.exe`, and ctest reports **76/84 passing — the same 8 failures as the pre-rename baseline**.

- [ ] **Step 7: Check the formatting gate**

```powershell
$cf = 'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Tools\Llvm\x64\bin\clang-format.exe'
$bad = @()
foreach ($f in (git ls-files 'src/*.cpp' 'src/*.h' 'src/*.mm' 'tests/*.cpp' 'tests/*.h')) {
    & $cf --dry-run --Werror $f 2>&1 | Out-Null
    if ($LASTEXITCODE -ne 0) { $bad += $f }
}
if ($bad) { $bad } else { "clang-format clean" }
```

Expected: `clang-format clean`. (The sweep only changes identifiers, never the layout, so this must stay clean.)

- [ ] **Step 8: Commit**

```powershell
git add -A
git commit -m "build: the project is GladOCR" -m "The project, the seven layer targets, the options and the variables carry the
new name; the 23 named assets are renamed with git mv. The QML module URI
moves in the next commit, with the imports that go with it."
```

Expected: one commit; `git status --short` is empty afterwards.

---

### Task 2: The C++ namespace

**Files:**
- Modify: every `src/**/*.cpp`, `src/**/*.h`, `src/**/*.mm` and `tests/**/*.cpp`, `tests/**/*.h` that mentions the namespace (330 files under `src/`, 92 under `tests/`)
- Modify: `resources/i18n/gladocr_ru.ts` — **only** the namespace-qualified context names (`<name>llocr::CandidateRenderer</name>` and 10 more). lupdate derives the translation context of a class in a namespace from that namespace, so the catalog's contexts move with the namespace. Without this, eleven messages lose their Russian translation until Task 4. Nothing else in the catalog moves in this layer — the brand strings there are Task 4's.

**Interfaces:**
- Consumes: the target names from Task 1.
- Produces: the namespace `gladocr`; no `llocr::` remains in the C++ sources.

- [ ] **Step 1: Sweep the namespace**

Two literal replacements are enough: the namespace declaration and the qualified prefix.

```powershell
$utf8 = New-Object System.Text.UTF8Encoding $false
$files = git ls-files 'src/*.cpp' 'src/*.h' 'src/*.mm' 'tests/*.cpp' 'tests/*.h'
foreach ($f in $files) {
    $t = [IO.File]::ReadAllText($f)
    $n = $t.Replace('llocr::', 'gladocr::').Replace('namespace llocr', 'namespace gladocr')
    if ($n -ne $t) { [IO.File]::WriteAllText($f, $n, $utf8) }
}
```

Expected: `namespace llocr {` → `namespace gladocr {`, `}  // namespace llocr` → `}  // namespace gladocr`, every `llocr::` → `gladocr::`.

Then the catalog's contexts, with the same narrow rule:

```powershell
$f = 'resources/i18n/gladocr_ru.ts'
$t = [IO.File]::ReadAllText($f)
$n = $t.Replace('llocr::', 'gladocr::')
if ($n -ne $t) { [IO.File]::WriteAllText($f, $n, $utf8) }
```

Expected: the 11 `<name>llocr::…</name>` entries become `<name>gladocr::…</name>`, matching the contexts the code now uses. Verify with:

```powershell
Select-String -Path 'resources/i18n/gladocr_ru.ts' -Pattern '<name>(llocr|gladocr)::' | Measure-Object | Select-Object -ExpandProperty Count
```

Expected: **11**, all of them `gladocr::`.

- [ ] **Step 2: Verify that no qualified use is left**

```powershell
Select-String -Path (git ls-files 'src/*.cpp' 'src/*.h' 'src/*.mm' 'tests/*.cpp' 'tests/*.h') -Pattern 'llocr::|namespace llocr' | ForEach-Object { "$($_.Filename):$($_.LineNumber): $($_.Line.Trim())" }
```

Expected: **no output**. The remaining lowercase `llocr` in the C++ sources is the *identity* (the QSettings organization, the secret-store service, the project format marker) — it belongs to Task 4 and must still be there:

```powershell
Select-String -Path (git ls-files 'src/*.cpp' 'src/*.h') -Pattern '"llocr"|llocr\.app|llocr-project' | ForEach-Object { "$($_.Filename):$($_.LineNumber): $($_.Line.Trim())" }
```

Expected: a short list — `src/main.cpp`, `src/config/SettingsStore.cpp`, `src/config/SecretStore_mac.cpp`, `src/config/SecretStore_linux.cpp`, `src/app/ProjectStore.h`.

- [ ] **Step 3: Configure, build and test**

The same four commands as Task 1, Step 6.

Expected: the build succeeds and ctest reports **76/84 passing — the same 8 pre-existing failures as the baseline, no new one**.

- [ ] **Step 4: Commit**

```powershell
git add -A
git commit -m "refactor: the namespace is gladocr" -m "The qualified prefix and the namespace declaration move in one sweep. No
alias is left behind: the old spelling is gone from the sources."
```

---

### Task 3: The QML module

**Files:**
- Modify: every `src/qml/**/*.qml`, `src/main.cpp`, `src/CMakeLists.txt`
- Modify: **the test files that register QML types under the URI** — 21 files under `tests/`. They call `qmlRegisterSingletonInstance("LLocr", …)` / `qmlRegisterType(…, "LLocr", …)` and read the singletons back with `singletonInstance("LLocr", …)`. If the URI moves and they do not, the QML tests cannot resolve their types and fail.
- Modify: `.github/workflows/ci.yml` (the stale qmllint path)

**Interfaces:**
- Consumes: the target `gladocr` and the module declaration from Task 1.
- Produces: the module URI `GladOCR`, the resource path `qrc:/qt/qml/GladOCR/Main.qml`, and the registration of the C++ singletons under that URI.

- [ ] **Step 1: Sweep the module name**

```powershell
$utf8 = New-Object System.Text.UTF8Encoding $false
$qmlTests = @(git grep -l '"LLocr"' -- tests | Where-Object { $_ -notmatch '\.md$' })
$files = @(git ls-files 'src/qml/*.qml') + @('src/main.cpp', 'src/CMakeLists.txt') + $qmlTests
foreach ($f in $files) {
    $t = [IO.File]::ReadAllText($f)
    $n = $t.Replace('LLocr', 'GladOCR')
    if ($n -ne $t) { [IO.File]::WriteAllText($f, $n, $utf8) }
}
```

Expected: every QML file now reads `import GladOCR`; the 21 test files register their types under `"GladOCR"`; `main.cpp` registers under `"GladOCR"` and loads `qrc:/qt/qml/GladOCR/Main.qml`; `src/CMakeLists.txt` declares `URI GladOCR`.

- [ ] **Step 2: Fix the stale qmllint path in CI**

The QML tree moved to `src/qml` in ADR 176; the CI step still looks in `resources/qml`:

```powershell
$f = '.github/workflows/ci.yml'
$t = [IO.File]::ReadAllText($f)
$t = $t.Replace("find resources/qml -name '*.qml'", "find src/qml -name '*.qml'")
[IO.File]::WriteAllText($f, $t, $utf8)
Select-String -Path $f -Pattern 'find .* -name'
```

Expected: `find src/qml -name '*.qml'`.

- [ ] **Step 3: Verify that no import is left behind**

```powershell
Select-String -Path (git ls-files 'src/qml/*.qml') -Pattern 'import LLocr|LLocr' | ForEach-Object { "$($_.Filename):$($_.LineNumber): $($_.Line.Trim())" }
```

Expected: **no output**.

- [ ] **Step 4: Configure, build and test**

The same four commands as Task 1, Step 6.

Expected: the build succeeds and ctest reports **76/84 passing — the same 8 pre-existing failures as the baseline, no new one**. The QML tests load the module, so a wrong URI fails here.

- [ ] **Step 5: Run the qmllint gate**

```powershell
$env:PATH = 'C:\Qt\6.10.3\msvc2022_64\bin;' + $env:PATH
$qml = Get-ChildItem src\qml -Recurse -Filter *.qml | ForEach-Object { $_.FullName }
& 'C:\Qt\6.10.3\msvc2022_64\bin\qmllint.exe' --max-warnings 0 -I build\win-msvc2022\src $qml
```

Expected: **no output and exit code 0**. The `-I` path points at the generated `qmldir` of the module, which now declares `module GladOCR`.

- [ ] **Step 6: Commit**

```powershell
git add -A
git commit -m "refactor: the QML module is GladOCR" -m "The module URI, the imports and the registration of the C++ singletons move
together. The CI qmllint step looks in src/qml again, where the tree has been
since ADR 176."
```

---

### Task 4: The identity and the shipped data

**Files:**
- Modify: `src/main.cpp`, `src/config/SettingsStore.cpp`, `src/config/SecretStore_win.cpp`, `src/config/SecretStore_mac.cpp`, `src/config/SecretStore_linux.cpp`, `src/app/ProjectStore.h`, `src/app/ProjectStore.cpp`, `src/app/DjVuDocument.cpp`
- Modify: **the C++ files whose user-visible text or diagnostics name the app** — `src/app/DocumentModel.cpp`, `src/runtime/ModelInstallTransaction.cpp`, `src/runtime/ModelRegistry.cpp`, `src/runtime/ModelRegistry.h`, `src/runtime/RuntimeController.cpp`, `src/runtime/RuntimeInstaller.cpp`, `src/runtime/ServerOwner.h`, `src/runtime/SingleInstanceGuard.cpp` («Another LLocr instance is already running», «Model registry is locked by another LLocr instance», …). They are brand text, and the brand moves in this layer.
- Modify: **every file that still carries a `LLOCR_` runtime token** — `src/app/PageOrientation.cpp`, `src/models/OcrModel.cpp`, `tests/mock_llama_server.cpp`, `tests/test_archive_extractor.cpp`, `tests/test_ensure_connection.cpp`, `tests/test_llama_client.cpp`, `tests/test_ocr_models.cpp`, `tests/test_runtime_locator.cpp`, `tests/test_server_process.cpp`, `scripts/measure-memory.sh`, `scripts/measure-webengine-cost.sh`. The mock's knobs (`LLOCR_MOCK_MARKER`, `LLOCR_MOCK_ARGV_FILE`, `LLOCR_MOCK_VERSION_DELAY_MS`, `LLOCR_MOCK_REQUIRE_BEARER`, `LLOCR_MOCK_SYSTEMONE_PROB`, `LLOCR_MOCK_CHAT_REDIRECT`, `LLOCR_MOCK_CHAT_HUGE_BODY`) are read by the mock and written by the tests: **both sides must move in the same layer**, or the knobs stop reaching the server.
- Modify: **the test files that isolate their settings under the old organization** — 16 more files under `tests/`, which set the organization `llocr_test` or `llocr-tests` so their QSettings never touch the app's: `test_availability_presenter.cpp`, `test_launch_profile.cpp`, `test_model_install_transaction.cpp`, `test_model_installer.cpp`, `test_request_profile.cpp`, `test_runtime_installer.cpp`, `test_runtime_lifetime.cpp`, `test_runtime_log.cpp`, `test_runtime_tab_external_qml.cpp`, `test_settings_store.cpp`, `test_settings_window_qml.cpp`, `test_setup_wizard_qml.cpp`, `test_task_connection_tab_qml.cpp`, `test_task_models_table_qml.cpp`, `test_verification_prompts.cpp`, `test_verification_queue.cpp`. The names are arbitrary isolation keys, but the old brand must not survive the rename.
- Modify: `src/qml/Main.qml`, `src/qml/Setup/StepIntro.qml`, `src/qml/Setup/StepWelcome.qml`
- Modify: `resources/i18n/gladocr_ru.ts`, `resources/profiles/models/*.json` (8 files)
- Modify: `tests/test_app_import.cpp`, `tests/test_project_store.cpp`, `tests/testsettings.h`, `tests/test_connection_probe.cpp`, `tests/mock_llama_server.cpp`, `tests/test_launch_config.cpp`, `tests/test_layout.cpp`, `tests/test_decision_model.cpp`
- Modify: **the test files that carry a model alias** — `tests/test_fix_protocol.cpp`, `tests/test_model_preset_catalog.cpp` (and the ones already named above). The aliases in the shipped profiles (`gladocr-layout`, `gladocr-blockrecognition`, `gladocr-decision`, `gladocr-fix`, `gladocr-local`) are what the app sends to the server; the tests that use them must use the same spelling. Two of them (`test_fix_protocol.cpp`, `test_model_preset_catalog.cpp`) build their own synthetic profile, so they would pass either way — but the old brand must not survive the rename.
- Modify: **every remaining tracked file that carries the old brand and belongs to no other layer** — `src/core/LlamaClient.cpp`, `src/app/ProjectController.h`, `tests/decision_pair_dump.cpp`, `tests/candidate_render_dump.cpp`, `tests/remedy_crop_dump.cpp`, `tests/test_secret_store.cpp`, `resources/icons/gladocr.desktop.in` (its `Name=LLM OCR`). Find them by content, not by a hand-written list: `git grep -l -i 'llocr' -- src tests resources scripts OCRtest`.
- Modify: `scripts/reset-settings-windows.bat`, `scripts/reset-settings-macos.sh`, `scripts/reset-settings-linux.sh`, `scripts/macos-dev-sign.sh`, `scripts/measure-memory.sh`, `scripts/run-macos.sh`, `scripts/measure-webengine-cost.sh`, `scripts/fetch-vditor-dist.sh`
- Modify: `OCRtest/decision_models/score_pairs.py`, `OCRtest/decision_models/thresholds.py`

**Interfaces:**
- Consumes: the namespace from Task 2, the module from Task 3.
- Produces: organization `gladocr`, application `GladOCR`; the secret-store service `org.gladocr.app`; the credential target `GladOCR:<id>`; the project suffix `.gladocr`; the format marker `gladocr-project`; the aliases `gladocr-layout`, `gladocr-blockrecognition`, `gladocr-decision`, `gladocr-fix`, `gladocr-local`; the brand «GladOCR».

- [ ] **Step 1: Sweep the identity (rules 1–6)**

```powershell
$utf8 = New-Object System.Text.UTF8Encoding $false
$files = @(
    'src/main.cpp'
    'src/config/SettingsStore.cpp'
    'src/config/SecretStore_win.cpp'
    'src/config/SecretStore_mac.cpp'
    'src/config/SecretStore_linux.cpp'
    'src/app/ProjectStore.h'
    'src/app/ProjectStore.cpp'
    'src/app/DjVuDocument.cpp'
    'src/app/DocumentModel.cpp'
    'src/app/PageOrientation.cpp'
    'src/models/OcrModel.cpp'
    'src/runtime/ModelInstallTransaction.cpp'
    'src/runtime/ModelRegistry.cpp'
    'src/runtime/ModelRegistry.h'
    'src/runtime/RuntimeController.cpp'
    'src/runtime/RuntimeInstaller.cpp'
    'src/runtime/ServerOwner.h'
    'src/runtime/SingleInstanceGuard.cpp'
    'src/qml/Main.qml'
    'src/qml/Setup/StepIntro.qml'
    'src/qml/Setup/StepWelcome.qml'
    'resources/i18n/gladocr_ru.ts'
    'tests/test_app_import.cpp'
    'tests/test_project_store.cpp'
    'tests/testsettings.h'
    'tests/test_connection_probe.cpp'
    'tests/mock_llama_server.cpp'
    'tests/test_launch_config.cpp'
    'tests/test_layout.cpp'
    'tests/test_decision_model.cpp'
    'tests/test_archive_extractor.cpp'
    'tests/test_ensure_connection.cpp'
    'tests/test_llama_client.cpp'
    'tests/test_ocr_models.cpp'
    'tests/test_runtime_locator.cpp'
    'tests/test_server_process.cpp'
    'tests/test_availability_presenter.cpp'
    'tests/test_launch_profile.cpp'
    'tests/test_model_install_transaction.cpp'
    'tests/test_model_installer.cpp'
    'tests/test_request_profile.cpp'
    'tests/test_runtime_installer.cpp'
    'tests/test_runtime_lifetime.cpp'
    'tests/test_runtime_log.cpp'
    'tests/test_runtime_tab_external_qml.cpp'
    'tests/test_settings_store.cpp'
    'tests/test_settings_window_qml.cpp'
    'tests/test_setup_wizard_qml.cpp'
    'tests/test_task_connection_tab_qml.cpp'
    'tests/test_task_models_table_qml.cpp'
    'tests/test_verification_prompts.cpp'
    'tests/test_verification_queue.cpp'
    'tests/test_fix_protocol.cpp'
    'tests/test_model_preset_catalog.cpp'
    'scripts/reset-settings-windows.bat'
    'scripts/reset-settings-macos.sh'
    'scripts/reset-settings-linux.sh'
    'scripts/macos-dev-sign.sh'
    'scripts/measure-memory.sh'
    'scripts/measure-webengine-cost.sh'
    'scripts/run-macos.sh'
    'scripts/fetch-vditor-dist.sh'
    'OCRtest/decision_models/score_pairs.py'
    'OCRtest/decision_models/thresholds.py'
) + (git ls-files 'resources/profiles/models/*.json')
foreach ($f in $files) {
    $t = [IO.File]::ReadAllText($f)
    $n = $t.Replace('LLOCR_', 'GLADOCR_').Replace('llocr_llocr_', 'gladocr_gladocr_').Replace('llocr_', 'gladocr_').Replace('LLocr', 'GladOCR').Replace('llocr', 'gladocr').Replace('LLM OCR', 'GladOCR')
    if ($n -ne $t) { [IO.File]::WriteAllText($f, $n, $utf8) }
}
```

Expected: `setOrganizationName("gladocr")`, `setApplicationName("GladOCR")`, `org.gladocr.app`, `GladOCR:<id>`, `L"GladOCR"`, `kFormatId{"gladocr-project"}`, `defaultSuffix: "gladocr"`, `qsTr("GladOCR project (*.gladocr)")`, `qsTr("Welcome to GladOCR")`, and the aliases `gladocr-layout` / `gladocr-blockrecognition` / `gladocr-decision` / `gladocr-fix` / `gladocr-local` in the shipped profiles.

- [ ] **Step 2: Fix the two English sentences the sweep cannot get right**

The sweep turns «is not an LLocr project.» into «is not an GladOCR project.». The article and the translation catalog must match the source string exactly, or `lrelease` leaves the string untranslated:

```powershell
$f = 'src/app/ProjectStore.cpp'
$t = [IO.File]::ReadAllText($f)
$t = $t.Replace('%1 is not an GladOCR project.', '%1 is not a GladOCR project.')
[IO.File]::WriteAllText($f, $t, $utf8)

$f = 'resources/i18n/gladocr_ru.ts'
$t = [IO.File]::ReadAllText($f)
$t = $t.Replace('%1 is not an GladOCR project.', '%1 is not a GladOCR project.')
[IO.File]::WriteAllText($f, $t, $utf8)
```

Expected: the source string is `%1 is not a GladOCR project.` in both files, and the Russian translation is `%1 не является проектом GladOCR`.

- [ ] **Step 3: Make the settings-reset scripts clean the old location too**

The user's data from the old identity is still on disk, so a reset must remove both. Three scripts, three shapes — the two shell scripts need a loop that iterates over two organizations, which is a structural change, so **edit those two by hand** rather than by substitution.

**`scripts/reset-settings-windows.bat`** — after the sweep it reads `set ORG=gladocr` and keys four loops on `%ORG%`. Give it the old organization back and loop over both:

```powershell
$f = 'scripts/reset-settings-windows.bat'
$t = [IO.File]::ReadAllText($f)
$t = $t.Replace('set ORG=gladocr', "set ORG=gladocr`r`nset OLDORG=llocr")
$t = $t.Replace('for %%K in ("%ORG%" "%ORG%_test" "%ORG%-test" "%ORG%-tests") do (', 'for %%O in ("%ORG%" "%OLDORG%") do for %%K in ("%%~O" "%%~O_test" "%%~O-test" "%%~O-tests") do (')
$t = $t.Replace('for /D %%D in ("%APPDATA%\%ORG%*") do echo   %%D', 'for %%O in ("%ORG%" "%OLDORG%") do for /D %%D in ("%APPDATA%\%%~O*") do echo   %%D')
$t = $t.Replace('for /D %%D in ("%LOCALAPPDATA%\%ORG%*") do echo   %%D', 'for %%O in ("%ORG%" "%OLDORG%") do for /D %%D in ("%LOCALAPPDATA%\%%~O*") do echo   %%D')
$t = $t.Replace('for %%D in ("%APPDATA%" "%LOCALAPPDATA%") do (' + "`r`n" + '    for /D %%D2 in ("%%~D\%ORG%*") do (', 'for %%D in ("%APPDATA%" "%LOCALAPPDATA%") do for %%O in ("%ORG%" "%OLDORG%") do (' + "`r`n" + '    for /D %%D2 in ("%%~D\%%~O*") do (')
[IO.File]::WriteAllText($f, $t, $utf8)
```

**`scripts/reset-settings-macos.sh`** — by hand. Three regions:

1. after the sweep it reads `ORG="gladocr"`; make it
   ```sh
   ORG="gladocr"
   OLD_ORG="llocr"
   ```
2. the running-process check becomes
   ```sh
   if pgrep -x "$ORG" >/dev/null 2>&1 || pgrep -x "$OLD_ORG" >/dev/null 2>&1; then
   ```
3. the `TARGETS` block becomes — note the loop now runs over both organizations, so the two hardcoded globs lose their fixed name and use `$org`:
   ```sh
   TARGETS=""
   for org in "$ORG" "$OLD_ORG"; do
       for path in "$LIB/Application Support/$org"* \
                   "$LIB/Caches/$org"* \
                   "$LIB/WebKit/$org"* \
                   "$LIB/HTTPStorages/$org"* \
                   "$LIB/Saved Application State/"*"$org"*.savedState \
                   "$LIB/Preferences/"*"$org"*.plist
       do
           [ -e "$path" ] || continue
           TARGETS="$TARGETS$path
   "
       done
   done
   ```
4. the defaults-domain grep — after the sweep it reads `grep -i gladocr || true`; make it match both:
   ```sh
   domain_list=$(defaults domains | tr ',' '\n' | sed 's/^[[:space:]]*//' | grep -iE 'llocr|gladocr' || true)
   ```

**`scripts/reset-settings-linux.sh`** — by hand, the same three regions:

1. ```sh
   ORG="gladocr"
   OLD_ORG="llocr"
   ```
2. ```sh
   if pgrep -x "$ORG" >/dev/null 2>&1 || pgrep -x "$OLD_ORG" >/dev/null 2>&1; then
   ```
3. ```sh
   TARGETS=""
   for org in "$ORG" "$OLD_ORG"; do
       for path in "$CONFIG_DIR/$org"* \
                   "$DATA_DIR/$org"* \
                   "$CACHE_DIR/$org"* \
                   "$STATE_DIR/$org"*
       do
           [ -e "$path" ] || continue
           TARGETS="$TARGETS$path
   "
       done
   done
   ```

Expected: each script removes both the new and the old location, and the macOS domain glob matches `llocr` and `gladocr`. Keep CRLF line endings in all three files.

- [ ] **Step 4: Verify the identity**

```powershell
Select-String -Path 'src/main.cpp','src/config/SettingsStore.cpp','src/config/SecretStore_win.cpp','src/config/SecretStore_mac.cpp','src/config/SecretStore_linux.cpp','src/app/ProjectStore.h','src/app/DjVuDocument.cpp' -Pattern 'llocr|LLocr|LLM OCR' -CaseSensitive:$false | ForEach-Object { "$($_.Filename):$($_.LineNumber): $($_.Line.Trim())" }
```

Expected: **no output** — the identity carries the new name only.

Then check the whole tree, not just the files the list names:

```powershell
git grep -n -i 'llocr' -- src tests resources scripts OCRtest
```

Expected: **only the deliberate old-location references** — the three reset scripts naming the organization they clean (`OLDORG=llocr`, `OLD_ORG="llocr"`, and the macOS domain glob `grep -iE 'llocr|gladocr'`), plus `tests/fixtures/djvu/README.md`, which the documents layer owns. Everything else — every `LLOCR_` token, every `llocr` token and every `LLocr` token in the code, the shipped data and the scripts — is gone.

The sweep set is not a hand-written list: a file that carries the old brand and belongs to no other layer is swept with the same rules.

- [ ] **Step 5: Configure, build and test**

The same four commands as Task 1, Step 6.

Expected: the build succeeds and ctest reports **76/84 passing — the same 8 pre-existing failures as the baseline, no new one**. The settings-store test, the secret-store test and the project-store test are the ones that cover this layer.

- [ ] **Step 6: Check the translation catalog**

```powershell
$env:PATH = 'C:\Qt\6.10.3\msvc2022_64\bin;' + $env:PATH
& 'C:\Qt\6.10.3\msvc2022_64\bin\lrelease.exe' 'resources\i18n\gladocr_ru.ts' -qm 'build\gladocr_ru.qm'
Select-String -Path 'resources/i18n/gladocr_ru.ts' -Pattern 'type="unfinished"' | Measure-Object | Select-Object -ExpandProperty Count
```

Expected: `lrelease` reports no unfinished translations. The catalog's own `type="unfinished"` markers are a different count — **29, unchanged from HEAD**: they are pre-existing untranslated entries that are not brand strings, and `lupdate` owns them. A count other than 29 means this layer changed a translation.

- [ ] **Step 7: Commit**

```powershell
git add -A
git commit -m "feat: the application identifies itself as GladOCR" -m "The organization, the application name, the three secret-store backends, the
project file extension and the interface brand carry the new name. The
settings-reset scripts remove the old location as well, so the data the
previous identity left behind does not survive the reset."
```

---

### Task 5: The documents and the ADR

**Files:**
- Modify: `README.md`, `README.ru.md`, `AGENTS.md`, `THIRD_PARTY_NOTICES.md`
- Modify: every file under `docs/`, except the two files listed under "Do not sweep"
- Modify: `tests/fixtures/djvu/README.md` — the last markdown outside `docs/` that names the old project
- Modify: `archive/README.md` (a note — **not** a sweep)

**Interfaces:**
- Consumes: every layer above.
- Produces: the documentation that describes the renamed project, and ADR 355.

**Do not sweep** (they name the old project on purpose — they are the record of the rename):

- `docs/superpowers/specs/2026-12-02-gladocr-rename-design.md`
- `docs/superpowers/specs/2026-12-02-gladocr-rename-design.ru.md`
- `docs/superpowers/plans/2026-12-02-gladocr-rename.md` (this file)

- [ ] **Step 1: Sweep the documents**

```powershell
$utf8 = New-Object System.Text.UTF8Encoding $false
$skip = @(
    'docs/superpowers/specs/2026-12-02-gladocr-rename-design.md'
    'docs/superpowers/specs/2026-12-02-gladocr-rename-design.ru.md'
    'docs/superpowers/plans/2026-12-02-gladocr-rename.md'
)
$files = @(git ls-files 'README.md' 'README.ru.md' 'AGENTS.md' 'THIRD_PARTY_NOTICES.md' 'docs/*' 'tests/fixtures/djvu/README.md') | Where-Object { $skip -notcontains $_ }
foreach ($f in $files) {
    $t = [IO.File]::ReadAllText($f)
    $n = $t.Replace('LLOCR_', 'GLADOCR_').Replace('llocr_llocr_', 'gladocr_gladocr_').Replace('llocr_', 'gladocr_').Replace('LLocr', 'GladOCR').Replace('llocr', 'gladocr').Replace('LLM OCR', 'GladOCR')
    if ($n -ne $t) { [IO.File]::WriteAllText($f, $n, $utf8) }
}
```

Expected: `README.md` and `README.ru.md` describe GladOCR, `AGENTS.md` names the new targets and the new build layout, and the 19 bilingual documents under `docs/` keep their pairs in step — the English file and its `.ru.md` mirror move together because the same rules apply to both.

- [ ] **Step 2: Check that the bilingual pairs stayed in step**

```powershell
foreach ($f in (git ls-files 'docs/*.md')) {
    if ($f -match '\.ru\.md$') { continue }
    $ru = $f -replace '\.md$', '.ru.md'
    if (-not (Test-Path $ru)) { "MISSING MIRROR: $f" }
}
```

Expected: **no output** — every English document still has its Russian mirror.

- [ ] **Step 3: Add ADR 355 to the glossary**

The ADR goes at the end of the «Stack & build» group in `docs/07-glossary.md` (the group ends before the `### Runtime & install` heading):

```markdown
- **355.** The project is GladOCR. The name was in six layers at once — the
  repository, the build, the C++ namespace, the QML module, the application
  identity and the assets — and they all move together: the project is
  `GladOCR`, the executable is `gladocr`, the namespace is `gladocr`, the QML
  module is `GladOCR`, the application is the organization `gladocr` and the
  application `GladOCR`, and the secret store knows it as `org.gladocr.app`.
  The break is clean: the new identity does not read the old one, so the
  settings move, the stored API keys are entered again, the data directory
  moves with them (the installed runtime and the downloaded models are not
  found under the new name), and the project file is written and expected as
  `.gladocr` with the marker `gladocr-project`. The archive is not moved: it
  is a frozen snapshot of what was cut (ADR 251), and its old names are the
  historical record. The history is not rewritten either.
```

Insert the block with CRLF line endings, at the end of the «Stack & build» group — between the last entry of that group and the `### Runtime & install` heading.

- [ ] **Step 4: Note the archive in its README**

Append to `archive/README.md`:

```markdown
> The names inside this archive are the ones the files carried when they were
> cut. The project they belonged to is now GladOCR (ADR 355); the archive is a
> frozen snapshot and is not rewritten.
```

Append the three lines with CRLF line endings.

- [ ] **Step 5: Verify the documentation**

```powershell
Select-String -Path (git ls-files 'docs/*' 'README.md' 'README.ru.md' 'AGENTS.md' 'THIRD_PARTY_NOTICES.md') -Pattern 'llocr|LLocr|LLM OCR' -CaseSensitive:$false | Where-Object { $_.Path -notmatch 'gladocr-rename' -and $_.Path -notmatch 'gladocr-rename-design' } | ForEach-Object { "$($_.Filename):$($_.LineNumber): $($_.Line.Trim())" }
```

Expected: **no output** outside the three excluded files.

- [ ] **Step 6: Commit**

```powershell
git add -A
git commit -m "docs: the project is GladOCR" -m "The documents, the agent instructions and the third-party notices carry the new
name. ADR 355 records the decision: the six layers move together, the break
is clean, and the archive and the history stay where they are."
```

---

### Task 6: The repository and the folder

**Files:**
- Modify: `.git/config` (the remote URL)
- Move: `C:\Users\gladskih\Documents\GitHub\LLocr` → `C:\Users\gladskih\Documents\GitHub\GladOCR`

**Interfaces:**
- Consumes: the six commits above.
- Produces: the repository `gladskikhda/GladOCR` and the local folder `…\GitHub\GladOCR`.

- [ ] **Step 1: The owner renames the repository on GitHub**

`gh` is not installed on this machine, so the rename is done in the web interface: **Settings → General → Repository name → Rename → Rename repository**. GitHub keeps redirecting the old URL, so the existing clones keep working.

Expected: the repository page reads `gladskikhda/GladOCR`.

- [ ] **Step 2: Point the remote at the new name**

```powershell
git remote set-url origin https://github.com/gladskikhda/GladOCR.git
git remote -v
```

Expected: `origin  https://github.com/gladskikhda/GladOCR.git (fetch)` and the same for push.

- [ ] **Step 3: Move the local folder**

The folder is the working directory of this session, so the move runs from the parent and the shell's location does not follow it:

```powershell
Set-Location C:\Users\gladskih\Documents\GitHub
Rename-Item -Path 'LLocr' -NewName 'GladOCR'
Set-Location C:\Users\gladskih\Documents\GitHub\GladOCR
git status --short
git log --oneline -1
```

Expected: the folder `GladOCR` exists, `git status` is clean, and the last commit is `docs: the project is GladOCR`.

If Windows refuses the rename because a handle is open (the editor, an Explorer window, the build tree), close them and repeat the command.

- [ ] **Step 4: Reconfigure the build tree**

The CMake cache holds the old absolute paths, so the tree is built once more from scratch:

```powershell
Remove-Item -Recurse -Force build\win-msvc2022
Import-Module 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\Microsoft.VisualStudio.DevShell.dll'
Enter-VsDevShell -VsInstallPath 'C:\Program Files\Microsoft Visual Studio\2022\Community' -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
$env:PATH = 'C:\Qt\6.10.3\msvc2022_64\bin;' + $env:PATH
$cmake = 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$ctest = 'C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe'
& $cmake --preset dev-win
if ($LASTEXITCODE -ne 0) { throw "configure failed" }
& $cmake --build --preset dev-win
if ($LASTEXITCODE -ne 0) { throw "build failed" }
& $ctest --test-dir build\win-msvc2022 -j 4
```

Expected: the build succeeds and ctest reports **76/84 passing — the same 8 pre-existing failures as the baseline, no new one**. The build tree is reusable from here on.

- [ ] **Step 5: Push the rename**

```powershell
git push origin main
```

Expected: the push reaches `gladskikhda/GladOCR`. The old URL redirects, so the history is continuous.

---

## Self-review

- **Spec coverage.** Every item of the design's vocabulary table is covered: the build (Task 1), the namespace (Task 2), the QML module (Task 3), the identity and the project format (Task 4), the documents and the ADR (Task 5), the repository and the folder (Task 6). The archive stays frozen (Task 5, Step 4). The history is not rewritten (no task touches it). The consequences of the clean break are documented, not silently absorbed.
- **Placeholder scan.** Every step carries a command, an expected result or an exact text to insert. The three hand-written texts — ADR 355, the archive note and the two corrected sentences — are given verbatim.
- **Type consistency.** The names produced by Task 1 (`gladocr`, `gladocr_core` … `gladocr_app`, `GLADOCR_*`, `gladocr_add_profile_resources()`, `gladocr_gladocr_translations`) are the names Task 4's `tests/CMakeLists.txt` links against; the module URI `GladOCR` produced by Task 3 is the URI Task 4's QML files import.
- **One deviation from the design note, stated on purpose.** The design says the project format itself does not change and only the extension moves. The marker inside the file (`llocr-project` → `gladocr-project`) *is* renamed, because the clean break means no old project is opened any more and a new file should not carry the old brand. The schema version stays `2`: the structure is identical.
