@echo off
rem Called by build.bat, which sets up the compiler.
cl /nologo /TC /O2 /MT /w /c /Iaudio /Foaudio\Zydis.obj audio\Zydis.c || exit /b 1
cl /nologo /std:c++latest /O2 /EHsc /MT /utf-8 /c /D_CRT_SECURE_NO_WARNINGS /Iaudio /Foaudio\safetyhook.obj audio\safetyhook.cpp || exit /b 1
