@echo off
rem Makes a zip of the finished game for people who only want to play it, and puts it on GitHub's releases page.
rem Builds the game first if this version has not been built yet.
rem Usage: ShareWithFriends.bat [zip]     With "zip" it only makes the zip, and uploads nothing.
setlocal
set "REPO=DamoVOTF1/Games"
for %%I in ("%~dp0..") do set "GAME=%%~fI"
set "VERSION=unknown"
for /f "tokens=2 delims==" %%V in ('findstr /b "ProjectVersion=" "%GAME%\Config\DefaultGame.ini"') do set "VERSION=%%V"
set "NAME=TheCollapse-for-Friends-v%VERSION%"
set "TITLE=TheCollapse for Friends v%VERSION%"
set "BUILT=%GAME%\Builds\Windows"
set "ZIP=%GAME%\Builds\%NAME%.zip"
set "LINK=https://github.com/%REPO%/releases/latest"
title %TITLE%
echo %TITLE%
echo.

rem PackageWindows.bat leaves a note of what it built.
set "HAVE="
if exist "%BUILT%\TheCollapse.exe" if exist "%GAME%\Builds\Built.txt" set /p HAVE=<"%GAME%\Builds\Built.txt"
if "%HAVE%"=="%VERSION% Shipping" goto :zip
echo This version has not been built yet, so that comes first.
set "COLLAPSE_SHARING=1"
call "%~dp0PackageWindows.bat" Shipping
if errorlevel 1 goto :nobuild
title %TITLE%

:zip
echo.
echo Making the zip, which takes a few minutes
set "FOLDER=%GAME%\Builds\The Collapse"
robocopy "%BUILT%" "%FOLDER%" /MIR /XF *.pdb Manifest_*.txt /XD Saved /R:2 /W:2 /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 goto :nozip
copy /y "%~dp0ForFriends.txt" "%FOLDER%\Read me first.txt" >nul
if exist "%ZIP%" del /q "%ZIP%"
rem Windows' own tar, by its full name, because the one that comes with Git cannot make a zip.
"%SystemRoot%\System32\tar.exe" -a -c -f "%ZIP%" -C "%GAME%\Builds" "The Collapse"
if errorlevel 1 goto :nozip
if not exist "%ZIP%" goto :nozip
rmdir /s /q "%FOLDER%"
echo Made %ZIP%
if /i "%~1"=="zip" goto :justzip
powershell -NoProfile -Command "if ((Get-Item -LiteralPath $env:ZIP).Length -ge 2GB) { exit 1 }"
if errorlevel 1 goto :toobig

rem GitHub's uploader does it all. Without it, the page opens with everything but the file filled in.
call :findgh
if defined GH goto :login
echo.
echo GitHub's own uploader, GitHub CLI, is not on this PC. With it, this script does the whole upload by itself.
set "ANSWER="
set /p "ANSWER=Install it now? Type Y for yes, or just press Enter to upload in your browser: "
if /i not "%ANSWER%"=="Y" goto :browser
winget install --id GitHub.cli --exact --source winget
call :findgh
if not defined GH goto :browser

:login
"%GH%" auth status --hostname github.com >nul 2>nul
if not errorlevel 1 goto :upload
echo.
echo Sign in to GitHub in the browser window that opens. You only do this once.
"%GH%" auth login --hostname github.com --git-protocol https --web
if errorlevel 1 goto :browser

:upload
echo.
echo Uploading to GitHub
"%GH%" release view "%NAME%" --repo %REPO% >nul 2>nul
if errorlevel 1 goto :new
rem This version is there already, so swap the file.
"%GH%" release upload "%NAME%" "%ZIP%#%TITLE%" --clobber --repo %REPO%
if errorlevel 1 goto :browser
goto :shared

:new
"%GH%" release create "%NAME%" "%ZIP%#%TITLE%" --repo %REPO% --target main --latest --title "%TITLE%" --notes-file "%~dp0ForFriends.txt"
if errorlevel 1 goto :browser

:shared
echo.
echo Done. Send your friend this link. It always leads to the latest version:
echo   %LINK%
start "" "%LINK%"
pause
exit /b 0

:browser
echo.
echo Your browser is opening a new release on GitHub, and a folder with the zip in it.
echo   1. Drag %NAME%.zip onto the box that says "Attach binaries".
echo   2. Wait for it to finish, then press Publish release.
echo   3. Send your friend this link. It always leads to the latest version:
echo        %LINK%
start "" explorer /select,"%ZIP%"
start "" "https://github.com/%REPO%/releases/new?tag=%NAME%&target=main&title=TheCollapse+for+Friends+v%VERSION%&body=Download+%NAME%.zip+below,+unzip+all+of+it,+and+open+TheCollapse.exe."
pause
exit /b 0

:justzip
start "" explorer /select,"%ZIP%"
pause
exit /b 0

:nobuild
echo.
echo There is nothing to share, because the build failed.
pause
exit /b 1

:nozip
echo.
echo The zip could not be made. Copy the lines above and send them to Claude.
pause
exit /b 1

:toobig
echo.
echo The zip is over 2 GB, which is more than GitHub takes. It can still be shared from Google Drive or OneDrive.
start "" explorer /select,"%ZIP%"
pause
exit /b 1

:findgh
set "GH="
for %%G in (gh.exe) do if not "%%~$PATH:G"=="" set "GH=%%~$PATH:G"
if defined GH exit /b 0
if exist "%ProgramFiles%\GitHub CLI\gh.exe" set "GH=%ProgramFiles%\GitHub CLI\gh.exe"
if defined GH exit /b 0
if exist "%LOCALAPPDATA%\Programs\GitHub CLI\gh.exe" set "GH=%LOCALAPPDATA%\Programs\GitHub CLI\gh.exe"
exit /b 0
