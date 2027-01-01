set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

cmake_minimum_required(VERSION 3.21)

# --- Windows: the vcpkg toolchain ---------------------------------------------
# ZLIB is the only native dependency, and on Windows it comes from vcpkg. The
# toolchain has to be in charge before project() runs: that is when the vcpkg
# manifest mode installs the dependencies declared in vcpkg.json.
#
# CMake reads the toolchain of a build tree only at its first configure, and
# Qt Creator injects a wrapper (its own vcpkg plus the compiler of the kit)
# instead of the toolchain itself. A tree that was configured before the
# toolchain was known never reads it again - so the toolchain is taken over
# here and included directly. The wrapper keeps its own job; the vcpkg in it
# comes second and adds nothing.
if(WIN32)
    set(_gladocr_vcpkg_roots "")
    if(DEFINED ENV{VCPKG_ROOT} AND NOT "$ENV{VCPKG_ROOT}" STREQUAL "")
        list(APPEND _gladocr_vcpkg_roots "$ENV{VCPKG_ROOT}")
    endif()
    list(APPEND _gladocr_vcpkg_roots "C:/vcpkg" "$ENV{LOCALAPPDATA}/GladOCR/vcpkg")

    # The baseline pinned in vcpkg.json has to be in the checkout, otherwise
    # the manifest cannot be installed from it. The snapshot Visual Studio
    # ships is no checkout at all.
    set(_gladocr_baseline "")
    if(EXISTS "${CMAKE_SOURCE_DIR}/vcpkg.json")
        file(READ "${CMAKE_SOURCE_DIR}/vcpkg.json" _gladocr_manifest)
        string(JSON _gladocr_baseline ERROR_VARIABLE _gladocr_json_error
               GET "${_gladocr_manifest}" "builtin-baseline")
        if(_gladocr_json_error)
            set(_gladocr_baseline "")
        endif()
    endif()
    find_program(_gladocr_git git)

    set(_gladocr_vcpkg_toolchain "")
    foreach(_gladocr_vcpkg_pass "baseline" "any")
        foreach(_gladocr_vcpkg_root IN LISTS _gladocr_vcpkg_roots)
            if(NOT EXISTS "${_gladocr_vcpkg_root}/scripts/buildsystems/vcpkg.cmake")
                continue()
            endif()
            if(_gladocr_vcpkg_pass STREQUAL "baseline")
                if(NOT _gladocr_baseline OR NOT _gladocr_git)
                    continue()
                endif()
                execute_process(
                    COMMAND "${_gladocr_git}" -C "${_gladocr_vcpkg_root}" cat-file -e
                            "${_gladocr_baseline}^{commit}"
                    RESULT_VARIABLE _gladocr_git_result OUTPUT_QUIET ERROR_QUIET)
                if(NOT _gladocr_git_result EQUAL 0)
                    continue()
                endif()
            endif()
            set(_gladocr_vcpkg_toolchain "${_gladocr_vcpkg_root}/scripts/buildsystems/vcpkg.cmake")
            break()
        endforeach()
        if(_gladocr_vcpkg_toolchain)
            break()
        endif()
    endforeach()
    unset(_gladocr_vcpkg_roots)
    unset(_gladocr_vcpkg_root)
    unset(_gladocr_vcpkg_pass)
    unset(_gladocr_manifest)
    unset(_gladocr_baseline)
    unset(_gladocr_json_error)
    unset(_gladocr_git)
    unset(_gladocr_git_result)

    if(_gladocr_vcpkg_toolchain)
        include("${_gladocr_vcpkg_toolchain}")
        message(STATUS "vcpkg toolchain: ${_gladocr_vcpkg_toolchain}")
    endif()
    unset(_gladocr_vcpkg_toolchain)
endif()

project(GladOCR
    VERSION 0.2.0
    DESCRIPTION "Cross-platform OCR application powered by local LLMs"
    LANGUAGES CXX
)

# Marks the top-level project: src/ and tests/ are not projects of their own
# and refuse to configure on their own (see src/CMakeLists.txt).
set(GLADOCR_TOP_LEVEL_PROJECT TRUE)

# --- Global settings ---------------------------------------------------------
if (MSVC)
    add_compile_options(/utf-8)
    # /W4 is MSVC's -Wall -Wextra. Four of its warnings fire on every Qt
    # header (unreferenced parameters, constant conditions, the deprecated
    # POSIX names, the unreachable code inside the Qt templates), so they
    # are silenced for the whole build.
    add_compile_options(/W4 /wd4100 /wd4127 /wd4702 /wd4996)
else()
    # The project compiles with the warnings on: a missed switch case, a
    # signed/unsigned mix-up or an unused variable must not pass silently
    # (ADR 204).
    add_compile_options(-Wall -Wextra)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Put all binaries in a predictable location.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

# Resource compilation; moc/uic are enabled by qt_standard_project_setup.
set(CMAKE_AUTORCC ON)

# Generate compile_commands.json for IDEs / clang-tooling.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# --- Options -----------------------------------------------------------------

option(GLADOCR_BUILD_TESTS "Build unit tests" ON)

set(GLADLLM_BUILD_TESTS "${GLADOCR_BUILD_TESTS}")

# --- Dependencies ------------------------------------------------------------

# Qt6 modules used across the project.
set(GLADOCR_QT6_COMPONENTS
    Core
    Gui
    Network
    Concurrent
    Qml
    Quick
    QuickControls2
    QuickEffects
    Svg
    Pdf
    Test
    LinguistTools
    WebChannel
    WebEngineQuick
)

# The Linux secret-store backend (the Secret Service) speaks D-Bus. Qt ships
# no DBus module on macOS, so the component is Linux-only.
if(UNIX AND NOT APPLE)
    list(APPEND GLADOCR_QT6_COMPONENTS DBus)
endif()

find_package(Qt6 6.10 REQUIRED COMPONENTS ${GLADOCR_QT6_COMPONENTS})

# Guard: all resolved Qt6 modules must come from ONE Qt installation. Mixing
# module dirs from different installs (e.g. some modules from Homebrew qtbase
# and the rest from the Qt online installer) produces an app that crashes at
# startup with "Symbol not found ... QtPrivate_<version>" because Qt 6 embeds
# its version into private symbols on purpose. Detect the mix here, at
# configure time, instead of at runtime.
if(Qt6_FOUND)
    set(_qt6_required_prefixes "")
    foreach(_qt6_comp ${GLADOCR_QT6_COMPONENTS})
        if(DEFINED Qt6${_qt6_comp}_DIR)
            # <Qt6Dir> is <prefix>/lib/cmake/Qt6<Comp>; the install prefix is 3
            # levels up. REALPATH defends against symlinked prefixes
            # (e.g. /opt/homebrew/opt/qtbase -> .../Cellar/qtbase/<ver>).
            get_filename_component(_qt6_mod_prefix "${Qt6${_qt6_comp}_DIR}/../../.." ABSOLUTE)
            get_filename_component(_qt6_mod_prefix "${_qt6_mod_prefix}" REALPATH)
            if(NOT _qt6_required_prefixes)
                set(_qt6_required_prefixes "${_qt6_mod_prefix}")
            elseif(NOT "${_qt6_mod_prefix}" STREQUAL "${_qt6_required_prefixes}")
                message(FATAL_ERROR
                    "Qt6 modules resolved from different installations:\n"
                    "  reference: ${_qt6_required_prefixes}\n"
                    "  ${_qt6_comp}: ${_qt6_mod_prefix}\n"
                    "All Qt6 modules must come from the same Qt install (e.g. set "
                    "CMAKE_PREFIX_PATH to a single Qt directory). Mixing Qt "
                    "versions/modules causes an immediate crash at startup "
                    "(Symbol not found: __ZN14QObjectPrivateC2E16QtPrivate_*).")
            endif()
        endif()
    endforeach()
    unset(_qt6_required_prefixes)
    unset(_qt6_comp)
    unset(_qt6_mod_prefix)
endif()

find_package(ZLIB QUIET)
if(NOT ZLIB_FOUND)
    if(WIN32)
        message(FATAL_ERROR
            "ZLIB was not found. On Windows it comes from vcpkg, pinned in "
            "vcpkg.json. One command installs vcpkg and configures this "
            "build tree:\n"
            "    powershell -ExecutionPolicy Bypass -File scripts\\bootstrap-windows.ps1\n"
            "If vcpkg is already installed elsewhere, point VCPKG_ROOT at it - "
            "the toolchain is searched in VCPKG_ROOT, C:\\vcpkg and "
            "%LOCALAPPDATA%\\GladOCR\\vcpkg - and configure again.")
    else()
        message(FATAL_ERROR
            "ZLIB was not found. Install the zlib development headers "
            "(macOS: brew install zlib; Debian/Ubuntu: apt install zlib1g-dev) "
            "and configure again.")
    endif()
endif()

if(APPLE AND TARGET ZLIB::ZLIB)
    # Xcode 26+ relocates libc++ into <SDK>/usr/include/c++/v1 and requires it to
    # be searched BEFORE the C headers in <SDK>/usr/include. find_package(ZLIB)
    # resolves the SDK's system zlib and records <SDK>/usr/include as the target's
    # interface include dir, which CMake injects as -isystem far ahead of libc++ -
    # breaking every compilation inside Qt/libc++ with the SDK's own error:
    # "should contain the C++ Standard Library headers before any C Standard
    # Library". The system zlib needs no extra include dir: zlib.h is found via
    # the default sysroot search order, after c++/v1. (macOS only.)
    get_target_property(ZLIB_INCLUDE_DIRS ZLIB::ZLIB INTERFACE_INCLUDE_DIRECTORIES)
    if(ZLIB_INCLUDE_DIRS)
        list(FILTER ZLIB_INCLUDE_DIRS EXCLUDE REGEX "/usr/include$")
        set_target_properties(ZLIB::ZLIB PROPERTIES
            INTERFACE_INCLUDE_DIRECTORIES "${ZLIB_INCLUDE_DIRS}")
    endif()
endif()


# Enable Qt6 policies for modern CMake integration (qt_add_executable, etc.).
qt_standard_project_setup(REQUIRES 6.10)

# Objective-C++ is needed by the macOS GPU probe (runtime/HardwareInfo_mac.mm).
if(APPLE)
    enable_language(OBJCXX)
endif()

# DjVu input support is optional: without DjVuLibre the app builds and
# works, and opening a .djvu file reports an actionable error at runtime.
# Dependency acquisition is deliberately outside this build.
option(GLADOCR_WITH_DJVU "Enable DjVu input support (requires DjVuLibre)" ON)
set(DJVULIBRE_ROOT "" CACHE PATH "DjVuLibre installation prefix (or source tree with built libraries)")

set(GLADOCR_DJVU_AVAILABLE OFF)

if(NOT GLADOCR_WITH_DJVU)
    message(STATUS "DjVu input support disabled by GLADOCR_WITH_DJVU=OFF")
else()

# The DjVuLibre prefix the bootstrap script builds. A clean checkout has
# none, so the dependency is looked up where the scripts put it instead of
# being asked for on every machine.
if(WIN32 AND NOT DJVULIBRE_ROOT)
    set(_gladocr_djvulibre_roots "")
    if(DEFINED ENV{DJVULIBRE_ROOT} AND NOT "$ENV{DJVULIBRE_ROOT}" STREQUAL "")
        list(APPEND _gladocr_djvulibre_roots "$ENV{DJVULIBRE_ROOT}")
    endif()
    list(APPEND _gladocr_djvulibre_roots
        "${CMAKE_SOURCE_DIR}/build/deps/djvulibre-msvc-x64"
        "$ENV{LOCALAPPDATA}/GladOCR/djvulibre")
    foreach(_gladocr_djvulibre_root IN LISTS _gladocr_djvulibre_roots)
        if(EXISTS "${_gladocr_djvulibre_root}/include/libdjvu/ddjvuapi.h")
            set(DJVULIBRE_ROOT "${_gladocr_djvulibre_root}" CACHE PATH
                "DjVuLibre installation prefix (or source tree with built libraries)" FORCE)
            message(STATUS "DjVuLibre: ${DJVULIBRE_ROOT}")
            break()
        endif()
    endforeach()
    unset(_gladocr_djvulibre_roots)
    unset(_gladocr_djvulibre_root)
endif()

# Avoid picking up a Unix/MSYS pkg-config library in an MSVC build. Explicit
# paths also take precedence over pkg-config for custom Unix installations.
if(UNIX AND NOT DJVULIBRE_ROOT AND NOT DJVULIBRE_INCLUDE_DIR
        AND NOT DJVULIBRE_LIBRARY_RELEASE AND NOT DJVULIBRE_LIBRARY_DEBUG)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(DJVULIBRE QUIET IMPORTED_TARGET ddjvuapi)
    endif()
endif()

if(TARGET PkgConfig::DJVULIBRE)
    add_library(DjVuLibre::DjVuLibre ALIAS PkgConfig::DJVULIBRE)
    set(GLADOCR_DJVU_AVAILABLE ON)
    message(STATUS "DjVu input support enabled (DjVuLibre via pkg-config)")
else()
    find_path(DJVULIBRE_INCLUDE_DIR
        NAMES libdjvu/ddjvuapi.h
        HINTS "${DJVULIBRE_ROOT}"
        PATH_SUFFIXES include
    )
    find_library(DJVULIBRE_LIBRARY_RELEASE
        NAMES djvulibre libdjvulibre
        HINTS "${DJVULIBRE_ROOT}"
        PATH_SUFFIXES lib lib64 Release lib/Release
    )
    # Upstream MSVC uses the same basename in separate configuration folders.
    # Do not accidentally discover a release library as the debug variant.
    find_library(DJVULIBRE_LIBRARY_DEBUG
        NAMES djvulibred libdjvulibred djvulibre libdjvulibre
        PATHS "${DJVULIBRE_ROOT}" ${CMAKE_PREFIX_PATH}
        PATH_SUFFIXES debug/lib Debug lib/Debug
        NO_DEFAULT_PATH
    )

    set(djvu_setup_ok ON)
    if(NOT DJVULIBRE_INCLUDE_DIR OR
            NOT EXISTS "${DJVULIBRE_INCLUDE_DIR}/libdjvu/ddjvuapi.h" OR
            (NOT DJVULIBRE_LIBRARY_RELEASE AND NOT DJVULIBRE_LIBRARY_DEBUG))
        set(djvu_setup_ok OFF)
        message(WARNING
            "DjVuLibre was not found - building WITHOUT DjVu input support; "
            "opening .djvu files will report an error at runtime. To enable it, "
            "install the development package (Unix: pkg-config module ddjvuapi), "
            "or set DJVULIBRE_ROOT / DJVULIBRE_INCLUDE_DIR and "
            "DJVULIBRE_LIBRARY_RELEASE / DJVULIBRE_LIBRARY_DEBUG to a matching "
            "native build (Windows needs MSVC x64 DLL import libraries, not "
            "MinGW or Win32 binaries). On Windows the repository builds it for "
            "you: powershell -ExecutionPolicy Bypass -File "
            "scripts\\bootstrap-djvu-windows.ps1 "
            "See docs/06-dev-setup.md. Pass -DGLADOCR_WITH_DJVU=OFF to silence "
            "this warning."
        )
    elseif((DJVULIBRE_LIBRARY_RELEASE AND NOT EXISTS "${DJVULIBRE_LIBRARY_RELEASE}") OR
            (DJVULIBRE_LIBRARY_DEBUG AND NOT EXISTS "${DJVULIBRE_LIBRARY_DEBUG}"))
        set(djvu_setup_ok OFF)
        message(WARNING
            "The explicitly configured DjVuLibre library does not exist "
            "(DJVULIBRE_LIBRARY_RELEASE=${DJVULIBRE_LIBRARY_RELEASE}, "
            "DJVULIBRE_LIBRARY_DEBUG=${DJVULIBRE_LIBRARY_DEBUG}) - building "
            "WITHOUT DjVu input support. Check the paths and reconfigure."
        )
    else()
        if(WIN32)
            add_library(DjVuLibre::DjVuLibre SHARED IMPORTED)
        else()
            add_library(DjVuLibre::DjVuLibre UNKNOWN IMPORTED)
        endif()
        set_target_properties(DjVuLibre::DjVuLibre PROPERTIES
            INTERFACE_INCLUDE_DIRECTORIES "${DJVULIBRE_INCLUDE_DIR}"
        )
        foreach(config RELEASE DEBUG)
            if(NOT DJVULIBRE_LIBRARY_${config})
                continue()
            endif()
            set_property(TARGET DjVuLibre::DjVuLibre APPEND PROPERTY
                IMPORTED_CONFIGURATIONS ${config}
            )
            if(WIN32)
                get_filename_component(djvulibre_lib_dir "${DJVULIBRE_LIBRARY_${config}}" DIRECTORY)
                if(config STREQUAL "DEBUG")
                    set(djvulibre_bin_dir Debug)
                    set(djvulibre_dll_suffixes bin/Debug debug/bin Debug)
                else()
                    set(djvulibre_bin_dir Release)
                    set(djvulibre_dll_suffixes bin/Release bin Release)
                endif()
                find_file(DJVULIBRE_DLL_${config}
                    NAMES libdjvulibre.dll djvulibre.dll
                    HINTS "${djvulibre_lib_dir}" "${djvulibre_lib_dir}/../bin"
                        "${djvulibre_lib_dir}/../../bin/${djvulibre_bin_dir}"
                        "${DJVULIBRE_ROOT}"
                    PATH_SUFFIXES ${djvulibre_dll_suffixes}
                    NO_DEFAULT_PATH
                )
                if(NOT DJVULIBRE_DLL_${config} OR NOT EXISTS "${DJVULIBRE_DLL_${config}}")
                    set(djvu_setup_ok OFF)
                    message(WARNING
                        "DjVuLibre ${config} DLL not found - building WITHOUT "
                        "DjVu input support. Set DJVULIBRE_DLL_${config} to the "
                        "DLL matching DJVULIBRE_LIBRARY_${config}."
                    )
                    break()
                endif()
                set_target_properties(DjVuLibre::DjVuLibre PROPERTIES
                    IMPORTED_IMPLIB_${config} "${DJVULIBRE_LIBRARY_${config}}"
                    IMPORTED_LOCATION_${config} "${DJVULIBRE_DLL_${config}}"
                )
                # djvulibre.dll links against the JPEG runtime of libjpeg-turbo.
                # The loader needs that DLL beside the executable as well, so it
                # is looked up next to the DjVuLibre DLL.
                get_filename_component(djvulibre_dll_dir "${DJVULIBRE_DLL_${config}}" DIRECTORY)
                find_file(DJVULIBRE_JPEG_DLL_${config}
                    NAMES jpeg62.dll jpeg.dll libjpeg.dll
                    HINTS "${djvulibre_dll_dir}"
                    NO_DEFAULT_PATH
                )
            else()
                set_target_properties(DjVuLibre::DjVuLibre PROPERTIES
                    IMPORTED_LOCATION_${config} "${DJVULIBRE_LIBRARY_${config}}"
                )
            endif()
        endforeach()
        if(djvu_setup_ok)
            if(DJVULIBRE_LIBRARY_RELEASE)
                set(djvulibre_default_config RELEASE)
            else()
                set(djvulibre_default_config DEBUG)
            endif()
            if(WIN32)
                set_target_properties(DjVuLibre::DjVuLibre PROPERTIES
                    IMPORTED_IMPLIB "${DJVULIBRE_LIBRARY_${djvulibre_default_config}}"
                    IMPORTED_LOCATION "${DJVULIBRE_DLL_${djvulibre_default_config}}"
                )
            else()
                set_target_properties(DjVuLibre::DjVuLibre PROPERTIES
                    IMPORTED_LOCATION "${DJVULIBRE_LIBRARY_${djvulibre_default_config}}"
                )
            endif()
            set_target_properties(DjVuLibre::DjVuLibre PROPERTIES
                MAP_IMPORTED_CONFIG_RELWITHDEBINFO "${djvulibre_default_config}"
                MAP_IMPORTED_CONFIG_MINSIZEREL "${djvulibre_default_config}"
            )
            if(NOT DJVULIBRE_LIBRARY_RELEASE OR NOT DJVULIBRE_LIBRARY_DEBUG)
                set_target_properties(DjVuLibre::DjVuLibre PROPERTIES
                    MAP_IMPORTED_CONFIG_RELEASE "${djvulibre_default_config}"
                    MAP_IMPORTED_CONFIG_DEBUG "${djvulibre_default_config}"
                )
                message(STATUS "DjVuLibre: only ${djvulibre_default_config} found; using it for all configurations")
            endif()
            if(WIN32 AND (DJVULIBRE_JPEG_DLL_RELEASE OR DJVULIBRE_JPEG_DLL_DEBUG))
                if(DJVULIBRE_JPEG_DLL_RELEASE AND DJVULIBRE_JPEG_DLL_DEBUG)
                    set(djvulibre_jpeg_default_config RELEASE)
                elseif(DJVULIBRE_JPEG_DLL_RELEASE)
                    set(djvulibre_jpeg_default_config RELEASE)
                else()
                    set(djvulibre_jpeg_default_config DEBUG)
                endif()
                add_library(DjVuLibre::JpegRuntime SHARED IMPORTED)
                set_target_properties(DjVuLibre::JpegRuntime PROPERTIES
                    IMPORTED_LOCATION "${DJVULIBRE_JPEG_DLL_${djvulibre_jpeg_default_config}}"
                )
                foreach(_gladocr_jpeg_config RELEASE DEBUG RELWITHDEBINFO MINSIZEREL)
                    if(DJVULIBRE_JPEG_DLL_${_gladocr_jpeg_config})
                        set_property(TARGET DjVuLibre::JpegRuntime PROPERTY
                            IMPORTED_LOCATION_${_gladocr_jpeg_config}
                            "${DJVULIBRE_JPEG_DLL_${_gladocr_jpeg_config}}"
                        )
                    else()
                        set_property(TARGET DjVuLibre::JpegRuntime PROPERTY
                            IMPORTED_LOCATION_${_gladocr_jpeg_config}
                            "${DJVULIBRE_JPEG_DLL_${djvulibre_jpeg_default_config}}"
                        )
                    endif()
                endforeach()
                unset(_gladocr_jpeg_config)
                message(STATUS "DjVuLibre: the JPEG runtime is ${DJVULIBRE_JPEG_DLL_${djvulibre_jpeg_default_config}}")
            endif()
            set(GLADOCR_DJVU_AVAILABLE ON)
            message(STATUS "DjVu input support enabled (DjVuLibre found)")
        endif()
    endif()
endif()

endif()

# --- Subdirectories ----------------------------------------------------------

# gladllm before src/: the layer targets link it, and its tests register with
# ctest, so testing has to be enabled before it is added.
if(GLADOCR_BUILD_TESTS)
    enable_testing()
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/extern/gladllm/CMakeLists.txt")
    message(FATAL_ERROR
        "The gladllm submodule at extern/gladllm is not initialized.\n"
        "Run: git submodule update --init --recursive")
endif()

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/extern/gladui/CMakeLists.txt")
    message(FATAL_ERROR
        "The gladui submodule at extern/gladui is not initialized.\n"
        "Run: git submodule update --init --recursive")
endif()

add_subdirectory(extern/gladllm)

set(GLADUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLADUI_BUILD_GALLERY OFF CACHE BOOL "" FORCE)
set(GLADUI_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(extern/gladui)

add_subdirectory(src)

if(GLADOCR_BUILD_TESTS)
    add_subdirectory(tests)
endif()

# --- Linux icon packing (hicolor theme + desktop entry) ------------------------
# Installs the application icon into the freedesktop hicolor icon theme so it is
# used by KDE/GNOME/other .desktop launchers, plus a .desktop entry. Only wired
# on non-Apple Unix (Linux). Uses @GLADOCR_EXECUTABLE@ substituted in the .desktop
# template so it points at the installed binary.
if(UNIX AND NOT APPLE)
    include(GNUInstallDirs)

    file(GLOB_RECURSE HICOLOR_PNGS RELATIVE "${CMAKE_SOURCE_DIR}/resources/icons/hicolor"
        "${CMAKE_SOURCE_DIR}/resources/icons/hicolor/*/apps/gladocr.png")

    foreach(icon_rel ${HICOLOR_PNGS})
        get_filename_component(icon_dir "${icon_rel}" DIRECTORY)
        install(FILES "${CMAKE_SOURCE_DIR}/resources/icons/hicolor/${icon_rel}"
                DESTINATION "${CMAKE_INSTALL_DATADIR}/icons/hicolor/${icon_dir}")
    endforeach()

    # Substitute the installed executable path into the desktop entry template.
    set(GLADOCR_EXECUTABLE "${CMAKE_INSTALL_FULL_BINDIR}/gladocr")
    configure_file("${CMAKE_SOURCE_DIR}/resources/icons/gladocr.desktop.in"
                   "${CMAKE_CURRENT_BINARY_DIR}/generated/gladocr.desktop"
                   @ONLY)
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/generated/gladocr.desktop"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/applications")
endif()
