@echo off
setlocal
cd /d "%~dp0"
rem Finds the C++ build tools of Visual Studio. Needs the "Desktop development with C++" workload.
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo Visual Studio C++ build tools not found.& exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
call menu-banner.bat || exit /b 1
if not exist audio\safetyhook.obj call audio-build.bat || exit /b 1
cl /nologo /std:c++latest /O2 /MT /EHsc /utf-8 /c /Iaudio motor.cpp || exit /b 1
lib /nologo /machine:x64 /def:ViceHook.def /out:ViceHook.lib || exit /b 1
cl /nologo /LD /MT /O2 /std:c++17 /EHsc /utf-8 /W4 AutoTuningPlus.cpp motor.obj audio\safetyhook.obj audio\Zydis.obj ViceHook.lib menu-banner.res user32.lib /link /out:RealDriversMod.asi || exit /b 1
echo Built RealDriversMod.asi
