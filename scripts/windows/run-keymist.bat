@echo off
::==============================================================================
:: Keymist Windows Run Script (One-Click Launcher)
::==============================================================================
:: Checks dependencies, initializes the MSVC environment when needed, builds
:: Keymist when the executable is missing or source files are newer, launches
:: it, and reuses an up-to-date executable without rebuilding.
::
:: Works from any current directory and supports paths containing spaces.
::
:: Usage:
::   run-keymist.bat
::   run-keymist.bat Debug
::   run-keymist.bat Release
::==============================================================================

setlocal EnableExtensions EnableDelayedExpansion

call :main %*
set "RUN_RESULT=%ERRORLEVEL%"
if not "%RUN_RESULT%"=="0" (
    echo.
    echo Press any key to close this window...
    pause >nul
)
endlocal & exit /b %RUN_RESULT%

::------------------------------------------------------------------------------
:: Main entry point. Any error exits this subroutine with errorlevel 1; the
:: top-level wrapper then pauses so error output stays visible.
::------------------------------------------------------------------------------
:main
    set "SCRIPT_DIR=%~dp0"
    if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"
    for %%I in ("%SCRIPT_DIR%\..\..") do set "PROJECT_ROOT=%%~fI"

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
        echo [ERROR] Invalid configuration "%BUILD_CONFIG%".
        echo         Usage: %~nx0 Debug or Release
        exit /b 1
    )

    ::--------------------------------------------------------------------------
    :: Validate project root
    ::--------------------------------------------------------------------------
    if not exist "%PROJECT_ROOT%\CMakeLists.txt" (
        echo [ERROR] Could not find the Keymist project root at:
        echo         !PROJECT_ROOT!
        exit /b 1
    )

    ::--------------------------------------------------------------------------
    :: Determine paths
    ::--------------------------------------------------------------------------
    set "BUILD_DIR=%PROJECT_ROOT%\build\%PRESET_NAME%"
    set "EXE_PATH=%BUILD_DIR%\bin\%BUILD_CONFIG%\keymist.exe"
    set "CMAKE_CACHE=%BUILD_DIR%\CMakeCache.txt"

    echo [INFO] Keymist one-click launcher
    echo [INFO] Project root    : %PROJECT_ROOT%
    echo [INFO] Configuration   : %BUILD_CONFIG%
    echo [INFO] Build directory : %BUILD_DIR%
    echo [INFO] Executable      : %EXE_PATH%
    echo.

    ::--------------------------------------------------------------------------
    :: Reuse CMAKE_PREFIX_PATH from a previous configure if it is not set.
    ::--------------------------------------------------------------------------
    if not defined CMAKE_PREFIX_PATH (
        if exist "%CMAKE_CACHE%" (
            for /f "usebackq tokens=1,* delims==" %%A in (`findstr /B /C:"CMAKE_PREFIX_PATH:" "%CMAKE_CACHE%"`) do (
                if not "%%B"=="" set "CMAKE_PREFIX_PATH=%%B"
            )
        )
    )
    if defined CMAKE_PREFIX_PATH if "!CMAKE_PREFIX_PATH:~-1!"=="\" set "CMAKE_PREFIX_PATH=!CMAKE_PREFIX_PATH:~0,-1!"

    ::--------------------------------------------------------------------------
    :: Determine whether a build is needed
    ::--------------------------------------------------------------------------
    set "NEED_BUILD=0"
    set "BUILD_REASON="

    if not exist "%EXE_PATH%" (
        set "NEED_BUILD=1"
        set "BUILD_REASON=executable does not exist yet"
    ) else (
        call :is_up_to_date
        if errorlevel 2 (
            echo [ERROR] Could not check whether Keymist is up to date.
            echo         Windows PowerShell was not found on PATH; it is required
            echo         to compare source and executable timestamps.
            exit /b 1
        ) else if errorlevel 1 (
            set "NEED_BUILD=1"
            set "BUILD_REASON=source files are newer than the existing executable"
        )
    )

    if "!NEED_BUILD!"=="1" (
        echo [INFO] Build required: !BUILD_REASON!.
        echo.

        call :ensure_msvc
        if errorlevel 1 exit /b 1

        where cmake >nul 2>&1
        if errorlevel 1 (
            echo [ERROR] CMake was not found on PATH.
            echo         Install CMake 3.21 or newer from https://cmake.org/download/
            echo         and make sure "cmake" is available on PATH.
            echo         Re-run this script after installing CMake.
            exit /b 1
        )
        set "CMAKE_VERSION="
        for /f "tokens=*" %%V in ('cmake --version 2^>^&1 ^| findstr /R /C:"^cmake version"') do set "CMAKE_VERSION=%%V"
        if defined CMAKE_VERSION (
            echo [INFO] Found !CMAKE_VERSION!
        ) else (
            echo [INFO] Found CMake.
        )

        call :check_qt_available
        if errorlevel 1 (
            echo [ERROR] A complete Qt 6 MSVC 2022 64-bit kit was not found.
            if defined CMAKE_PREFIX_PATH (
                echo         CMAKE_PREFIX_PATH is currently:
                echo             !CMAKE_PREFIX_PATH!
                echo         The kit must contain lib\cmake\Qt6\Qt6Config.cmake.
            ) else (
                echo         CMAKE_PREFIX_PATH is not set.
            )
            echo         Point CMAKE_PREFIX_PATH at your Qt 6 kit, for example:
            echo             set CMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
            echo         Then re-run this script. Dependencies are never downloaded
            echo         or installed automatically.
            exit /b 1
        )
        echo [INFO] Using Qt 6 kit: !CMAKE_PREFIX_PATH!
        echo.

        echo [INFO] Configuring Keymist !BUILD_CONFIG! with preset "!PRESET_NAME!"...
        cmake --preset "!PRESET_NAME!" -DCMAKE_PREFIX_PATH="!CMAKE_PREFIX_PATH!"
        if errorlevel 1 (
            echo.
            echo [ERROR] CMake configuration failed. Review the error messages above.
            echo         Check that the Qt 6 kit path is correct and that Visual Studio
            echo         2022 has the "Desktop development with C++" workload installed.
            exit /b 1
        )

        echo.
        echo [INFO] Building Keymist !BUILD_CONFIG! with preset "!PRESET_NAME!"...
        cmake --build --preset "!PRESET_NAME!"
        if errorlevel 1 (
            echo.
            echo [ERROR] Build failed. Review the compiler error messages above.
            echo         Fix the build errors, then re-run this script.
            exit /b 1
        )

        if not exist "!EXE_PATH!" (
            echo.
            echo [ERROR] The build finished but the Keymist executable was not found at:
            echo         !EXE_PATH!
            echo         The build may have produced an unexpected layout.
            exit /b 1
        )
        echo.
        echo [INFO] Build completed successfully.
        echo.
    ) else (
        echo [INFO] Executable is up to date. Skipping the build.
        echo.
    )

    ::--------------------------------------------------------------------------
    :: Launch Keymist
    ::--------------------------------------------------------------------------
    if not exist "%EXE_PATH%" (
        echo [ERROR] Keymist executable was not found at:
        echo         !EXE_PATH!
        echo         Build Keymist first or check the build configuration.
        exit /b 1
    )

    :: Make Qt runtime DLLs from the configured kit discoverable when needed.
    call :add_qt_to_path

    echo [INFO] Launching Keymist %BUILD_CONFIG%...
    echo [INFO] Working directory: %PROJECT_ROOT%
    echo.

    pushd "%PROJECT_ROOT%"
    if errorlevel 1 (
        echo [ERROR] Could not change the working directory to:
        echo         !PROJECT_ROOT!
        exit /b 1
    )
    start "" "%EXE_PATH%"
    if errorlevel 1 (
        popd
        echo [ERROR] Failed to start Keymist:
        echo         !EXE_PATH!
        exit /b 1
    )
    popd
    echo [INFO] Keymist launched.
    exit /b 0

::------------------------------------------------------------------------------
:: Helpers
::------------------------------------------------------------------------------

:is_up_to_date
    :: Returns 0 when the executable exists and is at least as new as every
    :: project build input, 1 when a rebuild is needed, and 2 when the
    :: PowerShell timestamp comparison cannot be run.
    if not exist "%EXE_PATH%" exit /b 1
    where powershell >nul 2>&1
    if errorlevel 1 exit /b 2

    set "KM_EXE_PATH=%EXE_PATH%"
    set "KM_PROJECT_ROOT=%PROJECT_ROOT%"
    powershell -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference = 'Stop'; $exe = Get-Item -LiteralPath $env:KM_EXE_PATH; $root = $env:KM_PROJECT_ROOT; $paths = @('CMakeLists.txt', 'CMakePresets.json', 'src', 'cmake', 'resources'); $newer = $false; foreach ($entry in $paths) { $full = Join-Path $root $entry; if (Test-Path -LiteralPath $full -PathType Container) { $items = Get-ChildItem -LiteralPath $full -Recurse -File -Force -ErrorAction SilentlyContinue } elseif (Test-Path -LiteralPath $full -PathType Leaf) { $items = @(Get-Item -LiteralPath $full -Force) } else { continue }; foreach ($item in $items) { if ($item.LastWriteTimeUtc -gt $exe.LastWriteTimeUtc) { $newer = $true; break } }; if ($newer) { break } }; if ($newer) { exit 1 } else { exit 0 }"
    exit /b !ERRORLEVEL!

:ensure_msvc
    :: Ensure cl.exe is available, initializing the x64 MSVC developer
    :: environment automatically when run outside a Developer Command Prompt.
    where cl.exe >nul 2>&1
    if not errorlevel 1 (
        echo [INFO] MSVC compiler is already available on PATH.
        exit /b 0
    )

    echo [INFO] MSVC compiler is not on PATH. Looking for Visual Studio...
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if not exist "%VSWHERE%" (
        echo [ERROR] Visual Studio installer helper vswhere.exe was not found.
        echo         Install Visual Studio 2022 or Build Tools for Visual Studio 2022
        echo         with the "Desktop development with C++" workload, then re-run
        echo         this script.
        exit /b 1
    )

    set "VS_INSTALL_DIR="
    for /f "usebackq tokens=* delims=" %%V in (`"%VSWHERE%" -latest -products Microsoft.VisualStudio.Product.Enterprise Microsoft.VisualStudio.Product.Community Microsoft.VisualStudio.Product.Professional Microsoft.VisualStudio.Product.BuildTools -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath -format value`) do (
        set "VS_INSTALL_DIR=%%V"
    )
    if not defined VS_INSTALL_DIR (
        echo [ERROR] No Visual Studio installation with the C++ build tools was found.
        echo         Install Visual Studio 2022 or Build Tools for Visual Studio 2022
        echo         and select the "Desktop development with C++" workload.
        exit /b 1
    )

    echo [INFO] Found Visual Studio at: %VS_INSTALL_DIR%
    set "VSDEVCMD=%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat"
    if not exist "!VSDEVCMD!" (
        echo [ERROR] Visual Studio developer environment script was not found at:
        echo         !VSDEVCMD!
        echo         The Visual Studio installation appears incomplete. Repair it and
        echo         re-run this script.
        exit /b 1
    )

    echo [INFO] Initializing the MSVC x64 developer environment...
    call "%VSDEVCMD%" -arch=amd64 -host_arch=amd64 >nul
    if errorlevel 1 (
        echo [ERROR] Failed to initialize the MSVC developer environment.
        echo         Try running "!VSDEVCMD!" -arch=amd64 manually to see the error.
        exit /b 1
    )
    where cl.exe >nul 2>&1
    if errorlevel 1 (
        echo [ERROR] cl.exe is still not available after initializing Visual Studio.
        echo         Make sure the "Desktop development with C++" workload is installed.
        exit /b 1
    )
    echo [INFO] MSVC environment initialized.
    exit /b 0

:check_qt_available
    :: Returns 0 when at least one path in CMAKE_PREFIX_PATH contains the
    :: Qt 6 CMake package, otherwise returns 1.
    if not defined CMAKE_PREFIX_PATH exit /b 1
    setlocal EnableDelayedExpansion
    set "QT_FOUND=0"
    for %%P in ("%CMAKE_PREFIX_PATH:;=" "%") do (
        if exist "%%~fP\lib\cmake\Qt6\Qt6Config.cmake" set "QT_FOUND=1"
    )
    if "!QT_FOUND!"=="1" (
        endlocal & exit /b 0
    )
    endlocal & exit /b 1

:add_qt_to_path
    :: Prepends the Qt bin directory to PATH so development builds can load
    :: the Qt 6 runtime DLLs when launched directly.
    if not defined CMAKE_PREFIX_PATH exit /b 0
    for %%P in ("%CMAKE_PREFIX_PATH:;=" "%") do (
        if exist "%%~fP\bin" set "PATH=%%~fP\bin;!PATH!"
    )
    exit /b 0
