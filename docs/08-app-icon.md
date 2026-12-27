# 08. Application Icon (cross-platform)

This document explains how the GladOCR application icon is provided and how to
produce/regenerate the required assets for each operating system.

## Status

The icon is **wired in** for all three target OSes:

| OS      | What is used                             | Where it lands                                                   |
| ------- | ---------------------------------------- | ---------------------------------------------------------------- |
| Windows | `resources/icons/gladocr.ico`            | embedded as an executable resource (`gladocr.rc`)                |
| macOS   | `resources/icons/gladocr.icns`           | `.app/Contents/Resources/gladocr.icns` (+ `Info.plist`)          |
| Linux   | `resources/icons/hicolor/**/gladocr.png` | installation into the freedesktop `hicolor` theme (+ `.desktop`) |

Every platform also gets a **runtime window/taskbar icon** from embedded
multi-size PNGs via `QGuiApplication::setWindowIcon()` (see `src/main.cpp`).

## Source asset

The authoritative vector source is `resources/icons/app-icon.svg`. All raster
formats are generated from it. After adding the icon the `xmlns` was corrected
to the standard SVG namespace (`http://www.w3.org/2000/svg`).

Generated raster assets (committed so builds / CI need no converter tooling):

- `resources/icons/gladocr-*.png` — multi-size RGBA PNGs for Windows/Linux
  runtime window icons (16, 24, 32, 48, 64, 128, 256, 512, 1024; ~92% canvas
  fill).
- `resources/icons/macos/gladocr-*.png` — macOS-padded RGBA PNGs for the
  runtime Dock/window icon (16, 24, 32, 48, 64, 128, 256, 512, 1024; ~80.5%
  Apple HIG inset, matching `gladocr.icns`).
- `resources/icons/gladocr.ico` — Windows icon (Vista+ PNG-compressed entries:
  16/20/24/32/40/48/64/96/128/256; ~90–92% fill).
- `resources/icons/gladocr.icns` — macOS icon container (`TOC` + 1x/2x Retina
  PNG entries: `ic07`–`ic10` for 128/256/512/1024 and `ic11`–`ic14` for
  32/64/256/512; Apple HIG ~80.5% inset).
- `resources/icons/hicolor/<size>/apps/gladocr.png` — freedesktop icon theme set.

## How the runtime icon is applied

In `src/main.cpp` a `QIcon` is built with one file per size and passed to
`app.setWindowIcon(...)`. On macOS, `setWindowIcon()` sets the Dock icon and
overrides `Contents/Resources/gladocr.icns` even inside a `.app` bundle, so
macOS embeds and loads `:/icons/macos/gladocr-*.png` (~80.5% inset: 824×824
squircle inside a 1024×1024 canvas, matching native Apple Dock icons). On
Windows and Linux, the app embeds and loads `:/icons/gladocr-*.png` (~92% fill).
The PNGs are embedded via the `app_icons` resource in `src/CMakeLists.txt`.

## macOS

**Development (default build).** The window icon is set at runtime. macOS
windows do not usually draw a title-bar icon, so during development the window
icon is only visible where Qt exposes it.

**Real .app bundle (Dock + Finder).** To get the icon in the Dock and Finder,
build the application as a macOS bundle with the `GLADOCR_MACOS_APP_BUNDLE` option:

```sh
cmake -S . -B build-bundle -G "Unix Makefiles" \
  -DCMAKE_PREFIX_PATH=~/Qt/6.10.3/macos \
  -DGLADOCR_MACOS_APP_BUNDLE=ON
cmake --build build-bundle -j 8
```

The result is `build-bundle/bin/gladocr.app` with:

- `Contents/MacOS/gladocr`
- `Contents/Resources/gladocr.icns`
- `Contents/Info.plist` containing `CFBundleIconFile` = `gladocr.icns`

Run with `open build-bundle/bin/gladocr.app` (or `.../MacOS/gladocr`).

> The option is **OFF by default** so the existing `build/bin/gladocr` development
> workflow is unchanged. Enable it only when you want a distributable `.app`.

For an installer (a signed/notarization `.dmg` is a later release-step), run
Qt's `macdeployqt`/`macdeployqt6` on the `.app`; the `.icns` is already in the
bundle's `Resources` folder.

## Windows

The ico is embedded into the executable via a Windows `.rc` resource:

```
IDI_ICON1 ICON "gladocr.ico"
```

When `src/CMakeLists.txt` is configured on `WIN32`, `gladocr.rc` is added to the
target sources and the Resource compiler (`rc.exe` from MSVC on the
MSVC2022 64-bit kit) embeds it. Explorer then shows the icon for the `.exe`.
(The MinGW alternative `windres` is not used: GladOCR builds Windows with
MSVC 2022 64-bit — ADR 54.) If the Windows resource compiler cannot
resolve `gladocr.ico` (some MSVC `rc` builds resolve relative to the working
directory), replace `"gladocr.ico"` in `gladocr.rc` with the full path to
`resources/icons/gladocr.ico`.

## Linux

Two pieces combine:

1. **Runtime/launcher icon.** The hicolor PNGs are installed into the
   freedesktop `hicolor` icon theme so GNOME/KDE and other `.desktop`-launching
   environments find the matching size:

   ```cmake
   install(FILES resources/icons/hicolor/<size>/apps/gladocr.png
           DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/<size>/apps)
   ```

   and the `.desktop` entry template `resources/icons/gladocr.desktop.in` is
   `configure_file`d (substituting `@GLADOCR_EXECUTABLE@`) into
   `${CMAKE_INSTALL_DATADIR}/applications/gladocr.desktop`.

2. **Manual alternative.** If you do not use `cmake --install`, copy the same
   files yourself:

   ```sh
   install -d /usr/share/applications
   # for each size dir under resources/icons/hicolor:
   install resources/icons/hicolor/<size>/apps/gladocr.png \
       /usr/share/icons/hicolor/<size>/apps/
   ```

   If the freedesktop icon is not picked up (for example because your desktop
   caches icon themes), place `gladocr.png` next to the binary or point
   `Icon=` in `gladocr.desktop` at an absolute PNG path.

## Regenerating the raster assets

The committed assets are generated from `resources/icons/app-icon.svg` by the
scripts in `tools/`:

- `tools/rasterize_icon/main.cpp` — a tiny Qt program that renders an SVG to
  PNGs with `QSvgRenderer` (QtSvg). Build/run against the installed Qt
  frameworks to produce `icon-<N>.png` files. Pass `--scale 0.875` to center
  the ~92% SVG squircle at Apple HIG's ~80.5% macOS Dock proportions.
- `tools/make_ico.py` — assembles `gladocr.ico` from PNG entries (Python stdlib).
- `tools/make_icns.py` — assembles `gladocr.icns` from PNG entries (Python stdlib).

These are only needed when the icon design changes; they are not part of the
normal `cmake --build` (the PNG/ICO/ICNS already-rendered files are committed).