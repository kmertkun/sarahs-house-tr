@echo off
setlocal
set "MOD=%~dp0"
set "GAME=%~dp0..\sarahs-house-win"
if not exist "%GAME%\SarahsHouse.exe" echo Oyun bulunamadi: %GAME% & exit /b 1
if not exist "%MOD%build\version.dll" echo Once build.bat calistir. & exit /b 1
copy /y "%MOD%build\version.dll" "%GAME%\version.dll" >nul || (echo Kopyalanamadi. Oyun acik olabilir, kapatip tekrar dene. & exit /b 1)
if not exist "%GAME%\TRMod\audio" mkdir "%GAME%\TRMod\audio"
echo Kuruldu. Oyunu ac, menu icin F1'e bas.
