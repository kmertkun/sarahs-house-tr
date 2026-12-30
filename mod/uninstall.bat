@echo off
setlocal
set "GAME=%~dp0..\sarahs-house-win"
if not exist "%GAME%\version.dll" echo Mod kurulu degil. & exit /b 0
del "%GAME%\version.dll"
if exist "%GAME%\version.dll" echo Silinemedi. Oyun acik olabilir, kapatip tekrar dene. & exit /b 1
echo Mod kaldirildi. Ceviri ve sesler TRMod klasorunde duruyor, istersen elle sil.
