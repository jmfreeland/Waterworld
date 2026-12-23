@echo off
setlocal
cd /d "%~dp0"
for /f "usebackq tokens=*" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat"
if not exist build mkdir build
for %%i in (vertex grid spray marine jelly) do fxc /nologo /O3 /T vs_5_0 /E %%i /Fh build\%%i.h ocean.hlsl || exit /b 1
for %%i in (longField largeField fineField air shadowMap atmosphere sky water sparkle radiance gel composite) do fxc /nologo /O3 /T ps_5_0 /E %%i /Fh build\%%i.h ocean.hlsl || exit /b 1
set "app=Waterworld.exe"
if /i "%~1"=="waves" set "app=Waterworld-Waves.exe"
if /i "%~1"=="preview" set "app=build\Waterworld.exe"
cl /nologo /EHsc /O2 /MT /std:c++17 /Fobuild\ /Fe%app% main.cpp user32.lib gdi32.lib d3d11.lib dxgi.lib winmm.lib /link /IMPLIB:build\Waterworld.lib || exit /b 1
if /i not "%~1"=="check" if /i not "%~1"=="waves" exit /b 0
cl /nologo /EHsc /O2 /MT /std:c++17 /Fobuild\ /Febuild\CheckTime.exe CheckTime.cpp user32.lib gdi32.lib d3d11.lib dxgi.lib winmm.lib ole32.lib /link /SUBSYSTEM:CONSOLE
