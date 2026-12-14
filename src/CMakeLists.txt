# ==== Layers =================================================================
#
# The code is split into targets that mirror the layer diagram in
# docs/03-architecture.md, so a layer can only reach the ones it links:
#
#   gladocr_core     value types, request/response, transport
#        |
#   gladocr_config   settings + profile stores + RuntimePaths   (below runtime!)
#        |          \
#   gladocr_models   OCR/general model adapters        gladocr_parsers  output parsers
#        |          \        /
#   gladocr_runtime  managed runtime: server process, downloads, installs
#        |
#   gladocr_app      document, view models, controllers
#        |
#   gladocr          the executable: main.cpp + resources + the QML module
#
# Each layer owns a directory of the same name, and the include root stays
# ${CMAKE_SOURCE_DIR}/src, so a header's include spelling says which layer it
# belongs to. What a layer may *use* is decided by the link graph, not by
# convention. Moving the settings stores into their own layer is what breaks the
# old app <-> runtime cycle (runtime needs
# SettingsStore/LaunchProfileStore/RequestProfileStore, and the stores need
# RuntimePaths).

if(NOT GLADOCR_TOP_LEVEL_PROJECT)
    message(FATAL_ERROR
        "GladOCR is configured from the repository root: point the IDE at "
        "${CMAKE_SOURCE_DIR}/.. (the top-level CMakeLists.txt), not at src/. "
        "The Qt modules, ZLIB and the layer targets are set up there.")
endif()

# ---- gladocr_core --------------------------------------------------------------
qt_add_library(gladocr_core STATIC
    core/OcrResult.h
    core/OcrRequest.h
    core/PageIndex.h
    core/BoxTransitions.h
    core/BoxTransitions.cpp
    core/BlockPlacement.h
    core/BlockPlacement.cpp
    core/TextDiff.h
    core/TextDiff.cpp
    core/LatexText.h
    core/LatexText.cpp
    core/CheckRequest.h
    core/CheckResult.h
    core/DecisionRequest.h
    core/DecisionResult.h
    core/ConnectionConfig.h
    core/ConnectionRole.h
    core/CheckFailure.h
    core/LlamaClient.h
    core/LlamaClient.cpp
    core/RequestJournal.h
    core/RequestJournal.cpp
    core/ServiceMarkers.h
    core/ServiceLabels.h
    core/RequestProfile.h
    core/RequestProfile.cpp
    core/RequestBudget.h
    core/RequestBudget.cpp
    core/LaunchProfile.h
    core/LaunchProfile.cpp
    core/StatusMessage.h
    core/StatusMessage.cpp
    core/ValueParsing.h
    core/ModelProfiles.h
    core/ModelProfiles.cpp
    core/ByteSize.h
    core/ByteSize.cpp
    core/BlockRemedyAction.h
)
target_include_directories(gladocr_core PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(gladocr_core PUBLIC Qt6::Core Qt6::Network)

# ---- gladocr_config ------------------------------------------------------------
# Settings and profile persistence, deliberately below gladocr_runtime: the runtime
# reads the settings, the settings do not read the runtime (RuntimePaths is a path
# helper and lives here).
#
# LaunchProfileStore is NOT here: it drafts through LaunchParametersModel (a QML
# list model) and asks ReleaseCatalog::detectPlatform() for the active preset, so
# it belongs to gladocr_runtime next to those. RequestProfileStore has no such
# dependency and stays.
qt_add_library(gladocr_config STATIC
    config/ProfileStorage.h
    config/ProfileStorage.cpp
    config/ProfileStore.h
    config/SecretStore.h
    config/SecretStore.cpp
    config/SettingsStore.h
    config/SettingsStore.cpp
    config/RequestParametersModel.h
    config/RequestParametersModel.cpp
    config/RequestProfileListModel.h
    config/RequestProfileListModel.cpp
    config/RequestProfileStore.h
    config/RequestProfileStore.cpp
    config/RuntimePaths.h
    config/RuntimePaths.cpp
)
target_include_directories(gladocr_config PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(gladocr_config PUBLIC gladocr_core Qt6::Core Qt6::Gui)

# One secret-store backend per platform (ADR 227): the macOS Keychain, the
# Windows Credential Manager, the Linux Secret Service. The other two are
# stubs, so the class always has a definition.
if(WIN32)
    target_sources(gladocr_config PRIVATE ${CMAKE_SOURCE_DIR}/src/config/SecretStore_win.cpp)
elseif(APPLE)
    target_sources(gladocr_config PRIVATE ${CMAKE_SOURCE_DIR}/src/config/SecretStore_mac.cpp)
    find_library(SECURITY_FRAMEWORK Security REQUIRED)
    target_link_libraries(gladocr_config PRIVATE ${SECURITY_FRAMEWORK})
else()
    target_sources(gladocr_config PRIVATE ${CMAKE_SOURCE_DIR}/src/config/SecretStore_linux.cpp)
    # The Secret Service is spoken over the session bus: QtDBus is the only
    # dependency it needs (Linux only — Qt ships no DBus module on macOS).
    target_link_libraries(gladocr_config PRIVATE Qt6::DBus)
endif()

# ---- gladocr_models ------------------------------------------------------------
qt_add_library(gladocr_models STATIC
    models/ChatExchange.h
    models/OcrModel.h
    models/OcrModel.cpp
    models/ImageDataUrl.h
    models/ImageDataUrl.cpp
    models/CropScaling.h
    models/CropScaling.cpp
    models/VisionChatModel.h
    models/VisionChatModel.cpp
    models/BlockRecognitionModel.h
    models/BlockRecognitionModel.cpp
    models/FixModel.h
    models/FixModel.cpp
    models/FixDiffGate.h
    models/FixDiffGate.cpp
    models/LayoutModel.h
    models/LayoutModel.cpp
    models/DecisionModel.h
    models/DecisionModel.cpp
)
target_include_directories(gladocr_models PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(gladocr_models PUBLIC gladocr_core Qt6::Core Qt6::Gui)

# ---- gladocr_parsers -----------------------------------------------------------
qt_add_library(gladocr_parsers STATIC
    parsers/IOutputParser.h
    parsers/ParserOptions.h
    parsers/BlockStyle.h
    parsers/BlockStyle.cpp
    parsers/RawParser.h
    parsers/RawParser.cpp
    parsers/DetTokenParserBase.h
    parsers/DetTokenParserBase.cpp
    parsers/BlockRender.h
    parsers/BlockRender.cpp
    parsers/HtmlMarkup.h
    parsers/HtmlMarkup.cpp
    parsers/MinerULayoutParser.h
    parsers/MinerULayoutParser.cpp
    parsers/DetTokenFormat.h
    parsers/DetTokenFormat.cpp
    parsers/OtslTable.h
    parsers/OtslTable.cpp
    parsers/TableLimits.h
    parsers/ParserFactory.h
    parsers/ParserFactory.cpp
)
target_include_directories(gladocr_parsers PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(gladocr_parsers PUBLIC gladocr_core Qt6::Core)

# ---- gladocr_runtime -----------------------------------------------------------
qt_add_library(gladocr_runtime STATIC
    runtime/ConnectionMode.h
    runtime/HttpClient.h
    runtime/HttpClient.cpp
    runtime/InstalledReconcile.h
    runtime/InstalledReconcile.cpp
    runtime/InstalledState.h
    runtime/InstalledState.cpp
    runtime/InstalledBuildsModel.h
    runtime/InstalledBuildsModel.cpp
    runtime/ModelQuantModel.h
    runtime/ModelQuantModel.cpp
    runtime/InstalledFilesModel.h
    runtime/InstalledFilesModel.cpp
    runtime/StagedInstall.h
    runtime/StagedInstall.cpp
    runtime/InstallLockGuard.h
    runtime/InstallLockGuard.cpp
    runtime/ResolvedConnection.h
    runtime/RuntimeState.h
    runtime/ServerCapabilities.h
    runtime/ServerCapabilities.cpp
    runtime/ServerLaunchConfig.h
    runtime/ServerLaunchConfig.cpp
        runtime/FileDigest.h
        runtime/FileDigest.cpp
    runtime/RuntimeLocator.h
    runtime/RuntimeLocator.cpp
    runtime/LlamaServerProcess.h
    runtime/LlamaServerProcess.cpp
    runtime/ProcessGuard.h
    runtime/ServerOwner.h
    runtime/ServerOwner.cpp
    runtime/DownloadTask.h
    runtime/DownloadTask.cpp
    runtime/DownloadManager.h
    runtime/DownloadManager.cpp
    runtime/DownloadGroup.h
    runtime/DownloadGroup.cpp
    runtime/RuntimeController.h
    runtime/RuntimeController.cpp
    runtime/ConnectionProbe.h
    runtime/ConnectionProbe.cpp
    runtime/RuntimeLog.h
    runtime/RuntimeLog.cpp
    runtime/SelfTestController.h
    runtime/SelfTestController.cpp
    runtime/SingleInstanceGuard.h
    runtime/SingleInstanceGuard.cpp
    runtime/ReleaseAsset.h
    runtime/ReleaseCatalog.h
    runtime/ReleaseCatalog.cpp
    runtime/RuntimeInstaller.h
    runtime/RuntimeInstaller.cpp
    runtime/ArchiveExtractor.h
    runtime/ArchiveExtractor.cpp
    runtime/ZipWriter.h
    runtime/ZipWriter.cpp
    runtime/InstallTransaction.h
    runtime/InstallTransaction.cpp
    runtime/ModelPreset.h
    runtime/ModelPreset.cpp
    runtime/ModelCatalog.h
    runtime/ModelCatalog.cpp
    runtime/ModelInstallTransaction.h
    runtime/ModelInstallTransaction.cpp
    runtime/ModelPresetCatalog.h
    runtime/ModelPresetCatalog.cpp
    runtime/ModelRegistry.h
    runtime/ModelRegistry.cpp
    runtime/ModelInstaller.h
    runtime/ModelInstaller.cpp
    runtime/ModelMemoryEstimator.h
    runtime/ModelMemoryEstimator.cpp
    runtime/HardwareInfo.h
    runtime/HardwareInfo.cpp
    runtime/LaunchProfileStore.h
    runtime/LaunchProfileStore.cpp
    runtime/LaunchParametersModel.h
    runtime/LaunchParametersModel.cpp
    runtime/LogDocumentSync.h
    runtime/LogDocumentSync.cpp
)
target_include_directories(gladocr_runtime PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(gladocr_runtime
    # Qt6::Qml is PUBLIC: SelfTestController.h / ModelInstaller.h include
    # <QQmlEngine>, so consumers need the include path
    PUBLIC gladocr_config gladocr_core gladocr_models Qt6::Qml
    PRIVATE Qt6::Core Qt6::Gui Qt6::Network Qt6::Concurrent Qt6::Quick ZLIB::ZLIB
)

# One ProcessGuard implementation per platform; the other two are stubs, so the
# class always has a definition. The same split carries the GPU probe
# (HardwareInfo_win: DXGI, HardwareInfo_mac: Metal, HardwareInfo_linux: none).
if(WIN32)
    target_sources(gladocr_runtime PRIVATE
        ${CMAKE_SOURCE_DIR}/src/runtime/ProcessGuard_win.cpp
        ${CMAKE_SOURCE_DIR}/src/runtime/HardwareInfo_win.cpp)
elseif(APPLE)
    target_sources(gladocr_runtime PRIVATE
        ${CMAKE_SOURCE_DIR}/src/runtime/ProcessGuard_mac.cpp
        ${CMAKE_SOURCE_DIR}/src/runtime/HardwareInfo_mac.mm)
    find_library(METAL_FRAMEWORK Metal REQUIRED)
    target_link_libraries(gladocr_runtime PRIVATE ${METAL_FRAMEWORK})
else()
    target_sources(gladocr_runtime PRIVATE
        ${CMAKE_SOURCE_DIR}/src/runtime/ProcessGuard_linux.cpp
        ${CMAKE_SOURCE_DIR}/src/runtime/HardwareInfo_linux.cpp)
endif()

# ---- gladocr_app ---------------------------------------------------------------
qt_add_library(gladocr_app STATIC
    app/AppController.h
    app/AppController.cpp
    app/AvailabilityPresenter.h
    app/AvailabilityPresenter.cpp
    app/AutoPipelineStage.h
    app/AutoPipelineController.h
    app/AutoPipelineController.cpp
    app/AutoPipelineStages.h
    app/AutoPipelineStages.cpp
    app/BlockInspector.h
    app/BlockInspector.cpp
    app/ProjectController.h
    app/ProjectController.cpp
    app/BlockGroupFilterModel.h
    app/BlockGroupFilterModel.cpp
    app/BlockTextHighlighter.h
    app/BlockTextHighlighter.cpp
    app/DocumentModel.h
    app/DocumentModel.cpp
    app/EditorBridge.h
    app/EditorBridge.cpp
    app/Exporter.h
    app/Exporter.cpp
    app/LruImageCache.h
    app/CandidateRenderer.h
    app/CandidateRenderer.cpp
    app/ExportRenderer.h
    app/ExportRenderer.cpp
    app/I18n.h
    app/I18n.cpp
    app/ModelRequestController.h
    app/ModelRequestController.cpp
    app/OcrImageProvider.h
    app/OcrImageProvider.cpp
    app/BoxListModel.h
    app/BoxListModel.cpp
    app/PageListModel.h
    app/PageListModel.cpp
    app/PageEditStore.h
    app/PageEditStore.cpp
    app/PageIndex.h
    app/PageOrientation.h
    app/PageOrientation.cpp
    app/PagePreparer.h
    app/PagePreparer.cpp
    app/OrientationController.h
    app/OrientationController.cpp
    app/PageRotation.h
    app/PageRotation.cpp
    app/ProblemLog.h
    app/ProblemLog.cpp
    app/ProjectStore.h
    app/ProjectStore.cpp
    app/BlockWorkList.h
    app/BlockWorkList.cpp
    app/BlockRunGate.h
    app/BlockRunGate.cpp
    app/BlockQueue.h
    app/BlockQueue.cpp
    app/DecisionQueue.h
    app/DecisionQueue.cpp
    app/RecheckQueue.h
    app/RecheckQueue.cpp
    app/RemedyQueue.h
    app/RemedyQueue.cpp
    app/RemedyLegs.h
    app/RemedyLegs.cpp
    app/CheckController.h
    app/CheckController.cpp
    app/DecisionController.h
    app/DecisionController.cpp
    app/FixController.h
    app/FixController.cpp
    app/LayoutController.h
    app/LayoutController.cpp
    app/VerificationPromptStore.h
    app/VerificationPromptStore.cpp
    app/ExportController.h
    app/ExportController.cpp
    app/UiController.h
    app/UiController.cpp
    app/WindowPlacement.h
    app/WindowPlacement.cpp
    app/PdfDocument.h
    app/PdfDocument.cpp
)
target_include_directories(gladocr_app PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(gladocr_app
    # Qt6::Qml is PUBLIC for the same reason as in gladocr_runtime (UiController.h).
    PUBLIC gladocr_runtime gladocr_config gladocr_core gladocr_models gladocr_parsers Qt6::Qml
    PRIVATE Qt6::Core Qt6::Gui Qt6::Network Qt6::Concurrent Qt6::Pdf Qt6::Quick
            Qt6::WebEngineCore ZLIB::ZLIB
)

# DjVu input support is compiled only when DjVuLibre was found.
# Without it the app builds and opening .djvu files reports a clear error.
# Only the *implementation* is conditional: DocumentModel.h includes
# DjVuDocument.h unconditionally (it only forward-declares the ddjvu_* structs),
# so the class layout does not depend on the dependency.
if(GLADOCR_DJVU_AVAILABLE)
    target_sources(gladocr_app PRIVATE
        app/DjVuDocument.h
        app/DjVuDocument.cpp
    )
    target_link_libraries(gladocr_app PRIVATE DjVuLibre::DjVuLibre)
    target_compile_definitions(gladocr_app PUBLIC GLADOCR_HAVE_DJVU)
endif()

# ---- gladocr (the executable) --------------------------------------------------
qt_add_executable(gladocr
    main.cpp
)

target_link_libraries(gladocr PRIVATE
    gladocr_app
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Concurrent
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Pdf
    Qt6::WebEngineCore
    Qt6::WebEngineQuick
    ZLIB::ZLIB
)

if(GLADOCR_DJVU_AVAILABLE)
    target_link_libraries(gladocr PRIVATE DjVuLibre::DjVuLibre)
    if(WIN32)
        add_custom_command(TARGET gladocr POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:DjVuLibre::DjVuLibre>"
                "$<TARGET_FILE_DIR:gladocr>"
            COMMENT "Copying DjVuLibre DLL beside gladocr.exe"
            VERBATIM
        )
        if(TARGET DjVuLibre::JpegRuntime)
            add_custom_command(TARGET gladocr POST_BUILD
                COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                    "$<TARGET_FILE:DjVuLibre::JpegRuntime>"
                    "$<TARGET_FILE_DIR:gladocr>"
                COMMENT "Copying the JPEG runtime DLL beside gladocr.exe"
                VERBATIM
            )
        endif()
    endif()
endif()

# The zlib import library resolved by find_package(ZLIB) may be a DLL import
# (vcpkg x64-windows is): the loader then needs that DLL beside every exe,
# which is the same bin/ directory for the app and all tests. Skipped when the
# runtime DLL cannot be located (a static zlib needs nothing here).
if(WIN32)
    get_filename_component(_zlib_lib_dir "${ZLIB_LIBRARY_RELEASE}" DIRECTORY)
    find_file(GLADOCR_ZLIB_RUNTIME_DLL
        NAMES z.dll zlib.dll zlib1.dll
        HINTS "${_zlib_lib_dir}/../bin" "${_zlib_lib_dir}"
    )
    if(GLADOCR_ZLIB_RUNTIME_DLL)
        add_custom_command(TARGET gladocr POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${GLADOCR_ZLIB_RUNTIME_DLL}" "$<TARGET_FILE_DIR:gladocr>"
            COMMENT "Copying the zlib runtime DLL beside gladocr.exe"
            VERBATIM
        )
    endif()
    unset(GLADOCR_ZLIB_RUNTIME_DLL CACHE)
endif()

qt_add_resources(gladocr "app_conf"
    PREFIX "/"
    BASE "${CMAKE_SOURCE_DIR}/resources"
    FILES
        "${CMAKE_SOURCE_DIR}/resources/qtquickcontrols2.conf"
)

qt_add_resources(gladocr "app_profiles"
    PREFIX "/profiles"
    BASE "${CMAKE_SOURCE_DIR}/resources/profiles"
    FILES
        "${CMAKE_SOURCE_DIR}/resources/profiles/serverLaunch.json"
        "${CMAKE_SOURCE_DIR}/resources/profiles/labels.json"
)

# One file per model, all under :/profiles/models — the loader walks the
# directory, so a new model is a new file and no list to maintain.
# CONFIGURE_DEPENDS keeps that promise at build time too: without it a profile
# added after the configure is simply absent from the binary, and the catalog
# looks like it never existed.
file(GLOB MODEL_PROFILE_FILES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/resources/profiles/models/*.json")
qt_add_resources(gladocr "app_model_profiles"
    PREFIX "/profiles/models"
    BASE "${CMAKE_SOURCE_DIR}/resources/profiles/models"
    FILES ${MODEL_PROFILE_FILES}
)

# The request profiles: the shared prompt texts of the fix and decision tasks
# (ADR 182). Same one-file-per-profile rule as the model profiles.
file(GLOB REQUEST_PROFILE_FILES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/resources/profiles/requests/*.json")
qt_add_resources(gladocr "app_request_profiles"
    PREFIX "/profiles/requests"
    BASE "${CMAKE_SOURCE_DIR}/resources/profiles/requests"
    FILES ${REQUEST_PROFILE_FILES}
)

file(GLOB_RECURSE PREVIEW_FILES
    "${CMAKE_SOURCE_DIR}/resources/preview/*")
list(FILTER PREVIEW_FILES EXCLUDE REGEX "\\.DS_Store$")

qt_add_resources(gladocr "preview"
    PREFIX "/preview"
    BASE "${CMAKE_SOURCE_DIR}/resources/preview"
    FILES ${PREVIEW_FILES}
)

file(GLOB_RECURSE EDITOR_FILES
    "${CMAKE_SOURCE_DIR}/resources/editor/*")
list(FILTER EDITOR_FILES EXCLUDE REGEX "\\.DS_Store$")

qt_add_resources(gladocr "editor"
    PREFIX "/editor"
    BASE "${CMAKE_SOURCE_DIR}/resources/editor"
    FILES ${EDITOR_FILES}
)

# --- App icon ------------------------------------------------------------------
# Multi-resolution raster icons embedded for the window / taskbar icon on every
# platform, plus the vector source for reference and future use.
file(GLOB_RECURSE ICON_PNG_FILES
    "${CMAKE_SOURCE_DIR}/resources/icons/gladocr-[0-9]*.png")

qt_add_resources(gladocr "app_icons"
    PREFIX "/icons"
    BASE "${CMAKE_SOURCE_DIR}/resources/icons"
    FILES ${ICON_PNG_FILES}
        "${CMAKE_SOURCE_DIR}/resources/icons/app-icon.svg"
)

# --- UI icon set (Lucide, ISC) --------------------------------------------------
# Monochrome 24x24 stroke SVGs, colorized at runtime by Common/Icon.qml.
file(GLOB UI_ICON_FILES CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/resources/icons/ui/*.svg")

qt_add_resources(gladocr "ui_icons"
    PREFIX "/icons/ui"
    BASE "${CMAKE_SOURCE_DIR}/resources/icons/ui"
    FILES ${UI_ICON_FILES}
)

# --- Windows: embed the .ico as the executable resource icon -------------------
if(WIN32)
    target_sources(gladocr PRIVATE
        "${CMAKE_SOURCE_DIR}/resources/icons/gladocr.rc")
endif()

# --- macOS: .icns for the application bundle -----------------------------------
# A self-contained .app bundle is the reliable way to ship on macOS: Qt
# frameworks and plugins are copied into the bundle and their install names
# rewritten to @executable_path (via qt_generate_deploy_app_script, hardened
# runtime enabled). A bundle does NOT depend on DYLD_* environment variables,
# so it is immune to the Homebrew QtCore mix-up that breaks a dev-run launched
# from Qt Creator (see the DYLD_FRAMEWORK_PATH guard in CMakeLists.txt and
# scripts/run-macos.sh). Build a bundle with:
#   cmake -S . -B build/bundle -DGLADOCR_MACOS_APP_BUNDLE=ON ...
#   cmake --build build/bundle
#   cmake --install build/bundle --prefix build/bundle/install
#   open build/bundle/install/gladocr.app
option(GLADOCR_MACOS_APP_BUNDLE "Build gladocr as a macOS .app bundle" OFF)
if(APPLE)
    set(MACOSX_BUNDLE_ICON_FILE gladocr.icns)
    set(app_icon_macos "${CMAKE_SOURCE_DIR}/resources/icons/gladocr.icns")
    set_source_files_properties(${app_icon_macos} PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources")
    if(GLADOCR_MACOS_APP_BUNDLE)
        set_target_properties(gladocr PROPERTIES MACOSX_BUNDLE TRUE)
        target_sources(gladocr PRIVATE ${app_icon_macos})

        # Stage the .app bundle and deploy Qt runtime dependencies into it
        # (Qt frameworks, plugins incl. Qt WebEngine, translations).
        install(TARGETS gladocr
            BUNDLE DESTINATION .
        )
        qt_generate_deploy_app_script(
            TARGET gladocr
            OUTPUT_SCRIPT deploy_gladocr_script
            NO_UNSUPPORTED_PLATFORM_ERROR
            DEPLOY_TOOL_OPTIONS -hardened-runtime
        )
        install(SCRIPT "${deploy_gladocr_script}")
    endif()
endif()

target_include_directories(gladocr PRIVATE ${CMAKE_SOURCE_DIR}/src)

target_compile_definitions(gladocr PRIVATE
    PROJECT_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

# The QML tree is a real module: the file list is globbed, so a new .qml file
# no longer has to be added by hand, and qmllint/qmlcachegen can resolve the
# module. Files land as qrc:/qt/qml/GladOCR/… (main.cpp loads that URL). The
# C++ singletons are still registered by hand in main.cpp
# (qmlRegisterSingletonInstance); the QML API is unchanged either way.
#
# The module is declared in the target's own directory and the .qml files live
# under src/qml (ADR 176): qt_add_qml_module only registers the executable's
# metatypes/qmltyperegistration chain correctly when called from the target's
# directory, and qmlcachegen derives its output names from the file path
# relative to that directory — a "resources/qml" location used to produce the
# "../resources/qml" spelling that Win32 cannot turn into directories
# ("dependent 'src\gladocr_autogen\timestamp' does not exist" was the root
# placement's failure mode on NMake/JOM).
file(GLOB_RECURSE GLADOCR_QML_FILES CONFIGURE_DEPENDS
     "${CMAKE_CURRENT_SOURCE_DIR}/qml/*.qml")
list(FILTER GLADOCR_QML_FILES EXCLUDE REGEX "/scratch/")  # scratch: not shipped

# qt_add_qml_module resolves every QML file to an absolute path and then needs
# QT_RESOURCE_ALIAS to derive its path inside the module. The alias is
# relative to src/qml, so the module keeps the subdirectory layout
# (MainWindow/, Settings/, Common/, Setup/).
foreach(_qml IN LISTS GLADOCR_QML_FILES)
    file(RELATIVE_PATH _alias "${CMAKE_CURRENT_SOURCE_DIR}/qml" "${_qml}")
    set_source_files_properties("${_qml}" PROPERTIES QT_RESOURCE_ALIAS "${_alias}")
endforeach()

# The QML singletons must be marked as such for the build system too:
# without QT_QML_SINGLETON_TYPE the generated qmldir lists them as ordinary
# component types, and `Theme.accent` then reads a property off the *type*
# (undefined) instead of off the singleton instance. `pragma Singleton` in the
# file is what the engine sees; this property is what qmldir/qmllint see.
# BlockNames and RoleProfiles live in the module root, not in a subdirectory,
# because qmllint resolves a singleton through the *nearest* qmldir and a
# subdirectory qmldir (generated per directory) does not declare it.
foreach(_singleton Theme.qml BlockNames.qml RoleProfiles.qml PageStatus.qml BlockFrame.qml TaskStatus.qml)
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/qml/${_singleton}"
        PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
endforeach()

qt_add_qml_module(gladocr
    URI GladOCR
    VERSION 1.0
    QML_FILES ${GLADOCR_QML_FILES}
    QML_FILES
)

# The .qm goes into the app's resources as it stands — the app loads it from
# ":/i18n/gladocr_ru.qm". QM_FILES_OUTPUT_VARIABLE must not be used here: it
# redirects the .qm files away from the target's resources, and the app would
# silently fall back to English (the resource is then nowhere to be found).
qt_add_translations(gladocr
    TS_FILES
        "${CMAKE_SOURCE_DIR}/resources/i18n/gladocr_ru.ts"
)
# The tests read the built catalog: the words of the app are checked against
# it, not against a copy of the strings.
set_property(GLOBAL PROPERTY GLADOCR_QM_FILE "${CMAKE_CURRENT_BINARY_DIR}/gladocr_ru.qm")

# --- macOS dev-build launcher -------------------------------------------------
# Qt Creator's run step puts its own DYLD_FRAMEWORK_PATH into the launched
# process; that value may list /opt/homebrew lib BEFORE the installed Qt's dirs
# (Homebrew Qt). dyld searches that variable first for any ".framework" name, so
# the app can mix Qt versions and die at startup ("Symbol not found: ...
# QtPrivate_6_10_3"). No binary-side change can beat that variable, so for DEV
# builds we ship a small launcher (the build output "gladocr" is the launcher;
# the real binary is "gladocr.real" beside it) that re-execs the binary with a
# clean environment.
#
# The launcher is a Mach-O executable and not a shell script: Qt Creator starts
# the app through "disclaim", and a process started that way may not exec an
# interpreted file — a script wrapper fails with "Operation not permitted"
# (exit 126) before the app starts (ADR 359).
#
# The .app bundle does NOT need this: macdeployqt copies the frameworks into the
# bundle and rewrites install names (@executable_path) + hardened runtime strips
# DYLD_*, so we skip the launcher in bundle mode.
if(APPLE AND NOT GLADOCR_MACOS_APP_BUNDLE)
    add_executable(gladocr_launcher "${CMAKE_SOURCE_DIR}/scripts/gladocr-launcher.cpp")
    set_target_properties(gladocr_launcher PROPERTIES
        OUTPUT_NAME gladocr-launcher
        AUTOMOC OFF
        CXX_STANDARD 20
        CXX_STANDARD_REQUIRED ON
    )
    add_dependencies(gladocr gladocr_launcher)
    # A changed launcher must reach bin/gladocr, and that file IS the link
    # output — so the link has to run again when the launcher is rebuilt.
    set_property(TARGET gladocr APPEND PROPERTY LINK_DEPENDS "$<TARGET_FILE:gladocr_launcher>")
    add_custom_command(TARGET gladocr POST_BUILD
        COMMENT "Wrapping gladocr in the macOS DYLD_*-clean launcher"
        # 1) keep the freshly linked real binary as gladocr.real (the linker just
        #    rewrote $<TARGET_FILE:gladocr>, so this always captures the real file)
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:gladocr>" "$<TARGET_FILE:gladocr>.real"
        # 2) give the binary a stable code identity, so the Keychain keeps the
        #    API key across rebuilds (ADR 232). A no-op when the developer has
        #    not created the identity (scripts/macos-dev-sign.sh --create).
        COMMAND sh "${CMAKE_SOURCE_DIR}/scripts/macos-dev-sign.sh" --sign "$<TARGET_FILE:gladocr>.real"
        # 3) replace the build output with the launcher
        COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:gladocr_launcher>" "$<TARGET_FILE:gladocr>"
        VERBATIM
    )
endif()
