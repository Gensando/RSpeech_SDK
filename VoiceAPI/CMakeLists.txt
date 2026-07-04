cmake_minimum_required(VERSION 3.16.0 FATAL_ERROR)

set(PROJECT_NAME VoiceAPI)

project(${PROJECT_NAME} CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(DLL_EXPORT ON)

################################################################################
# Cross-Platform Dependency Paths
################################################################################
if (DEFINED ENV{GITHUB_ACTIONS} OR EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../sherpa-onnx")
    set(DEFAULT_MODDING_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
else()
    if (WIN32)
        set(DEFAULT_MODDING_ROOT "E:/Modding")
    elseif (APPLE)
        set(DEFAULT_MODDING_ROOT "/Volumes/Modding")
    else ()
        set(DEFAULT_MODDING_ROOT "/mnt/e/Modding")
    endif()
endif()

set(DEPENDENCIES_ROOT "${DEFAULT_MODDING_ROOT}" CACHE PATH "Root folder for dependencies")
message(STATUS "Using DEPENDENCIES_ROOT: ${DEPENDENCIES_ROOT}")

################################################################################
# Options
################################################################################
if (WIN32)
    option(ENABLE_SAPI "Build with SAPI (Windows only)" OFF)
    option(USE_DIRECTML "Enable DirectML acceleration for Sherpa-ONNX (Windows only)" OFF)
else()
    set(ENABLE_SAPI OFF CACHE BOOL "SAPI is only supported on Windows" FORCE)
    set(USE_DIRECTML OFF CACHE BOOL "DirectML is only supported on Windows" FORCE)
endif()

option(ENABLE_SHERPA "Build with Sherpa-ONNX" ON)
option(USE_CUDA "Enable CUDA acceleration for Sherpa-ONNX" OFF)
option(VERBOSE "Verbose logging " OFF)

################################################################################
# Architecture checks (Cross-Platform)
################################################################################
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(STATUS "Targeting 64-bit architecture")
elseif(CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(STATUS "Targeting 32-bit architecture")
else()
    message(FATAL_ERROR "Unknown architecture!")
endif()

################################################################################
# Global configuration types
################################################################################
set(CMAKE_CONFIGURATION_TYPES "Debug" "Release" CACHE STRING "" FORCE)

################################################################################
# Common utils & Settings
################################################################################
include(CMake/Utils.cmake OPTIONAL)
include(CMake/GlobalSettingsInclude.cmake OPTIONAL)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

################################################################################
# Source groups
################################################################################
file(GLOB SourceFiles CONFIGURE_DEPENDS
        "src/*.cpp"
        "src/*.c"
)

set(Sources ${SourceFiles})
list(APPEND Sources "VoiceAPI.cpp")
source_group("Sources" FILES ${Sources})

################################################################################
# Target
################################################################################
add_library(${PROJECT_NAME} SHARED ${Sources})

if(NOT WIN32)
    set_target_properties(${PROJECT_NAME} PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/libs/include")
target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

target_include_directories(${PROJECT_NAME} PRIVATE "${DEPENDENCIES_ROOT}/pugixml-1.15/src")
target_sources(${PROJECT_NAME} PRIVATE "${DEPENDENCIES_ROOT}/pugixml-1.15/src/pugixml.cpp")

if(VERBOSE)
    target_compile_definitions(${PROJECT_NAME} PRIVATE VERBOSE)
endif()

################################################################################
# Engines
################################################################################
if(ENABLE_SAPI)
    target_compile_definitions(${PROJECT_NAME} PRIVATE USE_SAPI)
    target_sources(${PROJECT_NAME} PRIVATE src/Engines/SAPISpeechEngine.cpp)
endif()

if(ENABLE_SHERPA)
    target_compile_definitions(${PROJECT_NAME} PRIVATE USE_SHERPA)
    target_sources(${PROJECT_NAME} PRIVATE src/Engines/SherpaSpeechEngine.cpp)

    if(USE_CUDA)
        target_compile_definitions(${PROJECT_NAME} PRIVATE USE_CUDA)
        message(STATUS "Sherpa-ONNX: CUDA Enabled")
    elseif(USE_DIRECTML)
        target_compile_definitions(${PROJECT_NAME} PRIVATE USE_DIRECTML)
        message(STATUS "Sherpa-ONNX: DirectML Enabled")
    else()
        message(STATUS "Sherpa-ONNX: CPU Only")
    endif()

    if (WIN32)
        if (USE_CUDA)
            set(SHERPA_INSTALL_DIR "${DEPENDENCIES_ROOT}/sherpa-onnx/install-windows-cuda")
        elseif(USE_DIRECTML)
            set(SHERPA_INSTALL_DIR "${DEPENDENCIES_ROOT}/sherpa-onnx/install-windows-directml")
        else()
            set(SHERPA_INSTALL_DIR "${DEPENDENCIES_ROOT}/sherpa-onnx/install-windows")
        endif()
    elseif (APPLE)
        set(SHERPA_INSTALL_DIR "${DEPENDENCIES_ROOT}/sherpa-onnx/install-mac")
    else () # Linux / WSL
        if (USE_CUDA)
            set(SHERPA_INSTALL_DIR "${DEPENDENCIES_ROOT}/sherpa-onnx/install-linux-cuda")
        else()
            set(SHERPA_INSTALL_DIR "${DEPENDENCIES_ROOT}/sherpa-onnx/install-linux")
        endif()
    endif()

    message(STATUS "Linking Sherpa-ONNX from: ${SHERPA_INSTALL_DIR}")

    target_include_directories(${PROJECT_NAME} PRIVATE "${SHERPA_INSTALL_DIR}/include")
    target_link_directories(${PROJECT_NAME} PRIVATE "${SHERPA_INSTALL_DIR}/lib" "${SHERPA_INSTALL_DIR}/lib64")

    if(USE_CUDA)
        file(GLOB ONNX_INCLUDE_DIRS "${DEPENDENCIES_ROOT}/sherpa-onnx/onnxruntime-*-gpu-*/include")
    elseif(USE_DIRECTML)
        file(GLOB ONNX_INCLUDE_DIRS "${DEPENDENCIES_ROOT}/sherpa-onnx/build_directml/_deps/onnxruntime-src/build/native/include")
    else()
        if (WIN32)
            file(GLOB ONNX_INCLUDE_DIRS "${DEPENDENCIES_ROOT}/sherpa-onnx/build_cpu/_deps/onnxruntime-src/include")
        else()
            file(GLOB ONNX_INCLUDE_DIRS "${DEPENDENCIES_ROOT}/sherpa-onnx/build_linux_cpu/_deps/onnxruntime-src/include")
        endif()
    endif()

    if(ONNX_INCLUDE_DIRS)
        list(GET ONNX_INCLUDE_DIRS 0 ONNX_INCLUDE_DIR)
        message(STATUS "Found ONNX Runtime Include: ${ONNX_INCLUDE_DIR}")
        target_include_directories(${PROJECT_NAME} PRIVATE "${ONNX_INCLUDE_DIR}")
    else()
        message(WARNING "ONNX Runtime include directory not found! onnxruntime_cxx_api.h might be missing.")
    endif()

    if (WIN32)
        file(GLOB ALL_SHERPA_LIBS "${SHERPA_INSTALL_DIR}/lib/*.lib")
        if (ALL_SHERPA_LIBS)
            target_link_libraries(${PROJECT_NAME} PRIVATE ${ALL_SHERPA_LIBS})
        endif()

        file(GLOB ALL_SHERPA_DLLS
                "${SHERPA_INSTALL_DIR}/bin/*.dll"
                "${SHERPA_INSTALL_DIR}/lib/*.dll"
        )
        if (ALL_SHERPA_DLLS)
            list(FILTER ALL_SHERPA_DLLS EXCLUDE REGEX "onnxruntime_providers_tensorrt.*\\.dll$")

            list(FILTER ALL_SHERPA_DLLS EXCLUDE REGEX "DirectML\\.Debug.*\\.dll$")

            if (NOT USE_CUDA AND NOT USE_DIRECTML)
                list(FILTER ALL_SHERPA_DLLS EXCLUDE REGEX "onnxruntime_providers_shared.*\\.dll$")
            endif()

            add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    ${ALL_SHERPA_DLLS}
                    $<TARGET_FILE_DIR:${PROJECT_NAME}>
                    COMMENT "Copying filtered Sherpa and ONNX DLLs to output directory"
            )
        endif()

    elseif (APPLE)
        file(GLOB ALL_SHERPA_LIBS "${SHERPA_INSTALL_DIR}/lib/*.dylib")
        if (ALL_SHERPA_LIBS)
            list(FILTER ALL_SHERPA_LIBS EXCLUDE REGEX "onnxruntime_providers_tensorrt.*\\.dylib$")

            list(FILTER ALL_SHERPA_LIBS EXCLUDE REGEX "DirectML\\.Debug.*\\.dylib$")

            if (NOT USE_CUDA AND NOT USE_DIRECTML)
                list(FILTER ALL_SHERPA_LIBS EXCLUDE REGEX "onnxruntime_providers_shared.*\\.dylib$")
            endif()

            add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    ${ALL_SHERPA_LIBS}
                    $<TARGET_FILE_DIR:${PROJECT_NAME}>
                    COMMENT "Copying filtered Sherpa and ONNX DLLs to output directory"
            )
        endif()

    else () # Linux / WSL
        file(GLOB ALL_SHERPA_LIBS
                "${SHERPA_INSTALL_DIR}/lib/*.so*"
                "${SHERPA_INSTALL_DIR}/lib64/*.so*"
        )

        if (ALL_SHERPA_LIBS)
            list(FILTER ALL_SHERPA_LIBS EXCLUDE REGEX "onnxruntime_providers_tensorrt.*\\.so$")

            list(FILTER ALL_SHERPA_LIBS EXCLUDE REGEX "DirectML\\.Debug.*\\.so$")

            if (NOT USE_CUDA AND NOT USE_DIRECTML)
                list(FILTER ALL_SHERPA_LIBS EXCLUDE REGEX "onnxruntime_providers_shared.*\\.so$")
            endif()

            add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    ${ALL_SHERPA_LIBS}
                    $<TARGET_FILE_DIR:${PROJECT_NAME}>
                    COMMENT "Copying filtered Sherpa and ONNX DLLs to output directory"
            )
        endif()
    endif()
endif()

if(COMMAND use_props)
    use_props(${PROJECT_NAME} "${CMAKE_CONFIGURATION_TYPES}" "${DEFAULT_CXX_PROPS}")
endif()

################################################################################
# Target Properties & Clean Output Folders
################################################################################
set_target_properties(${PROJECT_NAME} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"

        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
        LIBRARY_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
        LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"

        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib"
        ARCHIVE_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/lib"
        ARCHIVE_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/lib"

        PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pdb"
        COMPILE_PDB_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/pdb"

        INTERPROCEDURAL_OPTIMIZATION_RELEASE "TRUE"
)

################################################################################
# Compiler Definitions
################################################################################
target_compile_definitions(${PROJECT_NAME} PRIVATE "DLL_EXPORTS")

if (WIN32)
    target_compile_definitions(${PROJECT_NAME} PRIVATE "_WINDLL" "_MBCS" "_CRT_SECURE_NO_WARNINGS")
endif ()

################################################################################
# Compile and Link Options
################################################################################
if (MSVC)
    set_target_properties(${PROJECT_NAME} PROPERTIES CXX_STANDARD 20)

    target_compile_options(${PROJECT_NAME} PRIVATE
            $<$<CONFIG:Debug>:/Od>
            $<$<CONFIG:Release>:/O2;/Oi;/Gy>
            /sdl /W3
            ${DEFAULT_CXX_DEBUG_INFORMATION_FORMAT}
            ${DEFAULT_CXX_EXCEPTION_HANDLING}
    )
    target_link_options(${PROJECT_NAME} PRIVATE
            $<$<CONFIG:Release>:/OPT:REF;/OPT:ICF>
            /DEBUG
    )

    get_property(MSVC_RUNTIME_LIBRARY_DEFAULT TARGET ${PROJECT_NAME} PROPERTY MSVC_RUNTIME_LIBRARY)
    string(CONCAT MSVC_RUNTIME_LIBRARY_STR
            $<$<CONFIG:Release>:MultiThreaded>
            $<$<NOT:$<OR:$<CONFIG:Release>>>:${MSVC_RUNTIME_LIBRARY_DEFAULT}>
    )
    set_target_properties(${PROJECT_NAME} PROPERTIES MSVC_RUNTIME_LIBRARY ${MSVC_RUNTIME_LIBRARY_STR})

elseif (CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang" OR CMAKE_CXX_COMPILER_ID MATCHES "AppleClang")
    set_target_properties(${PROJECT_NAME} PROPERTIES
            CXX_VISIBILITY_PRESET hidden
            VISIBILITY_INLINES_HIDDEN YES
    )

    target_compile_options(${PROJECT_NAME} PRIVATE
            -Wall -Wextra
            -ffunction-sections
            -fdata-sections
            -fvisibility=hidden
            $<$<CONFIG:Debug>:-O0 -g>
            $<$<CONFIG:Release>:-Os>
    )

    target_link_options(${PROJECT_NAME} PRIVATE
            $<$<CONFIG:Release>:-Wl,--gc-sections>
            $<$<CONFIG:Release>:-Wl,--strip-all>
    )

    if (NOT APPLE)
        target_link_options(${PROJECT_NAME} PRIVATE
                -static-libstdc++
                -static-libgcc
        )
    endif()
endif ()