@echo off
::==============================================================================
:: Keymist Windows Run Script
::==============================================================================
:: Locates and launches the built Keymist executable. Supports Debug and
:: Release configurations.
::
:: Usage:
::   run-keymist.bat
::   run-keymist.bat Debug
::   run-keymist.bat Release
::==============================================================================

setlocal EnableDelayedExpansion

::--------------------------------------------------------------------------
:: Configuration
::--------------------------------------------------------------------------
set SCRIPT_DIR=%~dp0
set PROJECT_ROOT=%SCRIPT_DIR..\..

if "%~1"=="" (
    set BUILD_CONFIG=Debug
) else (
    set BUILD_CONFIG=%~1
)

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

::--------------------------------------------------------------------------
:: Locate executable
::--------------------------------------------------------------------------
set EXE_PATH=%PROJECT_ROOT%\build\%PRESET_NAME%\bin\%BUILD_CONFIG%\keymist.exe

echo Looking for: %EXE_PATH%

if not exist "%EXE_PATH%" (
    echo.
    echo The Keymist %BUILD_CONFIG% executable was not found:
    echo   %EXE_PATH%
    echo.
    echo You need to build Keymist first.
    echo.
    set /p BUILD_IT="Build Keymist %BUILD_CONFIG% now? (Y/N): "
    if /I "!BUILD_IT!"=="Y" (
        call "%SCRIPT_DIR%\build-keymist.bat" %BUILD_CONFIG%
        if errorlevel 1 (
            die "Build failed. Cannot launch Keymist."
        )
    ) else (
        echo Build skipped. Exiting.
        exit /b 1
    )
)

::--------------------------------------------------------------------------
:: Launch
::--------------------------------------------------------------------------
echo Launching Keymist %BUILD_CONFIG%...
echo Working directory: %PROJECT_ROOT%
echo.

pushd "%PROJECT_ROOT%"
start "" "%EXE_PATH%" %*
if errorlevel 1 (
    popd
    die "Failed to launch Keymist."
)

:: Wait briefly so the console does not close immediately on error.
timeout /t 2 >nul 2>&1
popd

endlocal
exit /b 0

::--------------------------------------------------------------------------
:: Helpers (placed after main code so execution never falls through)
::--------------------------------------------------------------------------
:die
    echo.
    echo ERROR: %*
    echo.
    pause >nul
    exit /b 1
    goto :eof
