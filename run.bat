@echo off
setlocal EnableExtensions EnableDelayedExpansion

pushd "%~dp0"

set "CONFIG_PRESET=vs2022-release"
set "CONFIG_DIR=Release"
set "FORCE_BUILD=0"
set "NO_LAUNCH=0"

:parse_args
if "%~1"=="" goto :args_done
if /I "%~1"=="debug" (
    set "CONFIG_PRESET=vs2022-debug"
    set "CONFIG_DIR=Debug"
) else if /I "%~1"=="release" (
    set "CONFIG_PRESET=vs2022-release"
    set "CONFIG_DIR=Release"
) else if /I "%~1"=="build" (
    set "FORCE_BUILD=1"
) else if /I "%~1"=="--build" (
    set "FORCE_BUILD=1"
) else if /I "%~1"=="--no-launch" (
    set "NO_LAUNCH=1"
)
shift
goto :parse_args
:args_done

set "BUILD_DIR=%~dp0_build\%CONFIG_PRESET%"
set "EXE_PATH=%BUILD_DIR%\%CONFIG_DIR%\Caelum.exe"

if exist "%EXE_PATH%" (
    if "%FORCE_BUILD%"=="0" (
        echo [Caelum] Found existing build: "%EXE_PATH%"
        goto :launch_app
    )
)

rem --- Locate CMake (PATH or Visual Studio 2022 bundled CMake) ---
set "CMAKE_EXE="
where cmake >nul 2>nul
if not errorlevel 1 (
    set "CMAKE_EXE=cmake"
)

if not defined CMAKE_EXE (
    for %%E in (Community Professional Enterprise BuildTools) do (
        if not defined CMAKE_EXE (
            set "CANDIDATE=%ProgramFiles%\Microsoft Visual Studio\2022\%%E\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
            if exist "!CANDIDATE!" set "CMAKE_EXE=!CANDIDATE!"
        )
    )
)

if not defined CMAKE_EXE (
    if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" (
        for /f "usebackq tokens=*" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.Component.MSBuild -property installationPath`) do (
            if exist "%%I\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" (
                set "CMAKE_EXE=%%I\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
            )
        )
    )
)

if not defined CMAKE_EXE (
    echo [ERROR] CMake was not found on PATH or in Visual Studio 2022.
    echo Please install Visual Studio 2022 with "Desktop development with C++".
    if "%NO_LAUNCH%"=="0" pause
    popd
    exit /b 1
)

rem --- Ensure Git is reachable for initial FetchContent (Dear ImGui) if needed ---
where git >nul 2>nul
if errorlevel 1 (
    for %%E in (Community Professional Enterprise BuildTools) do (
        set "VS_GIT=%ProgramFiles%\Microsoft Visual Studio\2022\%%E\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd"
        if exist "!VS_GIT!\git.exe" set "PATH=!VS_GIT!;%PATH%"
    )
)

rem --- Step 1: CMake Configure (if not configured yet) ---
if not exist "%BUILD_DIR%\CMakeCache.txt" (
    echo [1/2] Configuring CMake preset "%CONFIG_PRESET%"...
    "%CMAKE_EXE%" --preset "%CONFIG_PRESET%"
    if errorlevel 1 (
        echo [ERROR] CMake configure failed.
        if "%NO_LAUNCH%"=="0" pause
        popd
        exit /b 1
    )
) else (
    echo [1/2] CMake cache already present in "_build\%CONFIG_PRESET%".
)

rem --- Step 2: Build ---
echo [2/2] Building Caelum (%CONFIG_DIR%)...
"%CMAKE_EXE%" --build --preset "%CONFIG_PRESET%"
if errorlevel 1 (
    echo [ERROR] Build failed.
    if "%NO_LAUNCH%"=="0" pause
    popd
    exit /b 1
)

if not exist "%EXE_PATH%" (
    echo [ERROR] Expected executable was not produced at "%EXE_PATH%".
    if "%NO_LAUNCH%"=="0" pause
    popd
    exit /b 1
)

:launch_app
if "%NO_LAUNCH%"=="1" (
    echo [Caelum] Ready at "%EXE_PATH%" [no-launch mode]
    popd
    exit /b 0
)

echo [Caelum] Launching interactive GUI...
start "" "%EXE_PATH%"
popd
exit /b 0
