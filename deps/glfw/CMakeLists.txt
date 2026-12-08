cmake_minimum_required(VERSION 3.25)
project(GLFW VERSION 3.4.0 LANGUAGES C)

add_library(glfw STATIC
    src/context.c
    src/init.c
    src/input.c
    src/monitor.c
    src/platform.c
    src/vulkan.c
    src/window.c
    src/egl_context.c
    src/osmesa_context.c
    src/null_init.c
    src/null_monitor.c
    src/null_window.c
    src/null_joystick.c)

if(WIN32)
    target_sources(glfw PRIVATE
        src/win32_module.c
        src/win32_thread.c
        src/win32_time.c
        src/win32_init.c
        src/win32_joystick.c
        src/win32_monitor.c
        src/win32_window.c
        src/wgl_context.c)
    target_compile_definitions(glfw PRIVATE _GLFW_WIN32 UNICODE _UNICODE)
    target_link_libraries(glfw PRIVATE user32 gdi32 shell32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    find_package(Threads REQUIRED)
    target_sources(glfw PRIVATE
        src/cocoa_time.c
        src/posix_module.c
        src/posix_thread.c
        src/cocoa_init.m
        src/cocoa_joystick.m
        src/cocoa_monitor.m
        src/cocoa_window.m
        src/nsgl_context.m)
    target_compile_definitions(glfw PRIVATE _GLFW_COCOA)
    target_link_libraries(glfw PRIVATE Threads::Threads "-framework Cocoa" "-framework IOKit" "-framework CoreFoundation")
else()
    message(FATAL_ERROR "The bundled GLFW supports macOS and Windows.")
endif()

if(MSVC)
    target_compile_options(glfw PRIVATE /W3)
    target_compile_definitions(glfw PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(glfw PRIVATE -Wall)
endif()

target_include_directories(glfw PUBLIC "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
set_target_properties(glfw PROPERTIES
    OUTPUT_NAME vk_window_lib_glfw
    POSITION_INDEPENDENT_CODE ON
    C_STANDARD 99
    C_EXTENSIONS OFF)
