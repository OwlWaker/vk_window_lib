cmake_minimum_required(VERSION 3.25)
project(vk_window_lib VERSION 1.2.1 LANGUAGES C CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(VK_WINDOW_LIB_BUILD_DESKTOP_DEMO "Build the desktop example" OFF)
option(VK_WINDOW_LIB_BUILD_TESTS "Build regression tests for the current platform" OFF)
set(werror_default ON)
if(MSVC)
    set(werror_default OFF)
endif()
option(VK_WINDOW_LIB_WERROR "Treat project warnings as errors" ${werror_default})
option(VK_WINDOW_LIB_USE_VULKAN_LOADER "Link the Vulkan loader instead of MoltenVK directly" OFF)

if(MSVC)
    set(VK_WINDOW_LIB_WARNING_FLAGS /W4 /utf-8 /permissive- /Zc:__cplusplus)
    if(VK_WINDOW_LIB_WERROR)
        list(APPEND VK_WINDOW_LIB_WARNING_FLAGS /WX)
    endif()
else()
    set(VK_WINDOW_LIB_WARNING_FLAGS -Wall -Wextra -Wpedantic -Wshadow)
    if(VK_WINDOW_LIB_WERROR)
        list(APPEND VK_WINDOW_LIB_WARNING_FLAGS -Werror)
    endif()
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    enable_language(OBJC OBJCXX)
    set(CMAKE_OBJCXX_STANDARD 20)
    set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
    find_path(VULKAN_INCLUDE_DIR vulkan/vulkan_core.h HINTS /opt/homebrew/include /usr/local/include REQUIRED)
    include(cmake/MoltenVK.cmake)
    set(platform_objcxx_sources
        src/platform/macos/window.mm
        src/platform/macos/input.mm
        src/platform/macos/image.mm
        src/platform/macos/surface.mm)
    set(platform_sources
        ${platform_objcxx_sources}
        src/platform/macos/audio.cpp
        src/platform/macos/font.cpp
        src/platform/macos/presentation.cpp)
    set(platform_libraries "-framework Cocoa" "-framework QuartzCore" "-framework CoreGraphics" "-framework CoreFoundation"
        "-framework CoreText" "-framework ImageIO" MoltenVK::MoltenVK)
    set_source_files_properties(${platform_objcxx_sources} PROPERTIES LANGUAGE OBJCXX COMPILE_OPTIONS "-fno-objc-arc")
elseif(WIN32)
    find_package(Vulkan REQUIRED)
    set(platform_sources
        src/platform/windows/window.cpp
        src/platform/windows/input.cpp
        src/platform/windows/touchpad.cpp
        src/platform/windows/image.cpp
        src/platform/windows/audio.cpp
        src/platform/windows/font.cpp
        src/platform/windows/surface.cpp
        src/platform/windows/presentation.cpp
        src/platform/windows/composition.cpp)
    set(platform_libraries Vulkan::Vulkan d3d11 dxgi dcomp dwrite windowscodecs ole32 dwmapi comctl32 uxtheme advapi32)
    # Some MinGW SDKs lack the optional Interaction Context headers or import library.
    include(CheckCXXSourceCompiles)
    block()
        set(CMAKE_REQUIRED_LIBRARIES ninput)
        check_cxx_source_compiles("#include <windows.h>
            #include <interactioncontext.h>
            int main() { HINTERACTIONCONTEXT c{}; POINTER_TYPE_INFO p{}; return CreateInteractionContext(&c); }"
            VK_WINDOW_LIB_HAS_INTERACTION_CONTEXT)
    endblock()
    if(VK_WINDOW_LIB_HAS_INTERACTION_CONTEXT)
        list(APPEND platform_libraries ninput)
        set_property(SOURCE src/platform/windows/touchpad.cpp APPEND PROPERTY COMPILE_DEFINITIONS VK_WINDOW_LIB_HAS_INTERACTION_CONTEXT)
    endif()
else()
    message(FATAL_ERROR "vk_window_lib supports macOS and Windows.")
endif()
find_program(GLSLC_EXECUTABLE NAMES glslc HINTS "$ENV{VULKAN_SDK}/Bin" /opt/homebrew/bin /usr/local/bin REQUIRED)
include(cmake/Shaderc.cmake)
find_path(VK_WINDOW_LIB_SHADERC_INCLUDE_DIR shaderc/shaderc.hpp HINTS "$ENV{VULKAN_SDK}/Include" /opt/homebrew/include /usr/local/include REQUIRED)
find_path(VK_WINDOW_LIB_SPIRV_INCLUDE_DIR spirv/unified1/spirv.hpp HINTS "$ENV{VULKAN_SDK}/Include" /opt/homebrew/include /usr/local/include REQUIRED)

add_subdirectory(deps/glfw)

include("${PROJECT_SOURCE_DIR}/cmake/Shaders.cmake")
add_custom_target(vk_window_lib_spirv_header DEPENDS "${EMBED_HEADER}")

set(VK_WINDOW_LIB_VULKAN_SOURCES
    src/vulkan/context.cpp
    src/vulkan/device.cpp
    src/vulkan/errors.cpp
    src/vulkan/frame_scheduler.cpp
    src/vulkan/presentation.cpp
    src/vulkan/swapchain.cpp
    src/vulkan/pipelines.cpp
    src/vulkan/readback.cpp
    src/vulkan/resources.cpp
    src/vulkan/uploads.cpp)

add_library(vk_window_lib_audio_backend OBJECT src/miniaudio.c)
target_include_directories(vk_window_lib_audio_backend PRIVATE deps/miniaudio)
target_compile_definitions(vk_window_lib_audio_backend PRIVATE MA_NO_NULL)
set_target_properties(vk_window_lib_audio_backend PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(vk_window_lib STATIC
    $<TARGET_OBJECTS:vk_window_lib_audio_backend>
    src/application.cpp
    src/audio.cpp
    src/canvas.cpp
    src/draw_commands.cpp
    src/fragment_source.cpp
    src/geometry.cpp
    src/image.cpp
    src/input.cpp
    src/input_bindings.cpp
    src/renderer.cpp
    src/scene2d.cpp
    src/shader.cpp
    src/shader_compiler.cpp
    src/text.cpp
    src/texture.cpp
    ${platform_sources}
    src/window.cpp
    src/window_events.cpp
    src/window_state.cpp
    ${VK_WINDOW_LIB_VULKAN_SOURCES})
add_library(vk_window_lib::vk_window_lib ALIAS vk_window_lib)
# Make the generated shader header an explicit dependency so it exists before parallel compilation reads it.
add_dependencies(vk_window_lib vk_window_lib_spirv_header)
target_include_directories(vk_window_lib SYSTEM PRIVATE deps/miniaudio)
target_compile_definitions(vk_window_lib PRIVATE MA_NO_NULL)
target_compile_features(vk_window_lib PUBLIC cxx_std_20)
target_compile_options(vk_window_lib PRIVATE ${VK_WINDOW_LIB_WARNING_FLAGS})
set_property(SOURCE src/vulkan/pipelines.cpp APPEND PROPERTY INCLUDE_DIRECTORIES "${PROJECT_BINARY_DIR}")
target_include_directories(vk_window_lib PRIVATE "${PROJECT_SOURCE_DIR}/src" "${VULKAN_INCLUDE_DIR}"
    "${VK_WINDOW_LIB_SHADERC_INCLUDE_DIR}" "${VK_WINDOW_LIB_SPIRV_INCLUDE_DIR}")
target_include_directories(vk_window_lib PUBLIC
    "$<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include>"
    "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
target_link_libraries(vk_window_lib PRIVATE glfw ${platform_libraries} Shaderc::Shared)
if(MSVC)
    target_compile_definitions(vk_window_lib PRIVATE _CRT_SECURE_NO_WARNINGS)
endif()
if(WIN32)
    target_compile_definitions(vk_window_lib PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE _WIN32_WINNT=0x0A00 NODRAWTEXT)
endif()

include(cmake/Install.cmake)

function(vk_window_lib_stage_runtime target)
    if(WIN32 AND VK_WINDOW_LIB_SHADERC_LIBRARY)
        get_filename_component(shaderc_dir "${VK_WINDOW_LIB_SHADERC_LIBRARY}" DIRECTORY)
        find_file(VK_WINDOW_LIB_SHADERC_DLL shaderc_shared.dll HINTS "${shaderc_dir}/../Bin" "${shaderc_dir}" NO_DEFAULT_PATH NO_CACHE)
        if(VK_WINDOW_LIB_SHADERC_DLL)
            add_custom_command(TARGET ${target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different "${VK_WINDOW_LIB_SHADERC_DLL}" "$<TARGET_FILE_DIR:${target}>"
                VERBATIM)
        endif()
    endif()
endfunction()

if(VK_WINDOW_LIB_BUILD_DESKTOP_DEMO)
    add_executable(vk_window_lib_example examples/main.cpp)
    target_link_libraries(vk_window_lib_example PRIVATE vk_window_lib::vk_window_lib)
    target_compile_options(vk_window_lib_example PRIVATE ${VK_WINDOW_LIB_WARNING_FLAGS})
    set_target_properties(vk_window_lib_example PROPERTIES
        OUTPUT_NAME vk_window_lib RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}"
        # Keep the linker's import library separate from the real static library.
        ARCHIVE_OUTPUT_NAME vk_window_lib_example)
    vk_window_lib_stage_runtime(vk_window_lib_example)
endif()

if(VK_WINDOW_LIB_BUILD_TESTS)
    enable_testing()

    function(vk_window_lib_test source name label)
        set(target vk_window_lib_${source}_tests)
        add_executable(${target} tests/${source}.cpp)
        target_link_libraries(${target} PRIVATE vk_window_lib::vk_window_lib)
        target_compile_options(${target} PRIVATE ${VK_WINDOW_LIB_WARNING_FLAGS})
        vk_window_lib_stage_runtime(${target})
        add_test(NAME ${name} COMMAND ${target})
        set_tests_properties(${name} PROPERTIES LABELS "${label}" TIMEOUT 60
            FAIL_REGULAR_EXPRESSION "vk_window_lib validation .error.")
    endfunction()

    vk_window_lib_test(image image_io cpu)
    vk_window_lib_test(geometry geometry cpu)
    vk_window_lib_test(shaders shader_compilation cpu)
    target_include_directories(vk_window_lib_shaders_tests PRIVATE src)
    vk_window_lib_test(rendering rendering gpu)
    vk_window_lib_test(lifecycle resource_lifecycle gpu)
    target_include_directories(vk_window_lib_lifecycle_tests PRIVATE src "${VULKAN_INCLUDE_DIR}")
    if(WIN32)
        target_link_libraries(vk_window_lib_lifecycle_tests PRIVATE Vulkan::Headers)
        vk_window_lib_test(windows windows_desktop desktop)
        target_include_directories(vk_window_lib_windows_tests PRIVATE src)
        target_link_libraries(vk_window_lib_windows_tests PRIVATE glfw)
    endif()
endif()
