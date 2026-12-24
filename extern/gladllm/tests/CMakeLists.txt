# A zlib that is a DLL has to sit beside every exe. The copy is skipped when
# the lookup finds nothing: a static zlib needs none, and under the vcpkg
# toolchain find_file is re-rooted, but vcpkg then copies the DLL itself.
if(WIN32)
    get_filename_component(_gladllm_zlib_lib_dir "${ZLIB_LIBRARY_RELEASE}" DIRECTORY)
    find_file(GLADLLM_ZLIB_RUNTIME_DLL
        NAMES z.dll zlib.dll zlib1.dll
        HINTS "${_gladllm_zlib_lib_dir}/../bin" "${_gladllm_zlib_lib_dir}"
    )
    set(_gladllm_zlib_dll "${GLADLLM_ZLIB_RUNTIME_DLL}")
    unset(GLADLLM_ZLIB_RUNTIME_DLL CACHE)
endif()

function(gladllm_add_test)
    set(_gladllm_options)
    set(_gladllm_single NAME)
    set(_gladllm_multi SOURCES LIBS)
    cmake_parse_arguments(PARSE_ARGV 0 _gladllm "${_gladllm_options}" "${_gladllm_single}" "${_gladllm_multi}")

    qt_add_executable(${_gladllm_NAME} ${_gladllm_SOURCES})
    target_link_libraries(${_gladllm_NAME} PRIVATE Qt6::Test gladllm ${_gladllm_LIBS})
    add_test(NAME ${_gladllm_NAME} COMMAND ${_gladllm_NAME})

    if(WIN32 AND _gladllm_zlib_dll)
        add_custom_command(TARGET ${_gladllm_NAME} POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${_gladllm_zlib_dll}" "$<TARGET_FILE_DIR:${_gladllm_NAME}>"
            COMMENT "Copying the zlib runtime DLL beside ${_gladllm_NAME}.exe"
            VERBATIM
        )
    endif()
endfunction()

# Test double: a local llama-server stand-in. It is NOT registered via add_test;
# the transport and runtime tests spawn it as a real child process.
qt_add_executable(mock_llama_server mock_llama_server.cpp)
target_link_libraries(mock_llama_server PRIVATE
    Qt6::Core
    Qt6::Network
)

# The test builds ZIP fixtures with crc32 and includes <zlib.h> directly, so
# it links zlib itself rather than through gladllm.
gladllm_add_test(NAME test_archive_extractor
    SOURCES test_archive_extractor.cpp
    LIBS ZLIB::ZLIB
)

gladllm_add_test(NAME test_staged_install
    SOURCES test_staged_install.cpp
)

gladllm_add_test(NAME test_http_client
    SOURCES test_http_client.cpp
)

gladllm_add_test(NAME test_download_manager
    SOURCES test_download_manager.cpp
)

gladllm_add_test(NAME test_llama_client
    SOURCES test_llama_client.cpp
)
target_compile_definitions(test_llama_client PRIVATE
    GLADLLM_MOCK_SERVER="$<TARGET_FILE:mock_llama_server>"
)

gladllm_add_test(NAME test_capabilities
    SOURCES test_capabilities.cpp
)

gladllm_add_test(NAME test_runtime_locator
    SOURCES test_runtime_locator.cpp
)
target_compile_definitions(test_runtime_locator PRIVATE
    GLADLLM_MOCK_SERVER="$<TARGET_FILE:mock_llama_server>"
)

gladllm_add_test(NAME test_host_info
    SOURCES test_host_info.cpp
)

gladllm_add_test(NAME test_release_catalog
    SOURCES test_release_catalog.cpp
)

gladllm_add_test(NAME test_hardware_info
    SOURCES test_hardware_info.cpp
)

gladllm_add_test(NAME test_fake_settings
    SOURCES test_fake_settings.cpp
)

gladllm_add_test(NAME test_known_models
    SOURCES test_known_models.cpp
)

gladllm_add_test(NAME test_installed_state
    SOURCES test_installed_state.cpp
)

gladllm_add_test(NAME test_task_registry
    SOURCES test_task_registry.cpp
)

gladllm_add_test(NAME test_model_registry
    SOURCES test_model_registry.cpp
)

gladllm_add_test(NAME test_profile_storage
    SOURCES test_profile_storage.cpp
)

gladllm_add_test(NAME test_server_process
    SOURCES test_server_process.cpp
)
target_compile_definitions(test_server_process PRIVATE
    GLADLLM_MOCK_SERVER="$<TARGET_FILE:mock_llama_server>"
)

gladllm_add_test(NAME test_runtime_controller
    SOURCES test_runtime_controller.cpp
)
target_compile_definitions(test_runtime_controller PRIVATE
    GLADLLM_MOCK_SERVER="$<TARGET_FILE:mock_llama_server>"
)

gladllm_add_test(NAME test_runtime_lifetime
    SOURCES test_runtime_lifetime.cpp
    LIBS Qt6::Qml
)

gladllm_add_test(NAME test_model_installer_tasks
    SOURCES test_model_installer_tasks.cpp
)

gladllm_add_test(NAME test_module_resources
    SOURCES test_module_resources.cpp
)

gladllm_add_test(NAME test_runtime_installer
    SOURCES test_runtime_installer.cpp
)

gladllm_add_test(NAME test_install_lock
    SOURCES test_install_lock.cpp
)

gladllm_add_test(NAME test_install_transaction
    SOURCES test_install_transaction.cpp
    LIBS ZLIB::ZLIB
)
target_compile_definitions(test_install_transaction PRIVATE
    GLADLLM_MOCK_SERVER="$<TARGET_FILE:mock_llama_server>"
)

gladllm_add_test(NAME test_connection_probe
    SOURCES test_connection_probe.cpp
)
target_compile_definitions(test_connection_probe PRIVATE
    GLADLLM_MOCK_SERVER="$<TARGET_FILE:mock_llama_server>"
)

gladllm_add_test(NAME test_launch_profile
    SOURCES test_launch_profile.cpp
)

gladllm_add_test(NAME test_launch_config
    SOURCES test_launch_config.cpp
)

gladllm_add_test(NAME test_model_catalog
    SOURCES test_model_catalog.cpp
)

gladllm_add_test(NAME test_model_install_transaction
    SOURCES test_model_install_transaction.cpp
)

gladllm_add_test(NAME test_model_installer
    SOURCES test_model_installer.cpp
)

gladllm_add_test(NAME test_model_memory_estimator
    SOURCES test_model_memory_estimator.cpp
)

gladllm_add_test(NAME test_model_preset_catalog
    SOURCES test_model_preset_catalog.cpp
)

# A test without an explicit TIMEOUT gets 300 s and a headless platform, so a
# hang fails the run instead of blocking ctest forever. An explicit entry wins:
# the loop only appends a platform that is not set yet.
get_property(_gladllm_all_tests DIRECTORY PROPERTY TESTS)
foreach(_gladllm_test IN LISTS _gladllm_all_tests)
    get_property(_gladllm_timeout TEST ${_gladllm_test} PROPERTY TIMEOUT)
    if(NOT _gladllm_timeout)
        set_tests_properties(${_gladllm_test} PROPERTIES TIMEOUT 300)
    endif()
    get_property(_gladllm_env TEST ${_gladllm_test} PROPERTY ENVIRONMENT)
    list(FIND _gladllm_env "QT_QPA_PLATFORM=offscreen" _gladllm_has_offscreen)
    if(_gladllm_has_offscreen EQUAL -1)
        list(APPEND _gladllm_env "QT_QPA_PLATFORM=offscreen")
        set_tests_properties(${_gladllm_test} PROPERTIES ENVIRONMENT "${_gladllm_env}")
    endif()
endforeach()
unset(_gladllm_all_tests)
unset(_gladllm_test)
unset(_gladllm_timeout)
unset(_gladllm_env)
unset(_gladllm_has_offscreen)
