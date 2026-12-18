@echo off
rem ---------------------------------------------------------------------------
rem Builds SARGate for Windows x64 and packages it (installer + portable zip).
rem
rem Run from "x64 Native Tools Command Prompt for VS 2022".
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

cmake -S "%ROOT%" -B "%BUILD%" -G "%GENERATOR%" -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="%QTDIR%" -DSARGATE_BUILD_TESTS=%TESTS%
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
