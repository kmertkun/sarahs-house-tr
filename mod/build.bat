@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist build mkdir build
ml64 /nologo /c /Fo build\proxy.obj src\proxy.asm || exit /b 1
cl /nologo /std:c++17 /O2 /MT /EHsc /W3 /utf-8 /DUNICODE /D_UNICODE /D_CRT_SECURE_NO_WARNINGS /LD /Fobuild\ /Febuild\version.dll src\*.cpp build\proxy.obj /link /DEF:src\version.def /IMPLIB:build\version.lib user32.lib gdi32.lib ole32.lib advapi32.lib mfplat.lib mfreadwrite.lib mfuuid.lib delayimp.lib /DELAYLOAD:mfplat.dll /DELAYLOAD:mfreadwrite.dll || exit /b 1
echo Tamam: build\version.dll
