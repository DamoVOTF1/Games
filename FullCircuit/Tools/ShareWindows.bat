@echo off
rem Puts the finished game on GitHub, ready for friends to download, under your own GitHub sign-in.
rem Build the game first. This sends the zip the build made, and is safe to run twice: the second time swaps the file.
setlocal
for %%I in ("%~dp0..") do set "FC_GAME=%%~fI"
set "FC_VERSION=unknown"
for /f "tokens=2 delims==" %%V in ('findstr /b "ProjectVersion=" "%FC_GAME%\Config\DefaultGame.ini"') do set "FC_VERSION=%%V"
set "FC_REPO=DamoVOTF1/Games"
set "FC_NAME=FullCircuit-for-Friends-v%FC_VERSION%"
set "FC_TITLE=Full Circuit for Friends v%FC_VERSION%"
set "FC_NOTES=%~dp0ReleaseNotes.md"
set "FC_LINK=https://github.com/%FC_REPO%/releases/tag/%FC_NAME%"
title %FC_TITLE%
echo %FC_TITLE%
echo.

set "FC_HOME=%USERPROFILE%\Games\Full Circuit"
if defined FULLCIRCUIT_FOLDER set "FC_HOME=%FULLCIRCUIT_FOLDER%"
set "FC_MADE=%FC_HOME% v%FC_VERSION% for friends.zip"
if not exist "%FC_MADE%" goto :nozip

rem GitHub does not keep spaces in file names, so it gets a copy with a plain one.
set "FC_PLACE=%TEMP%\FullCircuitShare"
if not exist "%FC_PLACE%" mkdir "%FC_PLACE%"
del /q "%FC_PLACE%\*.zip" 2>nul
set "FC_ZIP=%FC_PLACE%\%FC_NAME%.zip"
copy /y "%FC_MADE%" "%FC_ZIP%" >nul
if errorlevel 1 goto :nocopy

call :findgh
if not defined FC_GH goto :browser
"%FC_GH%" auth status --hostname github.com >nul 2>nul
if not errorlevel 1 goto :upload
echo Sign in to GitHub in the browser window that opens. This only happens once.
"%FC_GH%" auth login --hostname github.com --git-protocol https --web
if errorlevel 1 goto :browser

:upload
rem The Collapse keeps the link that always leads to the latest release, so this one never takes it.
echo Uploading, which takes a few minutes
"%FC_GH%" release view "%FC_NAME%" --repo %FC_REPO% >nul 2>nul
if errorlevel 1 goto :new
"%FC_GH%" release upload "%FC_NAME%" "%FC_ZIP%" --clobber --repo %FC_REPO%
if errorlevel 1 goto :browser
"%FC_GH%" release edit "%FC_NAME%" --repo %FC_REPO% --notes-file "%FC_NOTES%" >nul
goto :shared

:new
"%FC_GH%" release create "%FC_NAME%" "%FC_ZIP%" --repo %FC_REPO% --target main --latest=false --title "%FC_TITLE%" --notes-file "%FC_NOTES%"
if errorlevel 1 goto :browser

:shared
del /q "%FC_ZIP%" 2>nul
echo.
echo Done. Your friends can download it here:
echo   %FC_LINK%
start "" "%FC_LINK%"
pause
exit /b 0

:browser
echo.
echo GitHub's own uploader could not do it, so your browser is opening a new release, and a folder with the zip in it.
echo   1. Drag %FC_NAME%.zip onto the box that says "Attach binaries", and wait for it to finish.
echo   2. Untick "Set as the latest release", because that link belongs to The Collapse.
echo   3. Press Publish release.
start "" explorer /select,"%FC_ZIP%"
start "" "https://github.com/%FC_REPO%/releases/new?tag=%FC_NAME%&target=main&title=Full+Circuit+for+Friends+v%FC_VERSION%&body=Download+%FC_NAME%.zip+below,+unzip+all+of+it,+and+open+FullCircuit.exe."
pause
exit /b 0

:nozip
echo There is no zip of v%FC_VERSION% yet. Build the game first. It should then be here:
echo   %FC_MADE%
pause
exit /b 1

:nocopy
echo The zip could not be copied. There may not be enough room on the disk.
pause
exit /b 1

:findgh
set "FC_GH="
for %%G in (gh.exe) do if not "%%~$PATH:G"=="" set "FC_GH=%%~$PATH:G"
if defined FC_GH exit /b 0
if exist "%ProgramFiles%\GitHub CLI\gh.exe" set "FC_GH=%ProgramFiles%\GitHub CLI\gh.exe"
if defined FC_GH exit /b 0
if exist "%LOCALAPPDATA%\Programs\GitHub CLI\gh.exe" set "FC_GH=%LOCALAPPDATA%\Programs\GitHub CLI\gh.exe"
exit /b 0
