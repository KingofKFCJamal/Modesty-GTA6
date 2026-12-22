@echo off
setlocal
cd /d "%~dp0"
if not defined VICEHOOK_SDK set "VICEHOOK_SDK=%~dp0..\vicehook-dl\v0160\release\SDK"
if not defined VSCMD_VER for /f "delims=" %%v in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath') do call "%%v\VC\Auxiliary\Build\vcvars64.bat"
if not exist build mkdir build
cd build
set "flags=/nologo /std:c++17 /EHsc /MT /O2"
cl %flags% ..\tests\test.cpp user32.lib gdi32.lib && test.exe || exit /b 1
cl %flags% ..\tests\hud_test.cpp user32.lib gdi32.lib && hud_test.exe || exit /b 1
cl %flags% /LD /I"%VICEHOOK_SDK%\inc" ..\Modesty.cpp user32.lib gdi32.lib "%VICEHOOK_SDK%\lib\ViceHook.lib" /link /OUT:Modesty.asi || exit /b 1
dumpbin /dependents Modesty.asi
