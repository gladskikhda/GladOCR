#!/usr/bin/env bash
# Build a self-contained macOS GladOCR.app bundle (no Qt required on target Mac)
# and package it into a compressed .dmg installer image.
#
# Usage:
#   scripts/package-macos.sh [options]
#
# Options:
#   --qt-prefix PATH   Qt macOS prefix (default: $QT_PREFIX or ~/Qt/6.10.3/macos)
#   --build-dir PATH   CMake build directory (default: build/macos-release)
#   --out-dir PATH     Output directory for .app and .dmg (default: dist/macos)
#   --sign IDENTITY    Codesign identity (default: "-" ad-hoc)
#   --clean            Remove build directory before configuring
#   --no-dmg           Skip .dmg creation (build portable .app only)
#   --no-djvu          Build without DjVuLibre (-DGLADOCR_WITH_DJVU=OFF)
#   -j N               Parallel build jobs (default: CPU count)
#   -h, --help         Show this help

set -euo pipefail

REPO_ROOT="$(cd "$(dirname "$0")/.." && pwd)"

QT_PREFIX="${QT_PREFIX:-}"
BUILD_DIR="$REPO_ROOT/build/macos-release"
OUT_DIR="$REPO_ROOT/dist/macos"
SIGN_IDENTITY="-"
CLEAN=0
CREATE_DMG=1
WITH_DJVU=ON
JOBS="$(sysctl -n hw.ncpu 2>/dev/null || echo 8)"

usage() {
    sed -n '2,17p' "$0" | sed 's/^# \{0,1\}//'
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --qt-prefix)  QT_PREFIX="$2"; shift 2 ;;
        --build-dir)  BUILD_DIR="$2"; shift 2 ;;
        --out-dir)    OUT_DIR="$2"; shift 2 ;;
        --sign)       SIGN_IDENTITY="$2"; shift 2 ;;
        --clean)      CLEAN=1; shift ;;
        --no-dmg)     CREATE_DMG=0; shift ;;
        --no-djvu)    WITH_DJVU=OFF; shift ;;
        -j)           JOBS="$2"; shift 2 ;;
        -h|--help)    usage; exit 0 ;;
        *)            echo "Unknown option: $1" >&2; usage >&2; exit 1 ;;
    esac
done

if [[ -z "$QT_PREFIX" ]]; then
    if [[ -d "$HOME/Qt/6.10.3/macos" ]]; then
        QT_PREFIX="$HOME/Qt/6.10.3/macos"
    else
        QT_PREFIX="$(ls -d "$HOME"/Qt/*/macos 2>/dev/null | sort -V | tail -n 1 || true)"
    fi
fi

MACDEPLOYQT="$QT_PREFIX/bin/macdeployqt"
if [[ -z "$QT_PREFIX" || ! -x "$MACDEPLOYQT" ]]; then
    echo "Error: macdeployqt not found under QT_PREFIX='$QT_PREFIX'." >&2
    echo "Pass --qt-prefix /path/to/Qt/6.x.y/macos or set QT_PREFIX." >&2
    exit 1
fi

VERSION="$(sed -nE 's/^[[:space:]]*VERSION[[:space:]]+([0-9]+\.[0-9]+\.[0-9]+).*/\1/p' "$REPO_ROOT/CMakeLists.txt" | head -n 1)"
VERSION="${VERSION:-0.0.0}"
ARCH="$(uname -m)"

echo "==> GladOCR macOS package ($VERSION, $ARCH)"
echo "    Qt prefix : $QT_PREFIX"
echo "    Build dir : $BUILD_DIR"
echo "    Out dir   : $OUT_DIR"
echo "    DjVu      : $WITH_DJVU"
echo "    Sign ID   : $SIGN_IDENTITY"

if [[ "$CLEAN" -eq 1 && -d "$BUILD_DIR" ]]; then
    echo "==> Cleaning $BUILD_DIR"
    rm -rf "$BUILD_DIR"
fi

if [[ ! -f "$BUILD_DIR/CMakeCache.txt" ]]; then
    echo "==> Configuring CMake (Release, App Bundle)"
    cmake -S "$REPO_ROOT" -B "$BUILD_DIR" \
        -G "Unix Makefiles" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_PREFIX_PATH="$QT_PREFIX" \
        -DGLADOCR_MACOS_APP_BUNDLE=ON \
        -DGLADOCR_BUILD_TESTS=OFF \
        -DGLADOCR_WITH_DJVU="$WITH_DJVU"
fi

echo "==> Building GladOCR ($JOBS jobs)"
cmake --build "$BUILD_DIR" --target gladocr -j "$JOBS"

BUILT_APP="$BUILD_DIR/bin/GladOCR.app"
if [[ ! -d "$BUILT_APP" ]]; then
    BUILT_APP="$BUILD_DIR/src/GladOCR.app"
fi
if [[ ! -d "$BUILT_APP" ]]; then
    echo "Error: GladOCR.app not found in $BUILD_DIR/bin or $BUILD_DIR/src" >&2
    exit 1
fi

mkdir -p "$OUT_DIR"
APP_PATH="$OUT_DIR/GladOCR.app"
rm -rf "$APP_PATH"
echo "==> Staging $APP_PATH"
ditto "$BUILT_APP" "$APP_PATH"

echo "==> Running macdeployqt (with QML imports)"
"$MACDEPLOYQT" "$APP_PATH" \
    -qmldir="$REPO_ROOT/src/qml" \
    -always-overwrite

# Bundle any remaining non-system dylibs (e.g. Homebrew libdjvulibre + libjpeg)
# and rewrite their install names to @executable_path/../Frameworks/<name>.
FRAMEWORKS_DIR="$APP_PATH/Contents/Frameworks"
mkdir -p "$FRAMEWORKS_DIR"

bundle_external_dylibs() {
    local target="$1"
    local dep base dest
    while IFS= read -r dep; do
        [[ -z "$dep" ]] && continue
        case "$dep" in
            /System/*|/usr/lib/*|@executable_path/*|@loader_path/*|@rpath/*)
                continue
                ;;
        esac
        if [[ ! -f "$dep" ]]; then
            echo "Warning: referenced library not found on disk: $dep (from $target)" >&2
            continue
        fi
        base="$(basename "$dep")"
        dest="$FRAMEWORKS_DIR/$base"
        if [[ ! -f "$dest" ]]; then
            cp -L "$dep" "$dest"
            chmod u+w "$dest"
            install_name_tool -id "@executable_path/../Frameworks/$base" "$dest"
            bundle_external_dylibs "$dest"
        fi
        chmod u+w "$target"
        install_name_tool -change "$dep" "@executable_path/../Frameworks/$base" "$target"
    done < <(otool -L "$target" | tail -n +2 | awk '{print $1}')
}

echo "==> Checking and bundling non-system dylibs"
bundle_external_dylibs "$APP_PATH/Contents/MacOS/GladOCR"
while IFS= read -r dylib; do
    bundle_external_dylibs "$dylib"
done < <(find "$FRAMEWORKS_DIR" -maxdepth 1 -name '*.dylib' -type f)

echo "==> Verifying bundle has no external Homebrew/Qt library references"
BAD_REFS=0
while IFS= read -r bin; do
    leaks="$(otool -L "$bin" 2>/dev/null | tail -n +2 | awk '{print $1}' | grep -E "^(/opt/homebrew|/usr/local|$HOME/Qt)" || true)"
    if [[ -n "$leaks" ]]; then
        echo "Error: external library reference left in $bin:" >&2
        echo "$leaks" >&2
        BAD_REFS=1
    fi
done < <(find "$APP_PATH/Contents/MacOS" "$FRAMEWORKS_DIR" -maxdepth 1 -type f \( -perm +111 -o -name '*.dylib' \))

if [[ "$BAD_REFS" -ne 0 ]]; then
    echo "Error: bundle is not self-contained (see leaked references above)." >&2
    exit 1
fi

echo "==> Signing $APP_PATH (identity: $SIGN_IDENTITY)"
if [[ "$SIGN_IDENTITY" == "-" ]]; then
    codesign --force --deep --sign - "$APP_PATH"
else
    codesign --force --deep --options runtime --timestamp --sign "$SIGN_IDENTITY" "$APP_PATH"
fi
codesign --verify --deep --strict "$APP_PATH"

APP_SIZE="$(du -sh "$APP_PATH" | awk '{print $1}')"
echo "==> Portable app ready: $APP_PATH ($APP_SIZE)"

if [[ "$CREATE_DMG" -eq 1 ]]; then
    DMG_NAME="GladOCR-${VERSION}-macos-${ARCH}.dmg"
    DMG_PATH="$OUT_DIR/$DMG_NAME"
    STAGING_DIR="$(mktemp -d "${TMPDIR:-/tmp}/gladocr-dmg.XXXXXX")"
    trap 'rm -rf "$STAGING_DIR"' EXIT

    echo "==> Building installer image $DMG_PATH"
    ditto "$APP_PATH" "$STAGING_DIR/GladOCR.app"
    ln -s /Applications "$STAGING_DIR/Applications"
    rm -f "$DMG_PATH"

    hdiutil create \
        -volname "GladOCR $VERSION" \
        -srcfolder "$STAGING_DIR" \
        -ov \
        -format UDZO \
        -imagekey zlib-level=9 \
        "$DMG_PATH"

    DMG_SIZE="$(du -sh "$DMG_PATH" | awk '{print $1}')"
    echo "==> DMG ready: $DMG_PATH ($DMG_SIZE)"
fi

echo "==> Done."
