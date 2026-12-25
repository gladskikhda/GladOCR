# 06. Development Environment and Distribution

## Tooling
| Area             | Tool                                        | Status |
| ---------------- | ------------------------------------------- | ------ |
| Build system     | CMake                                       | ✅ used |
| Version control  | Git + GitHub/GitLab                         | ✅ used |
| CI/CD            | GitHub Actions (`.github/workflows/ci.yml`) — `clang-format` gate on every push, full matrix on `workflow_dispatch` (**pending the Qt 6.10.3 provisioning step**); the same sequence runs locally via `scripts/check.sh` | 🟡 |
| C++ dependencies | vcpkg — **Windows only**, provides ZLIB (`x64-windows`); not used on the macOS build | 🟡 |
| Formatting       | clang-format                                          | ✅ used |
| Tests            | Qt Test (unit tests in `tests/`)                      | ✅ done |

> **Build note:** reuse the existing `build/` (Unix Makefiles,
> `CMAKE_PREFIX_PATH=~/Qt/6.10.3/macos`); `VCPKG_ROOT` is unset and vcpkg does
> not participate in the macOS build. `scripts/check.sh` wraps the whole
> verification (configure → build → `ctest` → clang-format → `qmllint`) and is
> what CI runs. CI itself is two tiers (ADR 121): a Qt-free `clang-format` gate
> on every push, and the full matrix on `workflow_dispatch` only — the hosted
> runners have no Qt and the provisioning step is still `TODO(provision-qt)`.
> The Qt **6.10.3** this project builds against is an official online-installer
> build (`qt.qt6.6103.clang_64` + `extensions.qtwebengine.6103` in
> `~/Qt/components.xml`), not a custom one, so that step can use
> `jurplel/install-qt-action` (aqtinstall) — the per-host recipe is in the
> workflow header.
>
> **QML is a real module** (`qt_add_qml_module` in `src/CMakeLists.txt`,
> ADR 101): the file list is globbed with `CONFIGURE_DEPENDS` (no more 49-line
> manual list), the files are compiled by `qmlcachegen` and addressed as
> `qrc:/qt/qml/GladOCR/…`. The two QML singletons (`Theme`, `BlockNames`) need
> `QT_QML_SINGLETON_TYPE` set in CMake *and* `pragma Singleton` in the file —
> without the property the generated `qmldir` lists them as ordinary component
> types and every `Theme.accent` reads `undefined` at runtime. `BlockNames` lives
> in the module root rather than in `Common/` because `qmllint` resolves a
> singleton through the nearest `qmldir` and the generated `Common/qmldir` does
> not declare it.
>
> **The C++ singletons are still registered by hand** in `main.cpp`
> (`qmlRegisterSingletonInstance`): making them module types needs `create()`
> factories (and the objects outlive the engine), and the classes have no
> default constructor for `qmltyperegistrar` to call. Consequently
> `qmllint` cannot see them, and `.qmllint.ini` documents which warning
> categories are unreliable because of it (`UnusedImports`).
>
> **On Windows** vcpkg **does** participate: the Qt Creator MSVC2022 kit sets
> the vcpkg toolchain (`C:/vcpkg`, triplet `x64-windows`), which provides
> **ZLIB** for `find_package(ZLIB REQUIRED)` — see the Windows build section
> below and `THIRD_PARTY_NOTICES.md`.
>
> **macOS: keep one Qt version in the process.** Qt 6 embeds its version into
> private symbols (`QtPrivate_6_10_3` …); if a process ends up with Qt
> frameworks from two different installs it dies at startup with
> `Symbol not found: __ZN14QObjectPrivateC2E16QtPrivate_<ver>`. Trigger: the
> launch env's `DYLD_FRAMEWORK_PATH` lists `/opt/homebrew/lib` (Homebrew Qt,
> `QtCore.framework` → `Cellar/qtbase/<ver>`) BEFORE the installed Qt's dirs.
> dyld searches that variable **first** for any name containing `.framework` —
> it beats `LC_RPATH` and even absolute references (verified), so no
> binary-side rewrite can help. Qt Creator puts such a `DYLD_FRAMEWORK_PATH`
> into the launch environment of the process it starts through `disclaim`
> (Creator manages its own `_QTC_DYLD_*` variables itself).
>   1. **Dev-build launcher (this repo, automatic):** `src/CMakeLists.txt` adds a
>      POST_BUILD step (non-bundle macOS) that turns the build output `bin/gladocr`
>      into the launcher built from `scripts/gladocr-launcher.cpp`: it re-execs
>      the real binary (`bin/gladocr.real`, kept beside it) with
>      `DYLD_FRAMEWORK_PATH` and `DYLD_LIBRARY_PATH` removed. dyld of that child
>      then resolves Qt 6.10.3 via the binary's `LC_RPATH`, so Run from Qt
>      Creator just works. The launcher is a Mach-O executable and not a shell
>      script: a process started through `disclaim` may not exec an interpreted
>      file, so a script wrapper fails with `Operation not permitted` (exit 126)
>      before the app starts (ADR 359). Re-created on every build.
>   2. **Terminal**: `scripts/run-macos.sh` does the same (`env -u …`). The app
>      prints the actually-loaded QtCore at startup (`runtime Qt: <ver> <libs
>      path>`), so any mixing regression is visible instantly.
>   3. **Release**: hardened `.app` bundle (`-DGLADOCR_MACOS_APP_BUNDLE=ON` +
>      `cmake --install`); macdeployqt copies the frameworks into the bundle
>      (install names rewritten) and the hardened runtime strips `DYLD_*`.
>   Setting `DYLD_FRAMEWORK_PATH` in Qt Creator project/kit env does NOT help:
>   Creator manages the `_QTC_*` variables itself and ignores the plain name.
>   CMake also fails the configure step if Qt6 modules resolve from different
>   installs (defense-in-depth).

## Distribution — ⬜ not started
| OS      | Format             | Tool                            |
| ------- | ------------------ | ------------------------------- |
| Windows | .exe installer     | Inno Setup / NSIS + windeployqt |
| macOS   | .dmg (signed)      | macdeployqt                     |
| Linux   | AppImage / Flatpak | linuxdeployqt / flatpak-builder |

## Environment dependencies
- Qt6 (incl. **Qt PDF**, **Qt WebEngine**, **Qt Positioning**, **Qt WebChannel**,
  and **Qt LinguistTools** modules), a C++ compiler. **On Windows the compiler must be MSVC 2022 64-bit
  (kit “Desktop Qt 6.10.3 MSVC2022 64bit”); the MinGW Qt build does not ship
  the Qt WebEngine module** (see ADR 54). On macOS/Linux Clang/GCC work too.
- **DjVuLibre development headers and native library** — optional; enables
  DjVu input. Without it the build succeeds and opening `.djvu` files reports
  an actionable error at runtime (ADR 69; see below).
- Pandoc — for DOCX/PDF export (external dependency, optionally bundled).
- Python 3.x — for the helper scripts in `scripts/` (see
  [Developer helper scripts](#developer-helper-scripts) below); the RAG
  service itself is deferred (ADR 6).
- **Local runtime & models need none of the above**: llama.cpp downloads
  (GitHub Releases), Hugging Face GGUF downloads, ZIP + `.tar.gz` extraction
  (zlib) and the HTTP client are all embedded in the app — no external
  Python and no extra native tools required.

## DjVuLibre (optional, enables DjVu input)

DjVu input uses the **DjVuLibre C decoding API**, not a command-line converter.
GladOCR CMake does **not** fetch, clone, build or install DjVuLibre. When the
dependency is absent (or incompletely configured), CMake prints a **warning**
and builds **without** DjVu support: `DjVuDocument.cpp` and the DjVu paths of
`DocumentModel` are compiled out, `test_djvu_document` and `test_app_import`
are skipped, and opening a `.djvu` file in the app reports an error advising
how to enable support (ADR 69; the ADR 65 hard requirement is superseded).
Pass `-DGLADOCR_WITH_DJVU=OFF` to skip the discovery and the warning explicitly.
On Windows the repository builds the library itself — see "Windows: prepare a
native MSVC x64 dependency" below.

### macOS and Linux

Use your system's maintained development package. Examples:

```sh
# macOS / Homebrew
brew install djvulibre pkg-config

# Debian / Ubuntu
sudo apt install libdjvulibre-dev pkg-config

# Check the actual module name (not "djvulibre" or "libdjvu")
pkg-config --modversion ddjvuapi
pkg-config --cflags --libs ddjvuapi
```

On Unix, root CMake first tries `pkg_check_modules(... IMPORTED_TARGET
 ddjvuapi)` and exposes it as `DjVuLibre::DjVuLibre`. A custom prefix can be
made visible through `PKG_CONFIG_PATH` (the directory containing
`ddjvuapi.pc`). Alternatively set `DJVULIBRE_ROOT` or the explicit paths below
to bypass pkg-config. Keep the architecture consistent with Qt (notably
arm64 vs x86_64 Homebrew on macOS).

For a separate source build, upstream documents `./configure`, `make`,
`make install` for release archives; Git checkouts use `./autogen.sh` instead
of `./configure` and require Autotools. Set `--prefix` to a local dependency
installation directory and expose that installation to GladOCR afterwards.
JPEG supports the uncommon JPEG-encoded DjVu files; TIFF is used by some
upstream utilities. Follow the prerequisites for the exact upstream release.
Prefer shared-library builds; the raw-library fallback does not infer static
archive dependencies or Windows static-link API definitions.

### Windows: prepare a native MSVC x64 dependency

**Do not run `vcpkg install djvulibre` or assume a `libdjvu` port.** On
2026-09-17 both the `djvulibre/portfile.cmake` URL reported for this task and
the fetched `libdjvu/portfile.cmake` / `libdjvu/vcpkg.json` paths under
`microsoft/vcpkg/master/ports` returned 404. vcpkg remains the documented
source of zlib, not a verified DjVuLibre installation route.

The project builds the library itself: upstream ships no CMake build and its
Visual Studio solution is **Win32 only**, so neither can produce the x64 MSVC
library the application links against. `scripts/djvulibre/CMakeLists.txt` is a
CMake wrapper around the upstream sources, and one command builds and installs
them:

```bat
powershell -ExecutionPolicy Bypass -File scripts\bootstrap-djvu-windows.ps1
```

It fetches the pinned upstream release (`release.3.5.30` of the canonical
[SourceForge repository](https://git.code.sf.net/p/djvu/djvulibre-git)), builds
the library with MSVC x64 in Debug and Release, and installs it into
`build/deps/djvulibre-msvc-x64` — the prefix the project looks for on its
own:

```text
build/deps/djvulibre-msvc-x64/include/libdjvu/ddjvuapi.h
build/deps/djvulibre-msvc-x64/lib/Debug/djvulibre.lib
build/deps/djvulibre-msvc-x64/lib/Release/djvulibre.lib
build/deps/djvulibre-msvc-x64/bin/Debug/djvulibre.dll
build/deps/djvulibre-msvc-x64/bin/Release/djvulibre.dll
```

The JPEG decoder comes from libjpeg-turbo, which the vcpkg manifest in
`scripts/djvulibre/` installs; without it the library cannot decode the
JPEG-compressed pages of a scanned document. The library itself needs no
zlib — the BZZ chunk codec it uses is part of the sources.

`scripts/bootstrap-windows.ps1` calls this step, so a clean checkout gets
DjVu input support from the same one command that installs zlib. Pass
`-SkipDjvu` to leave it out.

A dependency prepared elsewhere still works: point `DJVULIBRE_ROOT` at it (or
at the `DJVULIBRE_*` variables below). Do not use a 32-bit or MinGW library
with this application's MSVC x64 Qt kit.

### CMake discovery and overrides

The following cache variables are understood on every platform:

| Variable | Meaning |
| --- | --- |
| `GLADOCR_WITH_DJVU` | Build option (default `ON`): look for DjVuLibre and enable DjVu input; automatic degradation with a warning when the dependency is absent. `OFF` skips discovery entirely |
| `DJVULIBRE_ROOT` | Optional dependency prefix; also bypasses Unix pkg-config |
| `DJVULIBRE_INCLUDE_DIR` | Directory **containing** `libdjvu/ddjvuapi.h`, not the `libdjvu` directory itself; the upstream source root is valid |
| `DJVULIBRE_LIBRARY_RELEASE` | Full Release library path (`.lib` import library on Windows) |
| `DJVULIBRE_LIBRARY_DEBUG` | Full Debug library path, in a separate directory if the filename is identical |
| `DJVULIBRE_DLL_RELEASE` / `DJVULIBRE_DLL_DEBUG` | Windows DLL matching the corresponding import library; override if automatic discovery fails |

Fallback discovery searches for `djvulibre` / `libdjvulibre` in `lib`,
`lib64`, `Release`, or `lib/Release`; Debug discovery looks under
`debug/lib`, `Debug`, or `lib/Debug` in the supplied root/prefixes and also
accepts a `d` suffix. For nonstandard layouts use the explicit variables.
Both configurations are preserved when present; RelWithDebInfo and MinSizeRel
use Release. If only one library is found it is used for all configurations
and CMake prints that choice. Supplying both matching builds is preferable.
Cached paths must be updated/cleared when switching dependency installations.

Example **staged layout** (create it from your own x64 build; these files
are not installed by GladOCR or assumed to exist):

```text
C:/deps/djvulibre/include/libdjvu/ddjvuapi.h
C:/deps/djvulibre/lib/libdjvulibre.lib
C:/deps/djvulibre/debug/lib/libdjvulibre.lib
C:/deps/djvulibre/bin/libdjvulibre.dll
C:/deps/djvulibre/debug/bin/libdjvulibre.dll
```

With that layout, add `-DDJVULIBRE_ROOT=C:/deps/djvulibre` in Qt Creator's
CMake arguments and regenerate the existing tree. To specify each file
instead (from the repository root, after staging the files):

```bat
cmake -S . -B build/Desktop_Qt_6_10_3_MSVC2022_64bit_Debug ^
  -DDJVULIBRE_INCLUDE_DIR=C:/deps/djvulibre/include ^
  -DDJVULIBRE_LIBRARY_RELEASE=C:/deps/djvulibre/lib/libdjvulibre.lib ^
  -DDJVULIBRE_LIBRARY_DEBUG=C:/deps/djvulibre/debug/lib/libdjvulibre.lib
```

### Runtime deployment and validation

On Windows, building `gladocr` copies the matching DjVuLibre DLL beside the
executable after linking (`copy_if_different`). Debug uses the Debug DLL;
Release/RelWithDebInfo/MinSizeRel use Release, with the same single-library
fallback as linking. DLL discovery checks the import-library directory and
nearby `bin` directories, plus `DJVULIBRE_ROOT` layouts `bin/Debug`,
`bin/Release`, `debug/bin`, `bin`, `Debug` and `Release`. Override
`DJVULIBRE_DLL_DEBUG` / `DJVULIBRE_DLL_RELEASE` for other layouts. A missing
DLL disables DjVu input support with a warning (the DLL copy step is then
omitted); it is no longer a configure error (ADR 69).

`djvulibre.dll` imports the JPEG runtime of libjpeg-turbo, so that DLL travels
with it: the build installs it into the prefix (`bin/<config>/jpeg62.dll`),
looks for it next to the DjVuLibre DLL and copies it beside the executable the
same way.

Qt DLLs and any additional dynamic dependencies of DjVuLibre still need to
be deployed or available on `PATH`. Tests built without building `gladocr`
still need the DjVuLibre DLL on `PATH` or beside their executable. With the
example staged layout, for a Debug build use:

```bat
set PATH=C:\deps\djvulibre\debug\bin;C:\Qt\6.10.3\msvc2022_64\bin;%PATH%
```

Use `C:\deps\djvulibre\bin` for Release (also for Debug if using only a Release
library). Do not mix Debug/Release DLLs with the same basename on `PATH`.
For packaged macOS/Linux builds, include the shared library and its runtime
closure and fix install names/RPATH as needed; do not assume `windeployqt` or
`macdeployqt` alone packages DjVuLibre. Include the notices/license and meet
GPL corresponding-source obligations for the exact shipped version and any
patches; see `THIRD_PARTY_NOTICES.md`.

After dependency preparation, regenerate the existing build, then build
`gladocr`, `test_document_model`,
and `test_djvu_document`. The DjVu-dependent targets (`test_djvu_document`,
`test_app_import`) only exist when DjVu support is enabled. For example, in
the MSVC environment:

```bat
cmake --build build/Desktop_Qt_6_10_3_MSVC2022_64bit_Debug --target gladocr test_document_model test_djvu_document
ctest --test-dir build/Desktop_Qt_6_10_3_MSVC2022_64bit_Debug -R "^test_(djvu_document|document_model)$" --output-on-failure
```

Validated on this Windows machine with MSVC x64, Qt 6.10.3 and DjVuLibre
3.5.30: `gladocr` builds and all 27 CTest targets pass, including 29 DjVu
checks. The local dependency prefix is `build/deps/djvulibre-msvc-x64`
(headers in `include`, import libraries in `lib/Debug` and `lib/Release`,
DLLs in `bin/Debug` and `bin/Release`). The Debug DLL was copied beside
`build/Desktop_Qt_6_10_3_MSVC2022_64bit_Debug/bin/gladocr.exe`. Local build
recipes/provenance are in `build/deps/DJVULIBRE-HANDOFF.md` (untracked build
artifacts, not supplied by a fresh checkout). This dependency build uses a
local CMake wrapper, not the legacy upstream Visual Studio solution.
macOS/Linux and Release application builds still require validation.

Verified dependency references:
- [Upstream build README](https://github.com/DjVuLibre/djvulibre/blob/master/README)
- [pkg-config template](https://github.com/DjVuLibre/djvulibre/blob/master/libdjvu/ddjvuapi.pc.in)
- [Public API and license grant](https://github.com/DjVuLibre/djvulibre/blob/master/libdjvu/ddjvuapi.h)
- [MSVC library project](https://github.com/DjVuLibre/djvulibre/blob/master/win32/djvulibre/libdjvulibre/libdjvulibre.vcxproj)
- [Debian development package](https://packages.debian.org/stable/libdjvulibre-dev)

## Windows build (MSVC 2022 64-bit)
Qt ships separate Windows binaries for each toolchain. GladOCR uses **Qt
WebEngine** (Markdown preview), and the module is only provided for the
**MSVC 2022 64-bit** package — there is no MinGW build of it. The Qt packages
live under the same version folder: `C:/Qt/6.10.3/msvc2022_64` (has
WebEngine) and `C:/Qt/6.10.3/mingw_64` (does **not** — Qt WebEngine is absent).

Prepare **DjVuLibre** first as described above, and keep its matching DLL
on `PATH` for the build/test commands below. These commands reuse the cached
`DJVULIBRE_*` arguments; a from-scratch configure also needs those arguments
(or a dependency prefix on `CMAKE_PREFIX_PATH`).

ZLIB (ZIP/gzip decompression in `ArchiveExtractor`) is resolved by
`find_package(ZLIB)`; on Windows the vcpkg toolchain provides it — the
dependency and its version are declared in `vcpkg.json` (the vcpkg manifest),
see `THIRD_PARTY_NOTICES.md`.

### Windows: one-command setup
On Windows GladOCR needs ZLIB at configure time, and it does **not** ship with
the sources. One script prepares a clean checkout:

```bat
powershell -ExecutionPolicy Bypass -File scripts\bootstrap-windows.ps1
```

It finds the MSVC 2022 toolchain (through `vswhere`), Qt 6.10 or newer (the
`msvc2022_64` package only — the MinGW build has no WebEngine) and Ninja,
installs vcpkg at the baseline pinned in `vcpkg.json` (into `C:\vcpkg` when
that is writable, otherwise into `%LOCALAPPDATA%\GladOCR\vcpkg`), installs the
declared dependencies, builds the optional DjVuLibre codec from the pinned
upstream sources and configures the `dev-win` preset. Apart from the
build tree in `build/` it changes nothing in the repository.

| Switch | Effect |
| --- | --- |
| `-CheckOnly` | report the environment and change nothing |
| `-QtPrefix <path>` | build against another Qt installation |
| `-VcpkgRoot <path>` | use another vcpkg location |
| `-SkipConfigure` | install the dependencies, do not configure |
| `-SkipVcpkgInstall` | use the dependencies that are already installed |
| `-SkipDjvu` | leave the DjVuLibre codec out (the build degrades to no `.djvu` input) |

`CMakeLists.txt` takes the vcpkg over itself: it picks the checkout that
holds the baseline pinned in `vcpkg.json` and includes its toolchain before
`project()` runs. CMake reads the toolchain of a build tree only at its first
configure, and Qt Creator injects a wrapper instead of the toolchain itself —
so a tree that was configured before would keep failing, and a kit in Qt
Creator needed CMake arguments that no one remembers. Now a kit needs none:
the manifest mode of vcpkg installs `zlib` during the configure. When ZLIB is
missing, the configure stops with the command to run instead of a bare
"Could NOT find ZLIB" (ADR 356).

The ready-made tree is `build/win-msvc2022` (the `dev-win` preset from
`CMakePresets.json`: **Ninja**, Debug, Qt at `C:/Qt/6.10.3/msvc2022_64`).
Incremental builds reuse it directly; a from-scratch build
is the same two commands after deleting the tree (ADR 176):

```bat
:: In an “MSVC … x64 Developer Command Prompt” (vcvars64.bat):
cmake --preset dev-win             :: configure (skip if the tree exists)
cmake --build --preset dev-win     :: build gladocr + tests
set PATH=C:\Qt\6.10.3\msvc2022_64\bin;%PATH%   :: Qt DLLs for running tests
ctest --test-dir build\win-msvc2022 -j 4
```

In Qt Creator the kit “Desktop Qt 6.10.3 MSVC2022 64bit” works with its
**NMake Makefiles JOM** generator, and `dev-win` uses **Ninja** — both build
from a clean tree since the ADR 176 relayout (the QML module is declared
beside the `gladocr` target and the QML tree lives in `src/qml/`; before that,
fresh builds died with “dependent 'src\gladocr_autogen\timestamp' does not
exist”). The legacy `build/Desktop_Qt_6_10_3_MSVC2022_64bit_*` trees build
again after `cmake .` inside them.

## Install, tests, run
```sh
# from the repo root (see AGENTS.md for the exact Qt location):
cmake --build build -j 8            # app + tests
ctest --test-dir build              # all unit tests (GladOCR + gladllm)
# run the app:
./build/bin/gladocr                   # (exact binary name per platform)
```
Unit tests are registered in `tests/CMakeLists.txt` (GladOCR) and
`extern/gladllm/tests/CMakeLists.txt` (the shared `gladllm` module, including
the `mock_llama_server` helper binary). Use `ctest --test-dir build -N` for the
current target list.

### Standalone `gladllm` configure & test (`extern/gladllm/`)
`extern/gladllm/` is a git submodule pointing to
`https://github.com/gladskikhda/GladLLM` (pinned to a release tag such as
`v0.1.0`). Clone with `--recurse-submodules`, or initialize it after cloning or
pulling:

```sh
git submodule update --init --recursive
```

An uninitialized submodule stops CMake configure with an actionable error.
`scripts/bootstrap-windows.ps1` initializes it automatically on Windows.

The shared runtime module builds and runs its 32 unit tests on its own, without
any GladOCR source (see `extern/gladllm/README.md`):

```sh
# macOS / Linux
cmake -S extern/gladllm -B build/gladllm -DCMAKE_PREFIX_PATH=~/Qt/6.10.3/macos
cmake --build build/gladllm -j 8
ctest --test-dir build/gladllm --output-on-failure
```

```bat
:: Windows (MSVC 2022 x64 + vcpkg, via scripts\msvcenv.cmd)
scripts\msvcenv.cmd cmake -S extern/gladllm -B build/gladllm -G Ninja ^
  -DCMAKE_PREFIX_PATH=C:/Qt/6.10.3/msvc2022_64 ^
  -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
scripts\msvcenv.cmd cmake --build build/gladllm -j
scripts\msvcenv.cmd ctest --test-dir build/gladllm --output-on-failure
```

## Developer helper scripts
- `scripts/msvcenv.cmd` — opens the MSVC 2022 x64 environment (`vcvars64.bat`,
  Qt 6.10.3, CMake, Ninja on `PATH`) and runs one command in it (useful for
  invoking `cmake`/`ctest` on Windows outside a Developer Command Prompt).
- `scripts/reset-settings-linux.sh` / `scripts/reset-settings-macos.sh` /
  `scripts/reset-settings-windows.bat` — wipe `QSettings`, the runtime root
  with its models, caches and other app data, to simulate a fresh profile.
- `scripts/convert-hf-gguf.py` — convert a Hugging Face checkpoint to GGUF
  quants and emit a profile fragment (sha256/sizeBytes) for onboarding a new
  model.
- `scripts/probe-ocr-reply.py` — capture a model's raw OCR reply for one page
  (the request the app itself sends), to tell a bad model answer from a bad
  parse.

## macOS: the API key and the dev build
The API key lives in the login Keychain, and the Keychain binds an item to
the code that created it. The dev build is signed ad-hoc, and the identity of
an ad-hoc signed binary is the hash of its code — **every rebuild changes it**,
so the item becomes unreachable: the app finds no key after a restart, and the
Keychain asks for a permission that a background read cannot answer (ADR 232).

Give the dev build a stable identity — once:

```sh
scripts/macos-dev-sign.sh --create   # self-signed "GladOCR Dev" in its own keychain
```

The script builds a certificate with the code-signing extended key usage (a
certificate without it is not a signing identity — the keychain stores it, and
the code-signing policy rejects it), imports it with its key as one bundle,
adds it to the user's trust settings, puts its keychain into the keychain
search list (codesign looks for the signing identity there and ignores its
own `--keychain` option), and checks that the identity is really there. If it
is not, the script prints what the system says about the keychain. After that
the build signs the binary by itself (the step is a no-op while the identity
does not exist), and the Keychain keeps the key across rebuilds. The release
build has to be signed with a Developer ID for the same reason: the
distribution is signed anyway (§ Distribution).

**A key that an earlier build wrote stays bound to that build.** It is read
once more — the Keychain asks for the permission, and "Always Allow" adds the
current build to the item — or it is deleted in Keychain Access (the item
`org.gladocr.app` / `provider/apiKey`) and entered again. From then on the
stable identity keeps it.

While the item is unreachable the app says so instead of failing silently: the
settings tab names the reason, and the request does not go out at all — the
server would answer `401 API key required` and that says nothing about the
Keychain (ADR 233). Answer the Keychain prompt with "Always Allow", or delete
the item in Keychain Access and enter the key again.

The key is never written to the settings file, and there is no file fallback:
if the Keychain refuses the key, the app says so and keeps it in the memory
until it exits.

## Data directories (managed runtime & models)
The managed runtime, models, cache and logs live under the platform app-data
root (default `<AppData>/gladocr/GladOCR/`, overridable via `runtime/rootDir`
and `runtime/modelsDir`):

```
<AppData>/gladocr/GladOCR/
├── runtime/
│   ├── .install.lock                       # QLockFile (installs)
│   ├── staging/<uuid>/                     # temporary extraction
│   └── llama.cpp-<build>-<backend>-<os>-<arch>/  # installed build
│       └── llama-server[.exe]
├── models/
│   ├── .registry.lock
│   ├── index.json                          # ModelRegistry
│   ├── catalog.json                        # user preset catalog
│   └── <org>__<repo>/                      # downloaded GGUF(s) + .part
├── cache/
│   └── releases.json                       # GitHub releases cache (TTL 6 h)
└── logs/
    └── llama-server.log                    # rotating, 5 MB × 3
```

Notes:
- `runtime/` and `models/` may be relocated via Settings (`SettingsStore`
  `runtime/rootDir`, `runtime/modelsDir`); files are **not** moved when the
  path changes — the UI warns and offers a rescan of the model registry.
- Partial downloads (`.part` + `.part.meta`) always live **next to** the target
  file so the final rename stays atomic (ADR 40) — not in a shared downloads/.
- The single-instance (runtime-owner) lock is `<rootDir>/.instance.lock`; when
  another instance holds it, Managed **server** operations are blocked (External
  still works). Installs are guarded separately by `runtime/.install.lock` and
  model-index writes by `models/.registry.lock` (ADR 46), so a 2nd instance can
  install runtime/models while the 1st uses External.
- `owner.json` (written by `ProcessGuard` on macOS) records the managed server
  PID/port so an orphaned server can be detected at next start (ADR 30, ADR 107).
  It is read back at startup: the footer offers «Stop it» when the recorded
  process is still running and its image matches — never killed automatically.
- Environment variables: none are required. The app follows the platform proxy
  settings (`QNetworkProxyFactory::useSystemConfiguration()`) for downloads.
  One **opt-in** debug switch exists: `GLADOCR_RAW_DEBUG=1` makes the OCR model
  write every request body and every raw model reply verbatim into
  `<AppLocalDataDir>/raw-debug/` (one file per request, no rotation). The
  request body contains the full base64 page image, so leave it off unless a
  parse has to be diagnosed (ADR 94).

## Repository structure (current)
```
GladOCR/
├── CMakeLists.txt
├── extern/
│   └── gladllm/      # Git submodule → GladLLM (static library gladllm, ADR 366, v0.1.0):
│                     #   gladllm/ (RuntimeController, RuntimeInstaller,
│                     #   ModelInstaller, LlamaServerProcess, LlamaClient,
│                     #   DownloadManager, ArchiveExtractor, LaunchProfileStore,
│                     #   ProfileStore, RuntimePaths, seams), resources/, i18n/,
│                     #   tests/ (32 unit tests + mock_llama_server), README.md
├── src/
│   ├── main.cpp
│   ├── core/         # OcrResult, OcrRequest, ConnectionRole, ModelProfiles,
│   │                 #   RequestProfile, RequestBudget, LatexText, TextDiff
│   ├── config/       # SettingsStore, SecretStore, RequestProfileStore
│   ├── models/       # OcrModel (profile-driven adapter), VisionChatModel,
│   │                 #   BlockRecognitionModel, DecisionModel, LayoutModel,
│   │                 #   FixModel, FixDiffGate
│   ├── parsers/      # IOutputParser, ParserOptions, RawParser,
│   │                 #   DetTokenParserBase (shared engine),
│   │                 #   MinerULayoutParser (the markup pass),
│   │                 #   DetTokenFormat (shared text
│   │                 #   helpers), OtslTable (tables), ParserFactory,
│   │                 #   BlockStyleMap
│   │                 #   (label → style, from profiles/labels.json)
│   ├── runtime/      # Thin host-side remainder: RuntimeHost,
│   │                 #   RuntimeSettingsAdapter, ModelDescriptors,
│   │                 #   SelfTestController, RuntimeLog, LogDocumentSync
│   ├── qml/          # Main.qml, Settings/, MainWindow/, Setup/, Common/,
│   │                 #   Theme.qml, BlockNames.qml, RoleProfiles.qml, …
│   └── app/          # AppController, CheckController, DecisionController,
│                     #   FixController, LayoutController, DocumentModel, DjVuDocument,
│                     #   PageListModel, BoxListModel, PageEditStore,
│                     #   OcrImageProvider, UiController, I18n, Exporter, …
├── resources/
│   ├── preview/      # marked + KaTeX + preview.html (Markdown preview)
│   ├── profiles/     # labels.json, models/*.json, requests/*.json
│   ├── icons/        # app-icon.svg + gladocr-*.png + gladocr.ico / gladocr.icns +
│   │                 #   hicolor/** (Linux) + gladocr.rc (Win) + gladocr.desktop.in
│   └── i18n/         # gladocr_ru.ts (compiled/embedded by qt_add_translations)
├── tests/            # GladOCR unit tests (app, models, parsers, adapters, QML)
├── docs/
└── AGENTS.md
```

> **Note:** `ConnectionConfig`, `LlamaClient`, `ResolvedConnection`,
> `RuntimePaths`, `ProfileStore` and the managed-runtime controllers live in
> `extern/gladllm/gladllm/` (include prefix `gladllm/`); `OcrRequest` lives in
> `src/core/`; OCR model adapters live in `src/models/`; GladOCR's host-side
> runtime adapters live in `src/runtime/`; QML lives under `src/qml/`.
