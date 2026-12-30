@echo off
setlocal
cd /d "%~dp0" || exit /b 1
set "ARCH=%PROCESSOR_ARCHITECTURE%"
if defined PROCESSOR_ARCHITEW6432 set "ARCH=%PROCESSOR_ARCHITEW6432%"
if /i "%ARCH%"=="AMD64" set "ARCH=x64"
if /i "%~1"=="x64" set "ARCH=x64"
if /i "%~1"=="arm64" set "ARCH=arm64"
if /i "%ARCH%"=="arm64" (
    set "ARCH=arm64"
    set "TOOLS=amd64_arm64"
) else if /i "%ARCH%"=="x64" (
    set "TOOLS=amd64"
) else (
    echo Use build.cmd x64 or build.cmd arm64
    exit /b 1
)
set "VS="
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS (
    echo Install Visual Studio Build Tools with Desktop development with C++ and Windows 11 SDK.
    exit /b 1
)
call "%VS%\VC\Auxiliary\Build\vcvarsall.bat" %TOOLS% || exit /b 1
if /i not "%VSCMD_ARG_TGT_ARCH%"=="%ARCH%" exit /b 1
if not exist build mkdir build
pushd build || exit /b 1
set "FLAGS=/nologo /std:c++20 /utf-8 /permissive- /DUNICODE /D_UNICODE /O2 /MT /W4 /EHsc /guard:cf"
set "LIBS=shell32.lib ole32.lib user32.lib shlwapi.lib runtimeobject.lib /link /guard:cf"
if /i "%ARCH%"=="x64" set "LIBS=%LIBS% /CETCOMPAT"
cl %FLAGS% /LD ..\menu.cpp /Fe:TelegramMenu.dll %LIBS% || exit /b 1
cl %FLAGS% ..\sender.cpp /Fe:TelegramSaved.exe oleaut32.lib %LIBS% /SUBSYSTEM:WINDOWS || exit /b 1
cl %FLAGS% ..\tests.cpp /Fe:tests.exe %LIBS% || exit /b 1
popd
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0package.ps1" -Architecture %ARCH%
exit /b %errorlevel%
