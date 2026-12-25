@echo off
::==============================================================================
:: Keymist Windows Packaging Script
::==============================================================================
:: Prepares a testable Windows application directory containing the Keymist
:: executable, required Qt runtime libraries, platform plugins, application
:: resources, and license notices.
::
:: Usage:
::   package-keymist.bat
::   package-keymist.bat Debug
::   package-keymist.bat Release
::==============================================================================

setlocal EnableDelayedExpansion

::--------------------------------------------------------------------------
:: Configuration
::--------------------------------------------------------------------------
set SCRIPT_DIR=%~dp0
set PROJECT_ROOT=%SCRIPT_DIR..\..

if "%~1"=="" (
    set BUILD_CONFIG=Release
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

set PACKAGE_DIR=%PROJECT_ROOT%\dist\windows\Keymist

::--------------------------------------------------------------------------
:: Find project root
::--------------------------------------------------------------------------
if not exist "%PROJECT_ROOT%\CMakeLists.txt" (
    die "Could not find the Keymist project root at %PROJECT_ROOT%."
)
echo Keymist project root: %PROJECT_ROOT%

::--------------------------------------------------------------------------
:: Check CMake / locate build
::--------------------------------------------------------------------------
where cmake 2>nul >nul
if errorlevel 1 (
    die "CMake is not installed or not on PATH."
)

::--------------------------------------------------------------------------
:: Check Qt deployment tool
::--------------------------------------------------------------------------
:: windeployqt is required to collect Qt runtime dependencies.
if not defined CMAKE_PREFIX_PATH (
    die "CMAKE_PREFIX_PATH is not set. Point it at your Qt 6 MSVC 2022 64-bit kit, for example:
  set CMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64"
)

set WDEPLOY=%CMAKE_PREFIX_PATH%\bin\windeployqt.exe
if not exist "%WDEPLOY%" (
    die "windeployqt.exe was not found at %WDEPLOY%. Verify that CMAKE_PREFIX_PATH points to a complete Qt 6 MSVC 2022 64-bit kit."
)
echo Found windeployqt: %WDEPLOY%

::--------------------------------------------------------------------------
:: Verify executable exists
::--------------------------------------------------------------------------
set EXE_PATH=%PROJECT_ROOT%\build\%PRESET_NAME%\bin\%BUILD_CONFIG%\keymist.exe
echo Looking for executable: %EXE_PATH%
if not exist "%EXE_PATH%" (
    die "The Keymist %BUILD_CONFIG% executable was not found. Run build-keymist.bat %BUILD_CONFIG% first."
)

::--------------------------------------------------------------------------
:: Clean and create package directory
::--------------------------------------------------------------------------
call :echo_step "Preparing package directory..."
if exist "%PACKAGE_DIR%" (
    echo Removing existing package: %PACKAGE_DIR%
    rmdir /s /q "%PACKAGE_DIR%"
    if errorlevel 1 (
        die "Failed to remove existing package directory."
    )
)
mkdir "%PACKAGE_DIR%"
if errorlevel 1 (
    die "Failed to create package directory."
)

::--------------------------------------------------------------------------
:: Copy the executable
::--------------------------------------------------------------------------
call :echo_step "Copying Keymist executable..."
copy /Y "%EXE_PATH%" "%PACKAGE_DIR%\keymist.exe"
if errorlevel 1 (
    die "Failed to copy the executable."
)
echo Copied: keymist.exe

::--------------------------------------------------------------------------
:: Deploy Qt runtime dependencies with windeployqt
::--------------------------------------------------------------------------
call :echo_step "Deploying Qt runtime dependencies..."
echo Running: windeployqt --%BUILD_CONFIG:~0,1% --no-translations "%PACKAGE_DIR%\keymist.exe"

:: windeployqt takes --debug or --release depending on configuration.
if /I "%BUILD_CONFIG%"=="Debug" (
    set WDEPLOY_MODE=--debug
) else (
    set WDEPLOY_MODE=--release
)

"%WDEPLOY%" %WDEPLOY_MODE% --no-translations "%PACKAGE_DIR%\keymist.exe"
if errorlevel 1 (
    die "windeployqt failed. Check that the Qt kit matches the compiler and configuration."
)
echo Qt runtime dependencies deployed.

::--------------------------------------------------------------------------
:: Copy application resources
::--------------------------------------------------------------------------
call :echo_step "Copying application resources..."
if exist "%PROJECT_ROOT%\resources\about.txt" (
    copy /Y "%PROJECT_ROOT%\resources\about.txt" "%PACKAGE_DIR%\about.txt"
    echo Copied: about.txt
)
if exist "%PROJECT_ROOT%\resources\resources.qrc" (
    echo (resources.qrc is compiled into the executable; no separate copy needed)
)

::--------------------------------------------------------------------------
:: Copy license and third-party notices
::--------------------------------------------------------------------------
call :echo_step "Copying license and third-party notices..."
mkdir "%PACKAGE_DIR%\licenses"
if errorlevel 1 (
    die "Failed to create licenses directory."
)

if exist "%PROJECT_ROOT%\LICENSE" (
    copy /Y "%PROJECT_ROOT%\LICENSE" "%PACKAGE_DIR%\licenses\LICENSE"
    echo Copied: LICENSE
)
if exist "%PROJECT_ROOT%\THIRD_PARTY_NOTICES.md" (
    copy /Y "%PROJECT_ROOT%\THIRD_PARTY_NOTICES.md" "%PACKAGE_DIR%\licenses\THIRD_PARTY_NOTICES.md"
    echo Copied: THIRD_PARTY_NOTICES.md
)
if exist "%PROJECT_ROOT%\licenses\third_party" (
    xcopy /E /I /Q "%PROJECT_ROOT%\licenses\third_party" "%PACKAGE_DIR%\licenses\third_party"
    echo Copied: licenses/third_party
)

::--------------------------------------------------------------------------
:: Package complete
::--------------------------------------------------------------------------
call :echo_step "Package complete!"
echo Package location: %PACKAGE_DIR%
echo.
echo Contents:
dir /b "%PACKAGE_DIR%"
echo.
echo To launch the packaged application:
echo   "%PACKAGE_DIR%\keymist.exe"
echo.
echo The package contains the Keymist executable, Qt runtime libraries,
echo platform plugins, application resources, and license notices. It does
echo not require Qt to be installed on the target machine.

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

:echo_step
    echo.
    echo ================================================================================
    echo %*
    echo ================================================================================
    goto :eof
