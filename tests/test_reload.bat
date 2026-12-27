@echo off
where cl >nul 2>nul || call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist ..\build\reload mkdir ..\build\reload
cl /nologo /W3 /O2 /EHsc /LD /MT /std:c++17 fake_vicehook.cpp /Fo:..\build\reload\ /Fe:..\build\reload\ViceHook.dll /link /IMPLIB:..\build\reload\ViceHook.lib || exit /b 1
cl /nologo /W3 /O2 /EHa /MT /std:c++17 /D_CRT_SECURE_NO_WARNINGS reload.cpp /Fo:..\build\reload\ /Fe:..\build\reload\reload.exe || exit /b 1
cd ..\build\reload && .\reload.exe ..\MoreOutfits.asi %1
