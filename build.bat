@echo off
where cl >nul 2>nul || call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
cl /nologo /W3 /O2 /EHa /LD /MT /utf-8 /std:c++17 /D_CRT_SECURE_NO_WARNINGS src\moreoutfits.cpp /Fo:build\ /Fe:build\MoreOutfits.asi /link /IMPLIB:build\MoreOutfits.lib kernel32.lib user32.lib || exit /b 1
