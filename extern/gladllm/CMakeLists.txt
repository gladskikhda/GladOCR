cmake_minimum_required(VERSION 3.21)

option(GLADLLM_BUILD_TESTS "Build the unit tests of gladllm" ON)

# Configured on its own (cmake -S extern/gladllm) the module is the project and
# sets up Qt, zlib, the warnings and the C++ standard itself; added by a host
# (add_subdirectory) it inherits all of that and must not repeat it.
# PROJECT_IS_TOP_LEVEL cannot tell the two apart: a directory that calls no
# project() of its own inherits the host's value, which is true.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(GladLLM LANGUAGES CXX)
    if(APPLE)
        enable_language(OBJCXX)
    endif()

    if(MSVC)
        add_compile_options(/utf-8)
        # /W4 is MSVC's -Wall -Wextra; these four fire on every Qt header.
        add_compile_options(/W4 /wd4100 /wd4127 /wd4702 /wd4996)
    else()
        add_compile_options(-Wall -Wextra)
    endif()

    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)

    # Set before qt_standard_project_setup, which would default it elsewhere on Windows.
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

    set(GLADLLM_QT_COMPONENTS Core Gui Network Concurrent LinguistTools)
    if(GLADLLM_BUILD_TESTS)
        list(APPEND GLADLLM_QT_COMPONENTS Test Qml)
    endif()
    find_package(Qt6 6.10 REQUIRED COMPONENTS ${GLADLLM_QT_COMPONENTS})
    find_package(ZLIB REQUIRED)
    # After find_package(Qt6): it reads the Qt version the find has set.
    qt_standard_project_setup(REQUIRES 6.10)
endif()

qt_add_library(gladllm STATIC
    gladllm/ArchiveExtractor.h
    gladllm/ArchiveExtractor.cpp
    gladllm/ByteSize.h
    gladllm/ByteSize.cpp
    gladllm/ChatExchange.h
    gladllm/CheckFailure.h
    gladllm/ConnectionConfig.h
    gladllm/ConnectionMode.h
    gladllm/ConnectionProbe.h
    gladllm/ConnectionProbe.cpp
    gladllm/DownloadGroup.h
    gladllm/DownloadGroup.cpp
    gladllm/DownloadManager.h
    gladllm/DownloadManager.cpp
    gladllm/DownloadTask.h
    gladllm/DownloadTask.cpp
    gladllm/FileDigest.h
    gladllm/FileDigest.cpp
    gladllm/HardwareInfo.h
    gladllm/HardwareInfo.cpp
    gladllm/HostInfo.h
    gladllm/HostInfo.cpp
    gladllm/HttpClient.h
    gladllm/HttpClient.cpp
    gladllm/InstallLockGuard.h
    gladllm/InstallLockGuard.cpp
    gladllm/InstallTransaction.h
    gladllm/InstallTransaction.cpp
    gladllm/InstalledBuildsModel.h
    gladllm/InstalledBuildsModel.cpp
    gladllm/InstalledFilesModel.h
    gladllm/InstalledFilesModel.cpp
    gladllm/InstalledReconcile.h
    gladllm/InstalledReconcile.cpp
    gladllm/InstalledState.h
    gladllm/InstalledState.cpp
    gladllm/KnownModels.h
    gladllm/KnownModels.cpp
    gladllm/LaunchParametersModel.h
    gladllm/LaunchParametersModel.cpp
    gladllm/LaunchProfile.h
    gladllm/LaunchProfile.cpp
    gladllm/LaunchProfileStore.h
    gladllm/LaunchProfileStore.cpp
    gladllm/LlamaClient.h
    gladllm/LlamaClient.cpp
    gladllm/LlamaServerProcess.h
    gladllm/LlamaServerProcess.cpp
    gladllm/ModelCatalog.h
    gladllm/ModelCatalog.cpp
    gladllm/ModelDescriptor.h
    gladllm/ModelInstaller.h
    gladllm/ModelInstaller.cpp
    gladllm/ModelInstallTransaction.h
    gladllm/ModelInstallTransaction.cpp
    gladllm/ModelMemoryEstimator.h
    gladllm/ModelMemoryEstimator.cpp
    gladllm/ModelPreset.h
    gladllm/ModelPreset.cpp
    gladllm/ModelPresetCatalog.h
    gladllm/ModelPresetCatalog.cpp
    gladllm/ModelQuantModel.h
    gladllm/ModelQuantModel.cpp
    gladllm/ModelRegistry.h
    gladllm/ModelRegistry.cpp
    gladllm/ModuleResources.h
    gladllm/ModuleResources.cpp
    gladllm/ProcessGuard.h
    gladllm/ProfileStorage.h
    gladllm/ProfileStorage.cpp
    gladllm/ProfileStore.h
    gladllm/ReleaseAsset.h
    gladllm/ReleaseCatalog.h
    gladllm/ReleaseCatalog.cpp
    gladllm/RequestJournal.h
    gladllm/RequestJournal.cpp
    gladllm/ResolvedConnection.h
    gladllm/RuntimeController.h
    gladllm/RuntimeController.cpp
    gladllm/RuntimeInstaller.h
    gladllm/RuntimeInstaller.cpp
    gladllm/RuntimeLocator.h
    gladllm/RuntimeLocator.cpp
    gladllm/RuntimePaths.h
    gladllm/RuntimePaths.cpp
    gladllm/RuntimeSettings.h
    gladllm/RuntimeState.h
    gladllm/SecretProvider.h
    gladllm/ServerCapabilities.h
    gladllm/ServerCapabilities.cpp
    gladllm/ServerLaunchConfig.h
    gladllm/ServerLaunchConfig.cpp
    gladllm/ServerOwner.h
    gladllm/ServerOwner.cpp
    gladllm/SingleInstanceGuard.h
    gladllm/SingleInstanceGuard.cpp
    gladllm/StagedInstall.h
    gladllm/StagedInstall.cpp
    gladllm/TaskRegistry.h
    gladllm/TaskRegistry.cpp
    gladllm/ZipWriter.h
    gladllm/ZipWriter.cpp
)

if(WIN32)
    target_sources(gladllm PRIVATE
        gladllm/ProcessGuard_win.cpp
        gladllm/HardwareInfo_win.cpp
    )
elseif(APPLE)
    target_sources(gladllm PRIVATE
        gladllm/ProcessGuard_mac.cpp
        gladllm/HardwareInfo_mac.mm
    )
    find_library(METAL_FRAMEWORK Metal REQUIRED)
    target_link_libraries(gladllm PRIVATE ${METAL_FRAMEWORK})
else()
    target_sources(gladllm PRIVATE
        gladllm/ProcessGuard_linux.cpp
        gladllm/HardwareInfo_linux.cpp
    )
endif()

target_include_directories(gladllm PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(gladllm PUBLIC Qt6::Core Qt6::Gui Qt6::Network Qt6::Concurrent ZLIB::ZLIB)

qt_add_resources(gladllm "gladllm_launch"
    PREFIX "/gladllm"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/resources"
    FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/resources/serverLaunch.json"
)

qt_add_lrelease(gladllm
    TS_FILES
        "${CMAKE_CURRENT_SOURCE_DIR}/i18n/gladllm_ru.ts"
    QM_FILES_OUTPUT_VARIABLE _gladllm_qm_files
)
qt_add_resources(gladllm "gladllm_translations"
    PREFIX "/gladllm/i18n"
    BASE "${CMAKE_CURRENT_BINARY_DIR}"
    FILES ${_gladllm_qm_files}
)

if(GLADLLM_BUILD_TESTS)
    if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
        enable_testing()
    endif()
    add_subdirectory(tests)
endif()
