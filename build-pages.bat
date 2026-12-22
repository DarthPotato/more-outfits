@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if not exist build mkdir build
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /O2 /MT /std:c++17 /EHsc /W4 tools\test_pages.cpp /Fo:build\ /Fe:build\test_pages.exe || exit /b 1
build\test_pages.exe || exit /b 1
cl /nologo /O2 /MT /std:c++17 /EHsc /W4 /I sdk\inc src\wardrobe_pages.cpp /Fo:build\ /link /DLL /OUT:build\WardrobePages.asi /IMPLIB:build\WardrobePages.lib sdk\lib\ViceHook.lib
