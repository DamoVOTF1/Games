@echo off
rem Has the game show itself round: every screen, and all four missions flown by nobody. The pictures go in
rem %LOCALAPPDATA%\FifthPoint\Saved\Tour, with Notes.txt beside them once it has finished. It takes about half an hour and makes no sound.
rem It can be run from here, or from a folder beside the game's.
setlocal
set "TU_EXE=%~dp0..\..\Fifth Point\FifthPoint.exe"
if not exist "%TU_EXE%" set "TU_EXE=%~dp0..\Fifth Point\FifthPoint.exe"
if not exist "%TU_EXE%" set "TU_EXE=%~dp0..\..\..\Fifth Point\FifthPoint.exe"
if not exist "%TU_EXE%" (echo Could not find FifthPoint.exe & pause & exit /b 1)
if exist "%LOCALAPPDATA%\FifthPoint\Saved\Tour" rmdir /s /q "%LOCALAPPDATA%\FifthPoint\Saved\Tour"
start "" "%TU_EXE%" -Tour -nosound -windowed -ResX=1600 -ResY=900
