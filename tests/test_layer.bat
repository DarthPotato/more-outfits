@echo off
where cl >nul 2>nul || call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist ..\build\layer mkdir ..\build\layer
cl /nologo /W3 /O2 /LD /MT /std:c++17 fake_xinput.cpp /Fo:..\build\layer\ /Fe:..\build\layer\xinput1_4.dll /link /DEF:fake_xinput.def /IMPLIB:..\build\layer\fake_xinput.lib || exit /b 1
cl /nologo /W3 /O2 /LD /MT /std:c++17 fake_layer.cpp /Fo:..\build\layer\ /Fe:..\build\layer\fake_layer.dll /link /IMPLIB:..\build\layer\fake_layer.lib ..\build\layer\fake_xinput.lib user32.lib || exit /b 1
cl /nologo /W3 /O2 /EHa /MT /utf-8 /std:c++17 /D_CRT_SECURE_NO_WARNINGS layer.cpp /Fo:..\build\layer\ /Fe:..\build\layer\layer.exe kernel32.lib user32.lib || exit /b 1
cd ..\build\layer && .\layer.exe
