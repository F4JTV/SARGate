@echo off
rem ---------------------------------------------------------------------------
rem Builds SARGate for Windows x64 and packages it (installer + portable zip).
rem
rem Run from "x64 Native Tools Command Prompt for VS 2022" (or 2026).
rem
rem Needs, installed once:
rem   - Visual Studio "Desktop development with C++" AND the individual
rem     component "C++ Clang Compiler for Windows" (clang-cl): the integrated
rem     modem is Dire Wolf compiled in, and its C sources use GCC extensions
rem     that cl.exe does not accept. CMake does not let one project mix
rem     clang-cl and cl, so clang-cl compiles everything, C and C++ alike; it
rem     speaks the MSVC ABI and runtime the Qt MSVC binaries expect. (The
rem     same arrangement as AX25Chess.)
rem   - Qt for MSVC 64-bit with Qt Multimedia
rem   - git, to fetch and patch the Dire Wolf 1.8.1 sources (first build)
rem   - Inno Setup 6, for the installer
rem
rem Environment (override before calling, or edit the defaults below):
rem   QTDIR   Qt for MSVC 64-bit with Qt Multimedia, e.g. C:\Qt\6.8.3\msvc2022_64
rem   ISCC    Inno Setup compiler (ISCC.exe)
rem   SARGATE_TESTS=1  also build and run the decoder tests
rem ---------------------------------------------------------------------------
setlocal EnableExtensions EnableDelayedExpansion

set "ROOT=%~dp0..\.."
for %%I in ("%ROOT%") do set "ROOT=%%~fI"
set "BUILD=%ROOT%\build-windows"
set "DIST=%ROOT%\dist"
set "STAGE=%DIST%\SARGate"

if "%QTDIR%"=="" set "QTDIR=C:\Qt\6.8.3\msvc2022_64"
if "%ISCC%"=="" set "ISCC=C:\Program Files (x86)\Inno Setup 6\ISCC.exe"

if not exist "%QTDIR%\bin\windeployqt.exe" (
    echo [ERROR] Qt not found in "%QTDIR%". Set QTDIR to your msvc2022_64 Qt folder.
    exit /b 1
)
if not exist "%QTDIR%\lib\cmake\Qt6Multimedia" (
    echo [ERROR] Qt Multimedia is missing from "%QTDIR%": add it with the Qt Maintenance Tool.
    exit /b 1
)
where cl >nul 2>nul
if errorlevel 1 (
    echo [ERROR] MSVC not found. Open the "x64 Native Tools Command Prompt for VS 2022".
    exit /b 1
)

rem clang-cl: in PATH when the Clang component is installed, otherwise in
rem the Visual Studio folder.
set "CLANG_CL="
where clang-cl >nul 2>nul
if not errorlevel 1 set "CLANG_CL=clang-cl"
if not defined CLANG_CL if defined VCINSTALLDIR if exist "%VCINSTALLDIR%Tools\Llvm\x64\bin\clang-cl.exe" set "CLANG_CL=%VCINSTALLDIR%Tools\Llvm\x64\bin\clang-cl.exe"
if not defined CLANG_CL (
    echo [ERROR] clang-cl.exe not found. The integrated modem ^(Dire Wolf^) needs it: install the
    echo         "C++ Clang Compiler for Windows" component with the Visual Studio Installer.
    exit /b 1
)
echo clang-cl: !CLANG_CL!

rem ---- Dire Wolf 1.8.1 sources for the integrated modem ----
set "DIREWOLF_DIR=%ROOT%\external\direwolf"
set "DIREWOLF_REF=1.8.1"
where git >nul 2>nul
if errorlevel 1 (
    echo [ERROR] git is needed to fetch and patch Dire Wolf: https://git-scm.com/download/win
    exit /b 1
)
rem A tree of another release ^(1.8, from an older checkout^) is replaced.
if exist "%DIREWOLF_DIR%\src\direwolf.h" (
    findstr /c:"set(direwolf_VERSION_MINOR \"8\")" "%DIREWOLF_DIR%\CMakeLists.txt" >nul 2>nul
    if errorlevel 1 ( rmdir /s /q "%DIREWOLF_DIR%" ) else (
        findstr /c:"set(direwolf_VERSION_PATCH \"1\")" "%DIREWOLF_DIR%\CMakeLists.txt" >nul 2>nul
        if errorlevel 1 (
            echo Dire Wolf in %DIREWOLF_DIR% is not %DIREWOLF_REF%: fetching it again
            rmdir /s /q "%DIREWOLF_DIR%"
        )
    )
)
if not exist "%DIREWOLF_DIR%\src\direwolf.h" (
    if exist "%DIREWOLF_DIR%" rmdir /s /q "%DIREWOLF_DIR%"
    echo Cloning Dire Wolf %DIREWOLF_REF% into %DIREWOLF_DIR%
    git -c advice.detachedHead=false clone --depth 1 --branch %DIREWOLF_REF% https://github.com/wb2osz/direwolf.git "%DIREWOLF_DIR%"
    if errorlevel 1 exit /b 1
)
rem Each patch the tree does not carry yet: one whose reverse applies is in place.
for %%P in ("%ROOT%\patches\direwolf\*.patch") do (
    git -C "%DIREWOLF_DIR%" apply --reverse --check --ignore-whitespace "%%~fP" >nul 2>nul
    if errorlevel 1 (
        echo Applying %%~nxP
        git -C "%DIREWOLF_DIR%" apply --ignore-whitespace "%%~fP"
        if errorlevel 1 (
            echo [ERROR] %%~nxP does not apply to the sources in %DIREWOLF_DIR%.
            exit /b 1
        )
    )
)

rem Version from CMakeLists.txt (first "VERSION x.y.z" line = project version)
set "VERSION="
for /f "tokens=2" %%V in ('findstr /r /c:"^ *VERSION [0-9]" "%ROOT%\CMakeLists.txt"') do (
    if not defined VERSION set "VERSION=%%V"
)
echo SARGate %VERSION% - Qt: %QTDIR%

set "GENERATOR=Ninja"
where ninja >nul 2>nul
if errorlevel 1 set "GENERATOR=NMake Makefiles"

set "TESTS=OFF"
if "%SARGATE_TESTS%"=="1" set "TESTS=ON"

cmake -S "%ROOT%" -B "%BUILD%" -G "%GENERATOR%" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QTDIR%" ^
    -DCMAKE_C_COMPILER="!CLANG_CL:\=/!" -DCMAKE_CXX_COMPILER="!CLANG_CL:\=/!" ^
    -DSARGATE_BUILD_TESTS=%TESTS%
if errorlevel 1 exit /b 1
cmake --build "%BUILD%" --config Release
if errorlevel 1 exit /b 1

if "%TESTS%"=="ON" (
    pushd "%BUILD%"
    ctest --output-on-failure
    if errorlevel 1 ( popd & exit /b 1 )
    popd
)

rem ---- Stage the application ----
if exist "%STAGE%" rmdir /s /q "%STAGE%"
mkdir "%STAGE%"
copy /y "%BUILD%\sargate.exe" "%STAGE%\" >nul
rem windeployqt adds Qt Multimedia and its plugins because sargate.exe links it.
"%QTDIR%\bin\windeployqt.exe" --release --no-translations --compiler-runtime ^
    --qmldir "%ROOT%\qml" "%STAGE%\sargate.exe"
if errorlevel 1 exit /b 1

copy /y "%ROOT%\LICENSE" "%STAGE%\LICENSE.txt" >nul
rem The integrated modem is Dire Wolf ^(GPL-2.0-or-later^): its licence goes along.
copy /y "%DIREWOLF_DIR%\LICENSE" "%STAGE%\LICENSE-DireWolf.txt" >nul
copy /y "%ROOT%\README.md" "%STAGE%\README.md" >nul

rem ---- Portable zip ----
rem A "portable" marker next to the exe keeps the settings in SARGate.ini
rem beside it instead of the registry (see main.cpp).
type nul > "%STAGE%\portable"
set "ZIP=%DIST%\SARGate-%VERSION%-windows-x64-portable.zip"
if exist "%ZIP%" del /q "%ZIP%"
powershell -NoProfile -Command "Compress-Archive -Path '%STAGE%' -DestinationPath '%ZIP%'"
del /q "%STAGE%\portable"
echo Portable: %ZIP%

rem ---- Installer ----
if exist "%ISCC%" (
    "%ISCC%" /Q "/DMyAppVersion=%VERSION%" "/DSourceDir=%STAGE%" "/DOutputDir=%DIST%" ^
        "%ROOT%\packaging\windows\sargate.iss"
    if errorlevel 1 exit /b 1
    echo Installer: %DIST%\SARGate-%VERSION%-setup.exe
) else (
    echo [WARNING] Inno Setup not found at "%ISCC%": installer skipped.
)

echo.
echo Done.
endlocal
