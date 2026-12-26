@echo off
::==============================================================================
:: Keymist Windows Run Script (One-Click Launcher)
::==============================================================================
:: Automatically checks dependencies, builds Keymist when needed (missing
:: executable or outdated sources), and launches it.
::
:: Usage:
::   run-keymist.bat
::   run-keymist.bat Debug
::   run-keymist.bat Release
::==============================================================================

setlocal EnableDelayedExpansion

::--------------------------------------------------------------------------
:: Resolve paths (supports spaces, works from any current directory)
::--------------------------------------------------------------------------
set "SCRIPT_DIR=%~dp0"
if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"
for %%F in ("%SCRIPT_DIR%\..\..") do set "PROJECT_ROOT=%%~fF"

::--------------------------------------------------------------------------
:: Parse configuration argument (default: Debug)
::--------------------------------------------------------------------------
if "%~1"=="" (
    set "BUILD_CONFIG=Debug"
) else (
    set "BUILD_CONFIG=%~1"
)

if /I "%BUILD_CONFIG%"=="debug" set "BUILD_CONFIG=Debug"
if /I "%BUILD_CONFIG%"=="release" set "BUILD_CONFIG=Release"

if /I "%BUILD_CONFIG%"=="Debug" (
    set "PRESET_NAME=windows-msvc-debug"
) else if /I "%BUILD_CONFIG%"=="Release" (
    set "PRESET_NAME=windows-msvc-release"
) else (
    call :die "Invalid configuration '%BUILD_CONFIG%'." "Usage: %~nx0 [Debug|Release]"
)

::--------------------------------------------------------------------------
:: Validate project root
::--------------------------------------------------------------------------
if not exist "%PROJECT_ROOT%\CMakeLists.txt" (
    call :die "Could not find the Keymist project root at %PROJECT_ROOT%."
)

::--------------------------------------------------------------------------
:: Check required build tools
::--------------------------------------------------------------------------
echo [INFO] Checking build tools...
echo.

:: CMake
where cmake >nul 2>&1
if errorlevel 1 (
    call :die "cmake is not installed or not on PATH." "Install CMake 3.21+ from https://cmake.org/download/ and re-run this script."
)
for /f "tokens=*" %%v in ('cmake --version ^| findstr /R /C:"^cmake version"') do set "CMAKE_VER=%%v"
echo [INFO] Found cmake: %CMAKE_VER%

:: MSVC compiler (expects a Developer Command Prompt for VS 2022)
where cl.exe >nul 2>&1
if errorlevel 1 (
    call :die "cl.exe (MSVC compiler) is not on PATH." "Open a Developer Command Prompt for VS 2022 and re-run this script."
)
for /f "tokens=*" %%v in ('cl 2^>^&1 ^| findstr /R /C:"^Microsoft.*C/C++"') do set "CL_VER=%%v"
echo [INFO] Found cl.exe: %CL_VER%

:: Qt (via CMAKE_PREFIX_PATH)
if not defined CMAKE_PREFIX_PATH (
    echo [WARN] CMAKE_PREFIX_PATH is not set.
    echo         The build needs to locate Qt 6 (Core, Gui, Widgets).
    echo         Example: set CMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64
    echo.
    set /p "QT_PATH=Enter the path to your Qt 6 MSVC 2022 64-bit kit (or press Enter to continue anyway): "
    if not "%QT_PATH%"=="" set "CMAKE_PREFIX_PATH=%QT_PATH%"
)
if defined CMAKE_PREFIX_PATH (
    echo [INFO] Using Qt kit: %CMAKE_PREFIX_PATH%
) else (
    echo [WARN] No Qt kit specified. The build may fail if Qt is not discoverable.
)

echo.

::--------------------------------------------------------------------------
:: Determine paths
::--------------------------------------------------------------------------
set "BUILD_DIR=%PROJECT_ROOT%\build\%PRESET_NAME%"
set "EXE_PATH=%BUILD_DIR%\bin\%BUILD_CONFIG%\keymist.exe"
set "CMAKE_CACHE=%BUILD_DIR%\CMakeCache.txt"

echo [INFO] Project root : %PROJECT_ROOT%
echo [INFO] Configuration : %BUILD_CONFIG%
echo [INFO] Build dir     : %BUILD_DIR%
echo [INFO] Executable    : %EXE_PATH%
echo.

::--------------------------------------------------------------------------
:: Determine whether a build is needed
::--------------------------------------------------------------------------
set "NEED_BUILD=0"

if not exist "%EXE_PATH%" (
    echo [INFO] Executable not found. Build required.
    set "NEED_BUILD=1"
) else if not exist "%CMAKE_CACHE%" (
    echo [INFO] CMake cache not found. Reconfigure required.
    set "NEED_BUILD=1"
) else (
    call :check_source_changes
    if "!NEED_BUILD!"=="1" (
        echo [INFO] Source files are newer than the executable. Rebuild required.
    )
)

::--------------------------------------------------------------------------
:: Build if needed (automatic, no prompt)
::--------------------------------------------------------------------------
if "!NEED_BUILD!"=="1" (
    echo [INFO] Building Keymist %BUILD_CONFIG%...
    echo.
    call "%SCRIPT_DIR%\build-keymist.bat" %BUILD_CONFIG%
    if errorlevel 1 (
        call :die "Build failed. Cannot launch Keymist."
    )
    echo.
else (
    echo [INFO] Executable is up to date. Skipping build.
)

::--------------------------------------------------------------------------
:: Launch Keymist
::--------------------------------------------------------------------------
echo [INFO] Launching Keymist %BUILD_CONFIG%...
echo [INFO] Working directory: %PROJECT_ROOT%
echo.

pushd "%PROJECT_ROOT%"
start "" "%EXE_PATH%"
if errorlevel 1 (
    popd
    call :die "Failed to launch Keymist."
)

:: Keep the console open briefly so startup errors remain visible.
timeout /t 2 >nul 2>&1
popd

endlocal
exit /b 0

::--------------------------------------------------------------------------
:: Helpers (placed after main code so execution never falls through)
::--------------------------------------------------------------------------

:check_source_changes
    :: Compares the executable timestamp against key source files using
    :: PowerShell for reliable timestamp comparison on Windows 10/11.
    setlocal
    set "CHANGED=0"

    if exist "%EXE_PATH%" (
        set "SRC_LIST=%PROJECT_ROOT%\CMakeLists.txt %PROJECT_ROOT%\CMakePresets.json %PROJECT_ROOT%\src\app\CMakeLists.txt %PROJECT_ROOT%\src\app\application\Application.cpp %PROJECT_ROOT%\src\app\application\Application.h %PROJECT_ROOT%\src\app\main.cpp %PROJECT_ROOT%\src\ui\CMakeLists.txt %PROJECT_ROOT%\src\ui\include\keymist\ui\WelcomeDialog.h %PROJECT_ROOT%\src\ui\src\WelcomeDialog.cpp"

        for %%F in (!SRC_LIST!) do (
            if exist "%%F" (
                set "SRC_FILE=%%F"
                powershell -NoProfile -Command "try { $exe = Get-Item '!EXE_PATH!'; $src = Get-Item '!SRC_FILE!'; if ($src.LastWriteTime -gt $exe.LastWriteTime) { exit 1 } else { exit 0 } } catch { exit 1 }" >nul 2>&1
                if errorlevel 1 set "CHANGED=1"
            )
        )
    )

    if "!CHANGED!"=="1" (
        endlocal
        set "NEED_BUILD=1"
        goto :eof
    )
    endlocal
    goto :eof

:die
    echo.
    echo ================================================================================
    echo ERROR: %*
    echo ================================================================================
    echo.
    echo The operation could not complete. Press any key to close this window...
    pause >nul
    exit /b 1
    goto :eof
