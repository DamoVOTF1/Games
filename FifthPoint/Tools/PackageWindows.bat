@echo off
rem Builds Fifth Point in Unreal and puts it in Games\Fifth Point in your user folder, the same place for every version.
rem Usage: PackageWindows.bat [share] [Development]
rem   share        also zips it for friends and puts the zip on GitHub, as a release of its own for each version. Anything it has to
rem                ask is asked at the start, so you can leave it to get on with it
rem   Development  a build that writes logs. It is never uploaded
rem Set FIFTHPOINT_FOLDER to have the game somewhere else.
rem Everything set in here starts with FP_, because Unreal and Visual Studio get to see it too, and they read some names as orders
rem to them. LINK is one.
setlocal
set "FP_CONFIG=Shipping"
set "FP_SHARE="
for %%A in (%*) do if /i "%%A"=="share" set "FP_SHARE=1"
for %%A in (%*) do if /i "%%A"=="Development" set "FP_CONFIG=Development"
if /i not "%FP_CONFIG%"=="Shipping" set "FP_SHARE="
for %%I in ("%~dp0..") do set "FP_GAME=%%~fI"
set "FP_PROJECT=%FP_GAME%\FifthPoint.uproject"
set "FP_VERSION=unknown"
for /f "tokens=2 delims==" %%V in ('findstr /b "ProjectVersion=" "%FP_GAME%\Config\DefaultGame.ini"') do set "FP_VERSION=%%V"
title Fifth Point v%FP_VERSION%
echo Fifth Point v%FP_VERSION%
echo.
set "FP_REPO=DamoVOTF1/Games"
set "FP_NAME=FifthPoint-for-Friends-v%FP_VERSION%"
set "FP_TITLE=FifthPoint for Friends v%FP_VERSION%"
set "FP_ZIP=%FP_GAME%\Builds\%FP_NAME%.zip"
set "FP_LINK=https://github.com/%FP_REPO%/releases/tag/%FP_NAME%"
rem This must never be marked as the latest release: that link belongs to The Collapse.
rem What is new in this version, and which commit it is. Both are written when the version is published.
set "FP_NOTES=%~dp0ReleaseNotes.md"
if not exist "%FP_NOTES%" set "FP_NOTES=%~dp0ForFriends.txt"
set "FP_COMMIT="
if exist "%~dp0Commit.txt" set /p FP_COMMIT=<"%~dp0Commit.txt"
if not defined FP_COMMIT set "FP_COMMIT=main"

rem Look for Unreal: UE_ROOT if you set it, the registry, the Epic Launcher's own list, then the usual folders.
set "FP_FOUND="
if defined UE_ROOT call :try "%UE_ROOT%"
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul') do call :try "%%B"
for /f "usebackq delims=" %%P in (`powershell -NoProfile -Command "((Get-Content -Raw ($env:ProgramData + '\Epic\UnrealEngineLauncher\LauncherInstalled.dat') -ErrorAction SilentlyContinue) | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -eq 'UE_5.9' } | Select-Object -ExpandProperty InstallLocation" 2^>nul`) do call :try "%%P"
call :try "%USERPROFILE%\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\Program Files\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\UE_5.9"
if defined FP_FOUND goto :haveengine

echo Unreal Engine 5.9 was not found automatically.
echo.
echo Unreal versions the Epic Launcher has finished installing:
powershell -NoProfile -Command "((Get-Content -Raw ($env:ProgramData + '\Epic\UnrealEngineLauncher\LauncherInstalled.dat') -ErrorAction SilentlyContinue) | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -like 'UE_*' } | ForEach-Object { '  ' + $_.AppName + '  ' + $_.InstallLocation }" 2>nul
echo   (end of list)
echo.
echo If it is installed, paste its folder here. It is the one that contains a folder called Engine.
set "FP_ANSWER="
set /p "FP_ANSWER=Folder, or just press Enter to stop: "
if not defined FP_ANSWER goto :noengine
set "FP_ANSWER=%FP_ANSWER:"=%"
call :try "%FP_ANSWER%"
if not defined FP_FOUND goto :noengine

:haveengine
set "UE_ROOT=%FP_FOUND%"
echo Using Unreal in %UE_ROOT%
if not defined FP_SHARE goto :build

rem GitHub's own uploader does the last step. Without it, a browser page opens for you to drop the zip on.
call :findgh
if defined FP_GH goto :login
echo.
echo Installing GitHub's own uploader, GitHub CLI. This only happens once.
winget install --id GitHub.cli --exact --source winget
call :findgh
if not defined FP_GH goto :nogh
:login
"%FP_GH%" auth status --hostname github.com >nul 2>nul
if not errorlevel 1 goto :build
echo.
echo Sign in to GitHub in the browser window that opens. This only happens once.
"%FP_GH%" auth login --hostname github.com --git-protocol https --web
if not errorlevel 1 goto :build
set "FP_GH="
:nogh
echo The game will be built and zipped, and then your browser will open for you to upload it.

:build
if defined FP_SHARE if defined FP_GH echo That is everything it needs from you. The rest takes a while, and then your friends can download it.
echo.

rem Files compiled at the same time. Each takes over 1 GB, and one for every core is more than Windows has to give.
set "FP_ATONCE=8"
echo [1/6] Compiling the game code
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" FifthPointEditor Win64 Development -Project="%FP_PROJECT%" -WaitMutex -MaxParallelActions=%FP_ATONCE%
if errorlevel 1 goto :failed

echo [2/6] Making the materials
rem Materials made by an older version of the script are thrown away and made again.
set "FP_RECIPE=%FP_GAME%\Content\Materials\MadeBy.txt"
fc /b "%FP_GAME%\Tools\make_material.py" "%FP_RECIPE%" >nul 2>nul
if errorlevel 1 del /q "%FP_GAME%\Content\Materials\M_*.uasset" 2>nul
set "FP_ALL=M_Hull M_Half M_Holo M_Sky M_Far M_Shine M_Veil M_Glow"
set "FP_MISSING="
for %%M in (%FP_ALL%) do if not exist "%FP_GAME%\Content\Materials\%%M.uasset" set "FP_MISSING=1"
if not defined FP_MISSING goto :package
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%FP_PROJECT%" -run=pythonscript -script="%FP_GAME%\Tools\make_material.py" -unattended -nosplash
if not exist "%FP_GAME%\Content\Materials\M_Hull.uasset" goto :failed
for %%M in (%FP_ALL%) do if not exist "%FP_GAME%\Content\Materials\%%M.uasset" echo The %%M material could not be made. The game will run, but parts of it will look plain. Please send Claude the lines above.
copy /y "%FP_GAME%\Tools\make_material.py" "%FP_RECIPE%" >nul

:package
echo [3/6] Packaging, which takes a while the first time
call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%FP_PROJECT%" -noP4 -platform=Win64 -clientconfig=%FP_CONFIG% -build -cook -stage -pak -prereqs -archive -archivedirectory="%FP_GAME%\Builds" -utf8output -ubtargs="-MaxParallelActions=%FP_ATONCE%"
if errorlevel 1 goto :failed
if not exist "%FP_GAME%\Builds\Windows\FifthPoint.exe" goto :failed

echo [4/6] Copying the game to where Steam looks for it
set "FP_HOME_FOLDER=%USERPROFILE%\Games\Fifth Point"
if defined FIFTHPOINT_FOLDER set "FP_HOME_FOLDER=%FIFTHPOINT_FOLDER%"
rem Files of the last version are cleared out as well, so only copy over something that is this game.
if not exist "%FP_HOME_FOLDER%\" goto :copy
if exist "%FP_HOME_FOLDER%\FifthPoint.exe" goto :copy
echo %FP_HOME_FOLDER% has something else in it, so it was left alone.
goto :notcopied

:copy
robocopy "%FP_GAME%\Builds\Windows" "%FP_HOME_FOLDER%" /MIR /XD Saved /R:2 /W:2 /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (
	echo Some files could not be copied. If the game is running, close it and run this again.
	goto :notcopied
)
echo The game is here: %FP_HOME_FOLDER%\FifthPoint.exe
echo Point Steam at that file once. Every version after this one goes to the same place.
set "FP_SHOW=%FP_HOME_FOLDER%\FifthPoint.exe"
goto :zip

:notcopied
echo v%FP_VERSION% is built, and is here: %FP_GAME%\Builds\Windows\FifthPoint.exe
set "FP_SHOW=%FP_GAME%\Builds\Windows\FifthPoint.exe"

:zip
if not defined FP_SHARE goto :end
echo [5/6] Making the zip for friends, which takes a few minutes
set "FP_FOLDER=%FP_GAME%\Builds\Fifth Point"
robocopy "%FP_GAME%\Builds\Windows" "%FP_FOLDER%" /MIR /XF *.pdb Manifest_*.txt /XD Saved /R:2 /W:2 /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 goto :nozip
copy /y "%~dp0ForFriends.txt" "%FP_FOLDER%\Read me first.txt" >nul
if exist "%FP_ZIP%" del /q "%FP_ZIP%"
rem Windows' own tar, by its full name, because the one that comes with Git cannot make a zip.
"%SystemRoot%\System32\tar.exe" -a -c -f "%FP_ZIP%" -C "%FP_GAME%\Builds" "Fifth Point"
if errorlevel 1 goto :nozip
if not exist "%FP_ZIP%" goto :nozip
rmdir /s /q "%FP_FOLDER%"
powershell -NoProfile -Command "if ((Get-Item -LiteralPath $env:FP_ZIP).Length -ge 2GB) { exit 1 }"
if errorlevel 1 goto :toobig

echo [6/6] Uploading it to GitHub
if not defined FP_GH goto :browser
"%FP_GH%" release view "%FP_NAME%" --repo %FP_REPO% >nul 2>nul
if errorlevel 1 goto :new
rem This version is there already, so swap the file.
"%FP_GH%" release upload "%FP_NAME%" "%FP_ZIP%#%FP_TITLE%" --clobber --repo %FP_REPO%
if errorlevel 1 goto :browser
"%FP_GH%" release edit "%FP_NAME%" --repo %FP_REPO% --latest=false --notes-file "%FP_NOTES%" >nul
goto :shared
:new
"%FP_GH%" release create "%FP_NAME%" "%FP_ZIP%#%FP_TITLE%" --repo %FP_REPO% --target %FP_COMMIT% --latest=false --title "%FP_TITLE%" --notes-file "%FP_NOTES%"
if errorlevel 1 goto :browser

:shared
echo.
echo Your friends can download it now. This link is for this version:
echo   %FP_LINK%
start "" "%FP_LINK%"
goto :end

:browser
echo.
echo Your browser is opening a new release on GitHub, and a folder with the zip in it.
echo   1. Drag %FP_NAME%.zip onto the box that says "Attach binaries".
echo   2. Wait for it to finish, then press Publish release.
echo   3. Untick "Set as the latest release" before you publish. Then send your friends this link:
echo        %FP_LINK%
start "" explorer /select,"%FP_ZIP%"
start "" "https://github.com/%FP_REPO%/releases/new?tag=%FP_NAME%&target=%FP_COMMIT%&title=FifthPoint+for+Friends+v%FP_VERSION%&body=Download+%FP_NAME%.zip+below,+unzip+all+of+it,+and+open+FifthPoint.exe."

:end
echo.
echo Done, v%FP_VERSION%.
start "" explorer /select,"%FP_SHOW%"
pause
exit /b 0

:nozip
echo.
echo The game is built, but the zip for friends could not be made. Copy the lines above and send them to Claude.
pause
exit /b 1

:toobig
echo.
echo The zip is over 2 GB, which is more than GitHub takes. It can still be shared from Google Drive or OneDrive.
start "" explorer /select,"%FP_ZIP%"
pause
exit /b 1

:noengine
echo.
echo Stopped: no Unreal Engine 5.9 to build with.
pause
exit /b 1

:failed
echo.
echo The build failed. Copy the first line above that says "error" and send it to Claude.
pause
exit /b 1

:try
if defined FP_FOUND exit /b 0
if exist "%~1\Engine\Build\BatchFiles\RunUAT.bat" set "FP_FOUND=%~1"
exit /b 0

:findgh
set "FP_GH="
for %%G in (gh.exe) do if not "%%~$PATH:G"=="" set "FP_GH=%%~$PATH:G"
if defined FP_GH exit /b 0
if exist "%ProgramFiles%\GitHub CLI\gh.exe" set "FP_GH=%ProgramFiles%\GitHub CLI\gh.exe"
if defined FP_GH exit /b 0
if exist "%LOCALAPPDATA%\Programs\GitHub CLI\gh.exe" set "FP_GH=%LOCALAPPDATA%\Programs\GitHub CLI\gh.exe"
exit /b 0
