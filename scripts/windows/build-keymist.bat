@echo off
::==============================================================================
:: Keymist Windows Build Script
::==============================================================================
:: Configures and builds the Keymist desktop application using the project's
:: existing CMake presets. Supports Debug and Release configurations.
::
:: Usage:
::   build-keymist.bat
::   build-keymist.bat Debug
::   build-keymist.bat Release
::==============================================================================

setlocal EnableDelayedExpansion

::--------------------------------------------------------------------------
:: Configuration
::--------------------------------------------------------------------------
set SCRIPT_DIR=%~dp0
set PROJECT_ROOT=%SCRIPT_DIR..\..

:: Default configuration
if "%~1"=="" (
    set BUILD_CONFIG=Debug
) else (
    set BUILD_CONFIG=%~1
)

:: Normalize configuration
if /I "%BUILD_CONFIG%"=="debug" set BUILD_CONFIG=Debug
if /I "%BUILD_CONFIG%"=="release" set BUILD_CONFIG=Release

if /I "%BUILD_CONFIG%"=="Debug" (
    set PRESET_NAME=windows-msvc-debug
) else if /I "%BUILD_CONFIG%"=="Release" (
    set PRESET_NAME=windows-msvc-release
) else (
    echo ERROR: Invalid configuration '%BUILD_CONFIG%'.
    echo Usage: %~nx0 [Debug|Release]
    exit /b 1
)

::--------------------------------------------------------------------------
:: Find project root
::--------------------------------------------------------------------------
if not exist "%PROJECT_ROOT%\CMakeLists.txt" (
    die "Could not find the Keymist project root at %PROJECT_ROOT%."
)
echo Keymist project root: %PROJECT_ROOT%

::--------------------------------------------------------------------------
:: Check CMake
::--------------------------------------------------------------------------
call :echo_step "Checking build tools..."
where cmake 2>nul >nul
if errorlevel 1 (
    die "CMake is not installed or not on PATH. Install CMake 3.21+ from https://cmake.org/download/ and re-run this script."
)
for /f "tokens=*" %%v in ('cmake --version ^| findstr /R /C:"^cmake version"') do set CMAKE_VERSION=%%v
echo Found: %CMAKE_VERSION%

::--------------------------------------------------------------------------
:: Check compiler (MSVC)
::--------------------------------------------------------------------------
:: On Windows we expect to run from a Developer Command Prompt / PowerShell
:: for Visual Studio, which sets up cl.exe and the Windows SDK.
where cl 2>nul >nul
if errorlevel 1 (
    die "MSVC compiler (cl.exe) is not on PATH. Open a Developer Command Prompt for VS 2022 and re-run this script."
)
for /f "tokens=*" %%v in ('cl 2^>^&1 ^| findstr /R /C:"^Microsoft.*C/C++"') do set CL_VERSION=%%v
echo Found: %CL_VERSION%

::--------------------------------------------------------------------------
:: Check Qt
::--------------------------------------------------------------------------
:: CMake presets require CMAKE_PREFIX_PATH to point at the Qt kit.
if not defined CMAKE_PREFIX_PATH (
    echo WARNING: CMAKE_PREFIX_PATH is not set.
    echo          The build preset needs to locate Qt 6 (Core, Gui, Widgets).
    echo          Example: set CMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64
    echo.
    set /p QT_PATH="Enter the path to your Qt 6 MSVC 2022 64-bit kit (or press Enter to continue anyway): "
    if not "%QT_PATH%"=="" set CMAKE_PREFIX_PATH=%QT_PATH%
)
if defined CMAKE_PREFIX_PATH (
    echo Using Qt kit: %CMAKE_PREFIX_PATH%
)

::--------------------------------------------------------------------------
:: Configure
::--------------------------------------------------------------------------
call :echo_step "Configuring Keymist (%BUILD_CONFIG%)..."
echo Running: cmake --preset %PRESET_NAME%

cmake --preset %PRESET_NAME%
if errorlevel 1 (
    die "CMake configuration failed. See the error messages above."
)

::--------------------------------------------------------------------------
:: Build
::--------------------------------------------------------------------------
call :echo_step "Building Keymist (%BUILD_CONFIG%)..."
echo Running: cmake --build --preset %PRESET_NAME%

cmake --build --preset %PRESET_NAME%
if errorlevel 1 (
    die "Build failed. See the error messages above."
)

::--------------------------------------------------------------------------
:: Success
::--------------------------------------------------------------------------
call :echo_step "Build complete!"

set EXE_PATH=%PROJECT_ROOT%\build\%PRESET_NAME%\bin\%BUILD_CONFIG%\keymist.exe
echo Executable: %EXE_PATH%

if exist "%EXE_PATH%" (
    echo.
    echo SUCCESS: Keymist %BUILD_CONFIG% build is ready.
    echo.
    echo To run Keymist:
    echo   scripts\windows\run-keymist.bat %BUILD_CONFIG%
    echo.
    echo To package for testing:
    echo   scripts\windows\package-keymist.bat %BUILD_CONFIG%
) else (
    die "The executable was not found at %EXE_PATH%. The build may have produced an unexpected layout."
)

endlocal
exit /b 0

::--------------------------------------------------------------------------
:: Helpers (placed after main code so execution never falls through)
::--------------------------------------------------------------------------
:die
    echo.
    echo ERROR: %*
    echo.
    echo The build did not complete. Press any key to close this window...
    pause >nul
    exit /b 1
    goto :eof

:echo_step
    echo.
    echo ================================================================================
    echo %*
    echo ================================================================================
    goto :eof
