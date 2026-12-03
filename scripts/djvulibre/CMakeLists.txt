cmake_minimum_required(VERSION 3.21)

# A CMake wrapper around the upstream DjVuLibre sources.
#
# Upstream ships no CMake build and its Visual Studio solution is 32-bit
# only, so neither can produce the x64 MSVC library the application links
# against. This wrapper builds the library itself from the upstream sources
# with the defines that solution uses, and installs the layout the project
# expects (include/libdjvu, lib/<config>, bin/<config>).
#
# The library needs no zlib: the BZZ chunk codec it uses is part of the
# sources. The JPEG decoder is optional and follows libjpeg-turbo, which the
# vcpkg manifest next to this file installs.

project(djvulibre LANGUAGES CXX)

set(DJVULIBRE_SOURCE_DIR "" CACHE PATH "The DjVuLibre source tree (the one with libdjvu/)")

if(NOT DJVULIBRE_SOURCE_DIR OR NOT EXISTS "${DJVULIBRE_SOURCE_DIR}/libdjvu/ddjvuapi.h")
    message(FATAL_ERROR
        "DJVULIBRE_SOURCE_DIR must point at an unpacked DjVuLibre source tree "
        "(the directory that holds libdjvu/ddjvuapi.h)")
endif()

file(GLOB DJVULIBRE_SOURCES CONFIGURE_DEPENDS "${DJVULIBRE_SOURCE_DIR}/libdjvu/*.cpp")
file(GLOB DJVULIBRE_HEADERS "${DJVULIBRE_SOURCE_DIR}/libdjvu/*.h")

add_library(djvulibre SHARED ${DJVULIBRE_SOURCES})
target_include_directories(djvulibre PRIVATE "${DJVULIBRE_SOURCE_DIR}/libdjvu")

# The upstream sources are pre-C++11; they still use "register" and the
# throw() specifications of that era.
set_target_properties(djvulibre PROPERTIES
    CXX_STANDARD 14
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF)

# The feature macros of the upstream Visual Studio project, plus the headers
# MSVC really has. HAVE_CONFIG_H stays undefined: the sources then do not
# expect a config.h, which only the autotools build generates.
target_compile_definitions(djvulibre PRIVATE
    HAVE_NAMESPACES
    HAVE_EXCEPTIONS
    HAVE_INTTYPES_H
    HAVE_LONG_LONG_INT
    HAVE_MBSTATE_T
    HAVE_NEW_H
    HAVE_SNPRINTF
    HAVE_STDDEF_H
    HAVE_STDINT_H
    HAVE_STDINCLUDES
    HAVE_STDLIB_H
    HAVE_STRERROR
    HAVE_VSNPRINTF
    HAVE_WCHAR_H
    WIN32
    DJVUAPI_EXPORT
    DDJVUAPI_EXPORT
    MINILISPAPI_EXPORT)

if(MSVC)
    # C4251/C4275: the upstream sources export STL members without dllexport -
    # their own solution suppresses the warnings the same way.
    target_compile_options(djvulibre PRIVATE /W3 /wd4244 /wd4251 /wd4267 /wd4275 /wd4996 /utf-8)
endif()

# The JPEG decoder is optional: without it the library cannot decode the
# JPEG-compressed pages of a scanned document.
find_package(JPEG)
if(JPEG_FOUND)
    target_compile_definitions(djvulibre PRIVATE NEED_JPEG_DECODER)
    target_link_libraries(djvulibre PRIVATE JPEG::JPEG)
    message(STATUS "DjVuLibre: the JPEG decoder is enabled (${JPEG_LIBRARIES})")
    # The JPEG codec is a separate DLL, and djvulibre.dll imports it: the
    # prefix has to carry it, or the installed library does not load.
    if(WIN32)
        get_target_property(_gladocr_jpeg_lib JPEG::JPEG IMPORTED_LOCATION_${CMAKE_BUILD_TYPE})
        if(NOT _gladocr_jpeg_lib)
            get_target_property(_gladocr_jpeg_lib JPEG::JPEG IMPORTED_LOCATION)
        endif()
        get_filename_component(_gladocr_jpeg_lib_dir "${_gladocr_jpeg_lib}" DIRECTORY)
        if(CMAKE_BUILD_TYPE STREQUAL "Debug")
            set(_gladocr_jpeg_bin_dirs "${_gladocr_jpeg_lib_dir}/../../debug/bin"
                "${_gladocr_jpeg_lib_dir}/../../bin")
        else()
            set(_gladocr_jpeg_bin_dirs "${_gladocr_jpeg_lib_dir}/../../bin"
                "${_gladocr_jpeg_lib_dir}/../../debug/bin")
        endif()
        find_file(_gladocr_jpeg_dll NAMES jpeg62.dll jpeg.dll libjpeg.dll
            HINTS ${_gladocr_jpeg_bin_dirs})
        if(_gladocr_jpeg_dll)
            install(FILES "${_gladocr_jpeg_dll}" DESTINATION bin/$<CONFIG>)
            message(STATUS "DjVuLibre: the JPEG runtime is ${_gladocr_jpeg_dll}")
        else()
            message(WARNING "DjVuLibre: the JPEG runtime DLL was not found - the "
                "installed djvulibre.dll will not load")
        endif()
    endif()
else()
    message(WARNING
        "DjVuLibre: the JPEG decoder is disabled - JPEG-compressed pages of a "
        "scanned document cannot be decoded")
endif()

# The name the project looks for: djvulibre.dll next to djvulibre.lib.
set_target_properties(djvulibre PROPERTIES OUTPUT_NAME djvulibre)

install(TARGETS djvulibre
    RUNTIME DESTINATION bin/$<CONFIG>
    ARCHIVE DESTINATION lib/$<CONFIG>
    LIBRARY DESTINATION lib/$<CONFIG>)
install(FILES ${DJVULIBRE_HEADERS} DESTINATION include/libdjvu)
