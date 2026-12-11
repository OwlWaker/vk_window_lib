cmake_minimum_required(VERSION 3.25)
project(vk_window_lib VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(VK_WINDOW_LIB_BUILD_DESKTOP_DEMO "Build the desktop example" OFF)
set(werror_default ON)
if(MSVC)
    set(werror_default OFF)
endif()
option(VK_WINDOW_LIB_WERROR "Treat project warnings as errors" ${werror_default})
option(VK_WINDOW_LIB_USE_VULKAN_LOADER "Link the Vulkan loader instead of MoltenVK directly" OFF)

if(MSVC)
    set(VK_WINDOW_LIB_WARNING_FLAGS /W4 /utf-8 /permissive-)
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
    set(platform_sources src/platform_macos.mm src/font_macos.cpp src/image_macos.mm src/vulkan/presentation_macos.cpp)
    set(platform_libraries "-framework Cocoa" "-framework QuartzCore" "-framework CoreGraphics" "-framework CoreFoundation"
        "-framework CoreText" "-framework ImageIO" MoltenVK::MoltenVK)
    set_source_files_properties(src/platform_macos.mm src/image_macos.mm PROPERTIES LANGUAGE OBJCXX COMPILE_OPTIONS "-fno-objc-arc")
elseif(WIN32)
    find_package(Vulkan REQUIRED)
    set(platform_sources src/platform_win32.cpp src/font_win32.cpp src/image_win32.cpp
        src/vulkan/presentation_win32.cpp src/vulkan/composition_win32.cpp)
    set(platform_libraries Vulkan::Vulkan d3d11 dxgi dcomp dwrite windowscodecs ole32 dwmapi comctl32 uxtheme)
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
    src/vulkan/frame_scheduler.cpp
    src/vulkan/presentation.cpp
    src/vulkan/swapchain.cpp
    src/vulkan/pipelines.cpp
    src/vulkan/readback.cpp
    src/vulkan/resources.cpp)

add_library(vk_window_lib_audio_backend OBJECT deps/miniaudio/miniaudio.h)
target_include_directories(vk_window_lib_audio_backend PRIVATE deps/miniaudio)
target_compile_definitions(vk_window_lib_audio_backend PRIVATE MA_NO_NULL)
set_target_properties(vk_window_lib_audio_backend PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_library(vk_window_lib STATIC
    $<TARGET_OBJECTS:vk_window_lib_audio_backend>
    src/application.cpp
    src/audio.cpp
    src/canvas.cpp
    src/geometry.cpp
    src/image.cpp
    src/input.cpp
    src/scene2d.cpp
    src/shader.cpp
    src/text.cpp
    src/texture.cpp
    ${platform_sources}
    src/window.cpp
    ${VK_WINDOW_LIB_VULKAN_SOURCES})
add_library(vk_window_lib::vk_window_lib ALIAS vk_window_lib)
# Make the generated shader header an explicit dependency so it exists before parallel compilation reads it.
add_dependencies(vk_window_lib vk_window_lib_spirv_header)
target_include_directories(vk_window_lib SYSTEM PRIVATE deps/miniaudio)
set_property(SOURCE src/audio.cpp APPEND PROPERTY COMPILE_DEFINITIONS MA_NO_NULL)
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

if(VK_WINDOW_LIB_BUILD_DESKTOP_DEMO)
    add_executable(vk_window_lib_example examples/main.cpp)
    target_link_libraries(vk_window_lib_example PRIVATE vk_window_lib::vk_window_lib)
    target_compile_options(vk_window_lib_example PRIVATE ${VK_WINDOW_LIB_WARNING_FLAGS})
    set_target_properties(vk_window_lib_example PROPERTIES
        OUTPUT_NAME vk_window_lib RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
endif()
