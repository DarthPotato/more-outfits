@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if not exist build mkdir build || exit /b 1
set "TMP=%CD%\build"
set "TEMP=%TMP%"
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /O2 /MT /std:c++17 /EHsc /W4 /DNDEBUG /I sdk\inc src\moreoutfits.cpp /Fo:build\ /link /DLL /OUT:build\MoreOutfits.asi /IMPLIB:build\MoreOutfits.lib sdk\lib\ViceHook.lib || exit /b 1
if /i not "%~1"=="test" exit /b 0
if "%~2"=="" exit /b 2
cl /nologo /O2 /MT /std:c++17 /EHsc /W4 tools\offline.cpp /Fo:build\ /Fe:build\offline.exe || exit /b 1
build\offline.exe "%~2" || exit /b 1
