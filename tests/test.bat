@echo off
where cl >nul 2>nul || call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist ..\build\test mkdir ..\build\test
cl /nologo /W3 /O2 /EHa /MT /utf-8 /std:c++17 /D_CRT_SECURE_NO_WARNINGS offline.cpp /Fo:..\build\test\ /Fe:..\build\test\offline.exe kernel32.lib user32.lib || exit /b 1
cd ..\build\test && .\offline.exe %1 %2
