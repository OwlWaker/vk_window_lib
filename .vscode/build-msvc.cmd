@echo off
setlocal
cd /d "%~dp0.." || exit /b 1

rem VS Code launched from the Start menu may not have CMake on PATH.
set "CMAKE=cmake.exe"
where.exe cmake.exe >nul 2>nul && goto configure
set "CMAKE="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.CMake.Project -find Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`) do set "CMAKE=%%I"
if not defined CMAKE (
    echo CMake was not found. Install CMake 3.25+ or the Visual Studio C++ CMake tools. 1>&2
    exit /b 1
)

:configure
if not defined VULKAN_SDK if exist "out\VulkanSDK\Bin\glslc.exe" set "VULKAN_SDK=%CD%\out\VulkanSDK"
"%CMAKE%" --preset windows-msvc -DVK_WINDOW_LIB_BUILD_DESKTOP_DEMO=ON || exit /b 1
"%CMAKE%" --build --preset windows-msvc --config Debug --target vk_window_lib_example || exit /b 1
exit /b 0
