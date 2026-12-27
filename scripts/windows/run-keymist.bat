@echo off
::==============================================================================
:: Keymist Windows Run Script (One-Click Launcher)
::==============================================================================
:: Checks dependencies, initializes the MSVC environment when needed, discovers
:: a compatible Qt 6 MSVC 2022 x64 kit, builds Keymist when the executable is
:: missing or source files are newer, launches it, and reuses an up-to-date
:: executable without rebuilding.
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

        call :resolve_qt required
        if errorlevel 1 exit /b 1
        echo [INFO] Using Qt !QT_KIT_VERSION! kit: !QT_KIT_PATH!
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
        call :resolve_qt optional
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

    :: Make Qt runtime DLLs from the selected kit discoverable when needed.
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

:resolve_qt
    :: Find a usable Qt 6 MSVC x64 kit for the selected configuration.
    :: Reuse a valid CMAKE_PREFIX_PATH or cached Qt configuration first, then
    :: auto-discover installations on available drives, prioritizing F:.
    set "QT_MODE=%~1"
    if /I "!QT_MODE!"=="required" (
        set "QT_VERBOSE=1"
    ) else (
        set "QT_VERBOSE=0"
    )
    set "QT_KIT_PATH="
    set "QT_KIT_VERSION="
    set "QT_KIT_SCORE=-1"
    set "QT_KIT_SOURCE="
    set "QT_LAST_INVALID="
    set "QT_SELECT_MODE=first"

    if defined CMAKE_PREFIX_PATH (
        call :try_prefix_list_qt "!CMAKE_PREFIX_PATH!"
        if defined QT_KIT_PATH set "QT_KIT_SOURCE=environment"
    )

    if not defined QT_KIT_PATH if exist "!CMAKE_CACHE!" (
        call :try_cached_qt
        if defined QT_KIT_PATH set "QT_KIT_SOURCE=build cache"
    )

    if not defined QT_KIT_PATH (
        set "QT_SELECT_MODE=best"
        call :discover_qt
        if defined QT_KIT_PATH set "QT_KIT_SOURCE=auto-discovery"
    )

    if defined QT_KIT_PATH (
        if /I not "!QT_KIT_SOURCE!"=="environment" set "CMAKE_PREFIX_PATH=!QT_KIT_PATH!"
        exit /b 0
    )

    if /I "!QT_MODE!"=="optional" exit /b 1
    call :print_qt_error
    exit /b 1

:try_prefix_list_qt
    :: Try each semicolon-separated entry in a CMAKE_PREFIX_PATH-style value.
    set "QT_PREFIX_REMAIN=%~1"
    :try_prefix_list_qt_loop
    if not defined QT_PREFIX_REMAIN exit /b 0
    set "QT_PREFIX_ITEM="
    for /f "tokens=1,* delims=;" %%A in ("!QT_PREFIX_REMAIN!") do (
        set "QT_PREFIX_ITEM=%%~A"
        set "QT_PREFIX_REMAIN=%%B"
    )
    if defined QT_PREFIX_ITEM call :try_qt_kit "!QT_PREFIX_ITEM!"
    if defined QT_KIT_PATH exit /b 0
    goto :try_prefix_list_qt_loop

:try_cached_qt
    :: Reuse a previously configured Qt location from CMakeCache.txt only when
    :: it still validates for the selected build configuration.
    set "QT_CACHE_PREFIX="
    for /f "usebackq tokens=1,* delims==" %%A in (`findstr /B /C:"CMAKE_PREFIX_PATH:" "!CMAKE_CACHE!" 2^>nul`) do (
        if not "%%B"=="" set "QT_CACHE_PREFIX=%%B"
    )
    if defined QT_CACHE_PREFIX call :try_prefix_list_qt "!QT_CACHE_PREFIX!"
    if defined QT_KIT_PATH exit /b 0

    set "QT_CACHE_CORE_DIR="
    for /f "usebackq tokens=1,* delims==" %%A in (`findstr /B /C:"Qt6Core_DIR:PATH=" "!CMAKE_CACHE!" 2^>nul`) do (
        if not "%%B"=="" set "QT_CACHE_CORE_DIR=%%B"
    )
    if not defined QT_CACHE_CORE_DIR exit /b 1
    set "QT_CACHE_CORE_DIR=!QT_CACHE_CORE_DIR:/=\!"
    set "QT_CACHE_KIT=!QT_CACHE_CORE_DIR:\lib\cmake\Qt6Core=!"
    if /I "!QT_CACHE_KIT!"=="!QT_CACHE_CORE_DIR!" exit /b 1
    call :try_qt_kit "!QT_CACHE_KIT!"
    exit /b 0

:discover_qt
    :: Search available drives in priority order (F: first), checking common Qt
    :: roots and drive-root version directories such as F:\6.12.1\msvc2022_64.
    set "QT_DRIVES_CHECKED="
    for %%D in (F C D E G H I J K L M N O P Q R S T U V W X Y Z) do (
        if exist "%%D:\" (
            set "QT_DRIVES_CHECKED=!QT_DRIVES_CHECKED!%%D: "
            call :search_qt_drive %%D
        )
    )
    if defined USERPROFILE if exist "!USERPROFILE!\Qt" call :search_qt_root "!USERPROFILE!\Qt"
    exit /b 0

:search_qt_drive
    set "QT_DRIVE=%~1"
    for %%R in (Qt Qt6 "Program Files\Qt" "Program Files (x86)\Qt" "Development\Qt" "Dev\Qt" "Tools\Qt" "Software\Qt" "SDK\Qt" "Apps\Qt" "Libraries\Qt") do (
        if exist "!QT_DRIVE!:\%%~R" call :search_qt_root "!QT_DRIVE!:\%%~R"
    )
    for /f "delims=" %%V in ('dir /b /ad "!QT_DRIVE!:\" 2^>nul ^| findstr /R "^[0-9][0-9.]*$"') do (
        call :try_qt_kit "!QT_DRIVE!:\%%V"
        for /d %%K in ("!QT_DRIVE!:\%%V\*") do call :try_qt_kit "%%~fK"
    )
    exit /b 0

:search_qt_root
    :: Check a Qt root itself, immediate kit folders, and version\kit layouts.
    set "QT_ROOT=%~1"
    if not exist "!QT_ROOT!" exit /b 0
    call :try_qt_kit "!QT_ROOT!"
    for /d %%A in ("!QT_ROOT!\*") do (
        call :try_qt_kit "%%~fA"
        for /d %%B in ("%%~fA\*") do call :try_qt_kit "%%~fB"
    )
    exit /b 0

:try_qt_kit
    :: Validate one candidate kit directory and select it if it is a complete
    :: Qt 6 x86_64 MSVC kit for the active configuration.
    set "QT_CAND=%~1"
    if not defined QT_CAND exit /b 1
    if not exist "!QT_CAND!\lib\cmake\Qt6\Qt6Config.cmake" exit /b 1
    for %%I in ("!QT_CAND!") do set "QT_CAND=%%~fI"
    if "!QT_CAND:~-1!"=="\" set "QT_CAND=!QT_CAND:~0,-1!"

    set "QT_CAND_VERSION="
    set "QT_CAND_ARCH="
    if exist "!QT_CAND!\mkspecs\qconfig.pri" (
        for /f "usebackq tokens=1,* delims==" %%A in (`findstr /B /C:"QT_VERSION = " "!QT_CAND!\mkspecs\qconfig.pri" 2^>nul`) do (
            for /f "tokens=* delims= " %%V in ("%%B") do set "QT_CAND_VERSION=%%V"
        )
        for /f "usebackq tokens=1,* delims==" %%A in (`findstr /B /C:"QT_ARCH = " "!QT_CAND!\mkspecs\qconfig.pri" 2^>nul`) do (
            for /f "tokens=* delims= " %%V in ("%%B") do set "QT_CAND_ARCH=%%V"
        )
    )

    set "QT_INVALID_REASON="
    if not defined QT_CAND_VERSION (
        set "QT_INVALID_REASON=missing QT_VERSION in mkspecs\qconfig.pri"
    )
    if not defined QT_INVALID_REASON (
        set "QT_VER_MAJOR="
        set "QT_VER_MINOR="
        for /f "tokens=1,2 delims=." %%A in ("!QT_CAND_VERSION!") do (
            set "QT_VER_MAJOR=%%A"
            set "QT_VER_MINOR=%%B"
        )
        set "QT_BAD_VERSION="
        for /f "delims=0123456789" %%X in ("!QT_VER_MAJOR!") do set "QT_BAD_VERSION=1"
        if defined QT_BAD_VERSION set "QT_INVALID_REASON=invalid Qt version !QT_CAND_VERSION!"
    )
    if not defined QT_INVALID_REASON if not "!QT_VER_MAJOR!"=="6" (
        set "QT_INVALID_REASON=Qt major version is !QT_VER_MAJOR!, but Qt 6 is required"
    )
    if not defined QT_INVALID_REASON (
        set "QT_BAD_MINOR="
        set "QT_MINOR_NUM=0"
        for /f "delims=0123456789" %%X in ("!QT_VER_MINOR!") do set "QT_BAD_MINOR=1"
        if defined QT_BAD_MINOR set "QT_INVALID_REASON=invalid Qt version !QT_CAND_VERSION!"
    )
    if not defined QT_INVALID_REASON (
        set /a QT_MINOR_NUM=!QT_VER_MINOR! 2>nul
        if !QT_MINOR_NUM! LSS 5 set "QT_INVALID_REASON=Qt !QT_CAND_VERSION! is older than Qt 6.5"
    )
    if not defined QT_INVALID_REASON (
        if not defined QT_CAND_ARCH set "QT_INVALID_REASON=missing QT_ARCH in mkspecs\qconfig.pri"
    )
    if not defined QT_INVALID_REASON if /I not "!QT_CAND_ARCH!"=="x86_64" (
        set "QT_INVALID_REASON=expected x86_64 architecture, found QT_ARCH=!QT_CAND_ARCH!"
    )

    if not defined QT_INVALID_REASON for %%M in (Core Gui Widgets) do (
        if not exist "!QT_CAND!\lib\cmake\Qt6%%M\Qt6%%MConfig.cmake" set "QT_INVALID_REASON=missing CMake package lib\cmake\Qt6%%M\Qt6%%MConfig.cmake"
    )

    if not defined QT_INVALID_REASON (
        if /I "!BUILD_CONFIG!"=="Debug" (
            set "QT_REQUIRED_LIBS=Qt6Cored.lib Qt6Guid.lib Qt6Widgetsd.lib"
            set "QT_REQUIRED_DLLS=Qt6Cored.dll Qt6Guid.dll Qt6Widgetsd.dll"
        ) else (
            set "QT_REQUIRED_LIBS=Qt6Core.lib Qt6Gui.lib Qt6Widgets.lib"
            set "QT_REQUIRED_DLLS=Qt6Core.dll Qt6Gui.dll Qt6Widgets.dll"
        )
        for %%L in (!QT_REQUIRED_LIBS!) do (
            if not defined QT_INVALID_REASON if not exist "!QT_CAND!\lib\%%L" set "QT_INVALID_REASON=missing MSVC import library lib\%%L"
        )
        for %%L in (!QT_REQUIRED_DLLS!) do (
            if not defined QT_INVALID_REASON if not exist "!QT_CAND!\bin\%%L" set "QT_INVALID_REASON=missing Qt runtime DLL bin\%%L"
        )
    )

    if defined QT_INVALID_REASON (
        if exist "!QT_CAND!\lib\libQt6Core.a" set "QT_INVALID_REASON=!QT_INVALID_REASON!; this is a MinGW-built Qt kit (lib\libQt6Core.a), not an MSVC kit"
        set "QT_LAST_INVALID=!QT_CAND! - Qt !QT_CAND_VERSION! - !QT_INVALID_REASON!"
        if /I "!QT_VERBOSE!"=="1" (
            echo [WARN] Skipping incompatible Qt kit: !QT_CAND!
            echo        Qt version: !QT_CAND_VERSION!
            echo        Reason: !QT_INVALID_REASON!
        )
        exit /b 1
    )

    set "QT_SCORE=0"
    if /I "!QT_CAND_VERSION:~0,4!"=="6.8." set /a QT_SCORE+=100
    set "QT_PATH_CHECK=!QT_CAND:\msvc2022_64=!"
    if /I not "!QT_PATH_CHECK!"=="!QT_CAND!" set /a QT_SCORE+=20
    set "QT_PATH_CHECK=!QT_CAND:\msvc=!"
    if /I not "!QT_PATH_CHECK!"=="!QT_CAND!" set /a QT_SCORE+=5

    if not defined QT_KIT_PATH (
        set "QT_KIT_PATH=!QT_CAND!"
        set "QT_KIT_VERSION=!QT_CAND_VERSION!"
        set "QT_KIT_SCORE=!QT_SCORE!"
        if /I "!QT_VERBOSE!"=="1" echo [INFO] Found compatible Qt kit: !QT_CAND! - Qt !QT_CAND_VERSION!
        exit /b 0
    )
    if /I "!QT_SELECT_MODE!"=="best" if !QT_SCORE! GTR !QT_KIT_SCORE! (
        set "QT_KIT_PATH=!QT_CAND!"
        set "QT_KIT_VERSION=!QT_CAND_VERSION!"
        set "QT_KIT_SCORE=!QT_SCORE!"
        if /I "!QT_VERBOSE!"=="1" echo [INFO] Found compatible Qt kit: !QT_CAND! - Qt !QT_CAND_VERSION!
    )
    exit /b 0

:print_qt_error
    echo.
    echo [ERROR] No compatible Qt 6 MSVC 2022 x64 kit was found.
    echo         Required: Qt 6.5 or newer with Core, Gui, and Widgets CMake
    echo         packages plus x86_64 MSVC import libraries and runtime DLLs
    echo         for the !BUILD_CONFIG! configuration.
    if defined QT_LAST_INVALID (
        echo         Last rejected Qt candidate:
        echo             !QT_LAST_INVALID!
    )
    if defined CMAKE_PREFIX_PATH (
        echo         CMAKE_PREFIX_PATH currently contains:
        echo             !CMAKE_PREFIX_PATH!
    )
    echo         Searched drives in priority order: !QT_DRIVES_CHECKED!
    echo         Searched locations under each drive:
    echo             \Qt\^<version^>\^<kit^>
    echo             \Qt6\^<version^>\^<kit^>
    echo             \Program Files\Qt\^<version^>\^<kit^>
    echo             \Program Files ^(x86^)\Qt\^<version^>\^<kit^>
    echo             \Development\Qt\^<version^>\^<kit^>
    echo             \Dev\Qt\^<version^>\^<kit^>
    echo             \Tools\Qt\^<version^>\^<kit^>
    echo             \Software\Qt\^<version^>\^<kit^>
    echo             \SDK\Qt\^<version^>\^<kit^>
    echo             \Apps\Qt\^<version^>\^<kit^>
    echo             \Libraries\Qt\^<version^>\^<kit^>
    echo             \^<version^>\^<kit^>   (for example F:\6.12.1\msvc2022_64)
    echo             Qt locations cached in the existing build directory
    echo             CMAKE_PREFIX_PATH entries already in the environment
    echo         Install or select the Qt 6 "MSVC 2022 64-bit" kit, or set
    echo         CMAKE_PREFIX_PATH to a compatible kit, then re-run this script.
    echo         Dependencies are never downloaded or installed automatically.
    exit /b 0

:add_qt_to_path
    :: Prepends Qt bin directories from CMAKE_PREFIX_PATH to PATH so
    :: development builds can load the Qt 6 runtime DLLs when launched.
    if not defined CMAKE_PREFIX_PATH exit /b 0
    set "QT_ADD_REMAIN=!CMAKE_PREFIX_PATH!"
    :add_qt_to_path_loop
    if not defined QT_ADD_REMAIN exit /b 0
    set "QT_ADD_ITEM="
    for /f "tokens=1,* delims=;" %%A in ("!QT_ADD_REMAIN!") do (
        set "QT_ADD_ITEM=%%~A"
        set "QT_ADD_REMAIN=%%B"
    )
    if defined QT_ADD_ITEM if exist "!QT_ADD_ITEM!\bin" set "PATH=!QT_ADD_ITEM!\bin;!PATH!"
    goto :add_qt_to_path_loop
