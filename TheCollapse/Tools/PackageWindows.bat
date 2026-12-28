@echo off
rem Does the lot: builds The Collapse in Unreal, puts it where Steam looks for it, zips it up for friends, and puts the zip on
rem GitHub for them to download, as a release of its own for each version. Anything it has to ask is asked at the start, so you can leave it to get on with it.
rem Usage: PackageWindows.bat [Shipping or Development] [local]
rem   local        builds the game and stops there: no zip, no upload
rem   Development  a build that writes logs. It is never uploaded
rem The finished game goes to Games\The Collapse in your user folder, the same place for every version. Set COLLAPSE_FOLDER to
rem have it somewhere else.
rem Everything set in here starts with TC_, because Unreal and Visual Studio get to see it too, and they read some names as orders
rem to them. LINK is one.
setlocal
set "TC_CONFIG=%~1"
if "%TC_CONFIG%"=="" set "TC_CONFIG=Shipping"
set "TC_SHARE=1"
if /i "%~1"=="local" set "TC_CONFIG=Shipping"
if /i "%~1"=="local" set "TC_SHARE="
if /i "%~2"=="local" set "TC_SHARE="
if /i not "%TC_CONFIG%"=="Shipping" set "TC_SHARE="
for %%I in ("%~dp0..") do set "TC_GAME=%%~fI"
set "TC_PROJECT=%TC_GAME%\TheCollapse.uproject"
set "TC_VERSION=unknown"
for /f "tokens=2 delims==" %%V in ('findstr /b "ProjectVersion=" "%TC_GAME%\Config\DefaultGame.ini"') do set "TC_VERSION=%%V"
title The Collapse v%TC_VERSION%
echo The Collapse v%TC_VERSION%
echo.
set "TC_REPO=DamoVOTF1/Games"
set "TC_NAME=TheCollapse-for-Friends-v%TC_VERSION%"
set "TC_TITLE=TheCollapse for Friends v%TC_VERSION%"
set "TC_ZIP=%TC_GAME%\Builds\%TC_NAME%.zip"
set "TC_LINK=https://github.com/%TC_REPO%/releases/latest"
rem What is new in this version, and which commit it is. Both are written when the version is published.
set "TC_NOTES=%~dp0ReleaseNotes.md"
if not exist "%TC_NOTES%" set "TC_NOTES=%~dp0ForFriends.txt"
set "TC_COMMIT="
if exist "%~dp0Commit.txt" set /p TC_COMMIT=<"%~dp0Commit.txt"
if not defined TC_COMMIT set "TC_COMMIT=main"

rem Look for Unreal: UE_ROOT if you set it, the registry, the Epic Launcher's own list, then the usual folders.
set "TC_FOUND="
if defined UE_ROOT call :try "%UE_ROOT%"
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul') do call :try "%%B"
for /f "usebackq delims=" %%P in (`powershell -NoProfile -Command "((Get-Content -Raw ($env:ProgramData + '\Epic\UnrealEngineLauncher\LauncherInstalled.dat') -ErrorAction SilentlyContinue) | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -eq 'UE_5.9' } | Select-Object -ExpandProperty InstallLocation" 2^>nul`) do call :try "%%P"
call :try "%USERPROFILE%\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\Program Files\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\UE_5.9"
if defined TC_FOUND goto :haveengine

echo Unreal Engine 5.9 was not found automatically.
echo.
echo Unreal versions the Epic Launcher has finished installing:
powershell -NoProfile -Command "((Get-Content -Raw ($env:ProgramData + '\Epic\UnrealEngineLauncher\LauncherInstalled.dat') -ErrorAction SilentlyContinue) | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -like 'UE_*' } | ForEach-Object { '  ' + $_.AppName + '  ' + $_.InstallLocation }" 2>nul
echo   (end of list)
echo.
echo If it is installed, paste its folder here. It is the one that contains a folder called Engine.
set "TC_ANSWER="
set /p "TC_ANSWER=Folder, or just press Enter to stop: "
if not defined TC_ANSWER goto :noengine
set "TC_ANSWER=%TC_ANSWER:"=%"
call :try "%TC_ANSWER%"
if not defined TC_FOUND goto :noengine

:haveengine
set "UE_ROOT=%TC_FOUND%"
echo Using Unreal in %UE_ROOT%
if not defined TC_SHARE goto :build

rem GitHub's own uploader does the last step. Without it, a browser page opens for you to drop the zip on.
call :findgh
if defined TC_GH goto :login
echo.
echo Installing GitHub's own uploader, GitHub CLI. This only happens once.
winget install --id GitHub.cli --exact --source winget
call :findgh
if not defined TC_GH goto :nogh
:login
"%TC_GH%" auth status --hostname github.com >nul 2>nul
if not errorlevel 1 goto :build
echo.
echo Sign in to GitHub in the browser window that opens. This only happens once.
"%TC_GH%" auth login --hostname github.com --git-protocol https --web
if not errorlevel 1 goto :build
set "TC_GH="
:nogh
echo The game will be built and zipped, and then your browser will open for you to upload it.

:build
if defined TC_SHARE if defined TC_GH echo That is everything it needs from you. The rest takes a while, and then your friends can download it.
echo.

rem Files compiled at the same time. Each takes over 1 GB, and one for every core is more than Windows has to give.
set "TC_ATONCE=8"
echo [1/6] Compiling the game code
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" TheCollapseEditor Win64 Development -Project="%TC_PROJECT%" -WaitMutex -MaxParallelActions=%TC_ATONCE%
if errorlevel 1 goto :failed

echo [2/6] Preparing the characters and the cave materials
rem Unreal's own animated bodies. They stay on this PC and are not part of the game's repository.
set "TC_BODIES=%UE_ROOT%\Templates\TemplateResources\High\Characters\Content\Mannequins"
if not exist "%TC_BODIES%\Meshes\SKM_Manny_Simple.uasset" (
	echo Unreal's template characters were not found, so simple shapes will be used instead.
	echo To get them, turn on "Templates and Feature Packs" for Unreal 5.9 in the Epic Launcher.
	goto :material
)
robocopy "%TC_BODIES%" "%TC_GAME%\Content\Characters\Mannequins" /E /XF ABP_* AO_* BS_* /XD "%TC_BODIES%\Anims\Pistol" "%TC_BODIES%\Anims\Rifle\AIM" "%TC_BODIES%\Anims\Rifle\Jog" "%TC_BODIES%\Anims\Rifle\Jump" "%TC_BODIES%\Anims\Rifle\Walk" /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 goto :failed

:material
set "TC_MISSING="
rem Materials made by an older version of the script are thrown away and made again.
set "TC_RECIPE=%TC_GAME%\Content\Materials\MadeBy.txt"
fc /b "%TC_GAME%\Tools\make_material.py" "%TC_RECIPE%" >nul 2>nul
if errorlevel 1 del /q "%TC_GAME%\Content\Materials\M_*.uasset" 2>nul
for %%M in (M_Cave M_Model M_Tile M_Flow M_Haze M_Fx) do if not exist "%TC_GAME%\Content\Materials\%%M.uasset" set "TC_MISSING=1"
if not defined TC_MISSING goto :package
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%TC_PROJECT%" -run=pythonscript -script="%TC_GAME%\Tools\make_material.py" -unattended -nosplash
if not exist "%TC_GAME%\Content\Materials\M_Cave.uasset" goto :failed
for %%M in (M_Model M_Tile M_Flow M_Haze M_Fx) do if not exist "%TC_GAME%\Content\Materials\%%M.uasset" echo The %%M material could not be made. The game will run, but parts of it will look plain. Please send me the lines above.
copy /y "%TC_GAME%\Tools\make_material.py" "%TC_RECIPE%" >nul

:package
echo [3/6] Packaging, which takes a while the first time
call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%TC_PROJECT%" -noP4 -platform=Win64 -clientconfig=%TC_CONFIG% -build -cook -stage -pak -prereqs -archive -archivedirectory="%TC_GAME%\Builds" -utf8output -ubtargs="-MaxParallelActions=%TC_ATONCE%"
if errorlevel 1 goto :failed
if not exist "%TC_GAME%\Builds\Windows\TheCollapse.exe" goto :failed

echo [4/6] Copying the game to where Steam looks for it
set "TC_HOME_FOLDER=%USERPROFILE%\Games\The Collapse"
if defined COLLAPSE_FOLDER set "TC_HOME_FOLDER=%COLLAPSE_FOLDER%"
rem Files of the last version are cleared out as well, so only copy over something that is this game.
if not exist "%TC_HOME_FOLDER%\" goto :copy
if exist "%TC_HOME_FOLDER%\TheCollapse.exe" goto :copy
echo %TC_HOME_FOLDER% has something else in it, so it was left alone.
goto :notcopied

:copy
robocopy "%TC_GAME%\Builds\Windows" "%TC_HOME_FOLDER%" /MIR /XD Saved /R:2 /W:2 /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (
	echo Some files could not be copied. If the game is running, close it and run this again.
	goto :notcopied
)
echo The game is here: %TC_HOME_FOLDER%\TheCollapse.exe
echo Point Steam at that file once. Every version after this one goes to the same place.
set "TC_SHOW=%TC_HOME_FOLDER%\TheCollapse.exe"
goto :zip

:notcopied
echo v%TC_VERSION% is built, and is here: %TC_GAME%\Builds\Windows\TheCollapse.exe
set "TC_SHOW=%TC_GAME%\Builds\Windows\TheCollapse.exe"

:zip
if not defined TC_SHARE goto :end
echo [5/6] Making the zip for friends, which takes a few minutes
set "TC_FOLDER=%TC_GAME%\Builds\The Collapse"
robocopy "%TC_GAME%\Builds\Windows" "%TC_FOLDER%" /MIR /XF *.pdb Manifest_*.txt /XD Saved /R:2 /W:2 /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 goto :nozip
copy /y "%~dp0ForFriends.txt" "%TC_FOLDER%\Read me first.txt" >nul
if exist "%TC_ZIP%" del /q "%TC_ZIP%"
rem Windows' own tar, by its full name, because the one that comes with Git cannot make a zip.
"%SystemRoot%\System32\tar.exe" -a -c -f "%TC_ZIP%" -C "%TC_GAME%\Builds" "The Collapse"
if errorlevel 1 goto :nozip
if not exist "%TC_ZIP%" goto :nozip
rmdir /s /q "%TC_FOLDER%"
powershell -NoProfile -Command "if ((Get-Item -LiteralPath $env:TC_ZIP).Length -ge 2GB) { exit 1 }"
if errorlevel 1 goto :toobig

echo [6/6] Uploading it to GitHub
if not defined TC_GH goto :browser
"%TC_GH%" release view "%TC_NAME%" --repo %TC_REPO% >nul 2>nul
if errorlevel 1 goto :new
rem This version is there already, so swap the file.
"%TC_GH%" release upload "%TC_NAME%" "%TC_ZIP%#%TC_TITLE%" --clobber --repo %TC_REPO%
if errorlevel 1 goto :browser
"%TC_GH%" release edit "%TC_NAME%" --repo %TC_REPO% --latest --notes-file "%TC_NOTES%" >nul
goto :shared
:new
"%TC_GH%" release create "%TC_NAME%" "%TC_ZIP%#%TC_TITLE%" --repo %TC_REPO% --target %TC_COMMIT% --latest --title "%TC_TITLE%" --notes-file "%TC_NOTES%"
if errorlevel 1 goto :browser

:shared
echo.
echo Your friends can download it now. This link always leads to the latest version:
echo   %TC_LINK%
start "" "%TC_LINK%"
goto :end

:browser
echo.
echo Your browser is opening a new release on GitHub, and a folder with the zip in it.
echo   1. Drag %TC_NAME%.zip onto the box that says "Attach binaries".
echo   2. Wait for it to finish, then press Publish release.
echo   3. Send your friends this link. It always leads to the latest version:
echo        %TC_LINK%
start "" explorer /select,"%TC_ZIP%"
start "" "https://github.com/%TC_REPO%/releases/new?tag=%TC_NAME%&target=%TC_COMMIT%&title=TheCollapse+for+Friends+v%TC_VERSION%&body=Download+%TC_NAME%.zip+below,+unzip+all+of+it,+and+open+TheCollapse.exe."

:end
echo.
echo Done, v%TC_VERSION%.
start "" explorer /select,"%TC_SHOW%"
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
start "" explorer /select,"%TC_ZIP%"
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
if defined TC_FOUND exit /b 0
if exist "%~1\Engine\Build\BatchFiles\RunUAT.bat" set "TC_FOUND=%~1"
exit /b 0

:findgh
set "TC_GH="
for %%G in (gh.exe) do if not "%%~$PATH:G"=="" set "TC_GH=%%~$PATH:G"
if defined TC_GH exit /b 0
if exist "%ProgramFiles%\GitHub CLI\gh.exe" set "TC_GH=%ProgramFiles%\GitHub CLI\gh.exe"
if defined TC_GH exit /b 0
if exist "%LOCALAPPDATA%\Programs\GitHub CLI\gh.exe" set "TC_GH=%LOCALAPPDATA%\Programs\GitHub CLI\gh.exe"
exit /b 0
