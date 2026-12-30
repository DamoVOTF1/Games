@echo off
rem Gets the newest version of Fifth Point from GitHub, builds it, and puts it in Games\Fifth Point.
rem Double-click it whenever there is a new version. It can live anywhere, in a folder of its own: what it needs goes beside it, and it
rem keeps what Unreal has compiled, so that the next build is quicker.
rem Usage: UpdateAndBuild.bat [share] [again]
rem   share   puts the finished game on GitHub for friends as well
rem   again   builds the newest version even if it was built before
setlocal
set "TU_SHARE="
set "TU_AGAIN="
for %%A in (%*) do if /i "%%A"=="share" set "TU_SHARE=share"
for %%A in (%*) do if /i "%%A"=="again" set "TU_AGAIN=1"
set "TU_HERE=%~dp0"
set "TU_GAME=%TU_HERE%FifthPoint"
set "TU_NEW=%TU_HERE%New"
set "TU_DONE=%TU_HERE%Built.txt"
set "TU_TOOLS=%SystemRoot%\System32"
title Fifth Point: looking for a new version

echo Looking for the newest version of Fifth Point
if exist "%TU_NEW%" rmdir /s /q "%TU_NEW%"
mkdir "%TU_NEW%"
"%TU_TOOLS%\curl.exe" -sSfL -o "%TU_NEW%\Version.ini" "https://raw.githubusercontent.com/DamoVOTF1/Games/main/FifthPoint/Config/DefaultGame.ini"
if errorlevel 1 goto :offline
set "TU_VERSION="
for /f "tokens=2 delims==" %%V in ('findstr /b "ProjectVersion=" "%TU_NEW%\Version.ini"') do set "TU_VERSION=%%V"
if not defined TU_VERSION goto :offline
set "TU_WAS="
if exist "%TU_DONE%" set /p TU_WAS=<"%TU_DONE%"
if defined TU_AGAIN set "TU_WAS="
if "%TU_WAS%"=="%TU_VERSION%" goto :nothing

echo Downloading v%TU_VERSION%
"%TU_TOOLS%\curl.exe" -fL --retry 3 -o "%TU_NEW%\Source.zip" "https://github.com/DamoVOTF1/Games/raw/downloads-fifth-point/FifthPoint-v%TU_VERSION%.zip"
if errorlevel 1 goto :offline
"%TU_TOOLS%\tar.exe" -xf "%TU_NEW%\Source.zip" -C "%TU_NEW%"
if errorlevel 1 goto :broken
if not exist "%TU_NEW%\FifthPoint-v%TU_VERSION%\FifthPoint.uproject" goto :broken

rem Puts the new version over the old one, without what the old one had and this one has not. What was made on this PC stays.
robocopy "%TU_NEW%\FifthPoint-v%TU_VERSION%" "%TU_GAME%" /MIR /XD "%TU_GAME%\Binaries" "%TU_GAME%\Intermediate" "%TU_GAME%\Saved" "%TU_GAME%\DerivedDataCache" "%TU_GAME%\Builds" "%TU_GAME%\Content\Materials" /R:2 /W:2 /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 goto :broken
rmdir /s /q "%TU_NEW%"

call "%TU_GAME%\Tools\PackageWindows.bat" %TU_SHARE%
set "TU_RESULT=%ERRORLEVEL%"
rem What Unreal said, kept beside this script for whoever has to find out what went wrong.
robocopy "%LOCALAPPDATA%\UnrealBuildTool" "%TU_HERE%Logs\Compile" Log.txt /R:1 /W:1 /NFL /NDL /NJH /NJS /NP >nul
robocopy "%APPDATA%\Unreal Engine\AutomationTool\Logs" "%TU_HERE%Logs\Package" Log.txt /S /MAXAGE:1 /R:1 /W:1 /NFL /NDL /NJH /NJS /NP >nul
if not "%TU_RESULT%"=="0" exit /b 1
>"%TU_DONE%" echo %TU_VERSION%
exit /b 0

:nothing
rmdir /s /q "%TU_NEW%"
echo.
echo v%TU_VERSION% is the newest there is, and it has been built already.
pause
exit /b 0

:offline
echo.
echo GitHub could not be reached, so nothing was changed. Check the internet connection and try again.
pause
exit /b 1

:broken
echo.
echo The new version could not be unpacked. Copy the lines above and send them to Claude.
pause
exit /b 1
