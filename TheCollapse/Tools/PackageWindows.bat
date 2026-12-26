@echo off
rem Does the lot: builds The Collapse in Unreal, puts it where Steam looks for it, zips it up for friends, and puts the zip on
rem GitHub for them to download. Anything it has to ask is asked at the start, so you can leave it to get on with it.
rem Usage: PackageWindows.bat [Shipping or Development] [local]
rem   local        builds the game and stops there: no zip, no upload
rem   Development  a build that writes logs. It is never uploaded
rem The finished game goes to Games\The Collapse in your user folder, the same place for every version. Set COLLAPSE_FOLDER to
rem have it somewhere else.
setlocal
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Shipping"
set "SHARE=1"
if /i "%~1"=="local" set "CONFIG=Shipping"
if /i "%~1"=="local" set "SHARE="
if /i "%~2"=="local" set "SHARE="
if /i not "%CONFIG%"=="Shipping" set "SHARE="
for %%I in ("%~dp0..") do set "GAME=%%~fI"
set "PROJECT=%GAME%\TheCollapse.uproject"
set "VERSION=unknown"
for /f "tokens=2 delims==" %%V in ('findstr /b "ProjectVersion=" "%GAME%\Config\DefaultGame.ini"') do set "VERSION=%%V"
title The Collapse v%VERSION%
echo The Collapse v%VERSION%
echo.
set "REPO=DamoVOTF1/Games"
set "NAME=TheCollapse-for-Friends-v%VERSION%"
set "TITLE=TheCollapse for Friends v%VERSION%"
set "ZIP=%GAME%\Builds\%NAME%.zip"
set "LINK=https://github.com/%REPO%/releases/latest"

rem Look for Unreal: UE_ROOT if you set it, the registry, the Epic Launcher's own list, then the usual folders.
set "FOUND="
if defined UE_ROOT call :try "%UE_ROOT%"
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul') do call :try "%%B"
for /f "usebackq delims=" %%P in (`powershell -NoProfile -Command "((Get-Content -Raw ($env:ProgramData + '\Epic\UnrealEngineLauncher\LauncherInstalled.dat') -ErrorAction SilentlyContinue) | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -eq 'UE_5.9' } | Select-Object -ExpandProperty InstallLocation" 2^>nul`) do call :try "%%P"
call :try "%USERPROFILE%\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\Program Files\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\UE_5.9"
if defined FOUND goto :haveengine

echo Unreal Engine 5.9 was not found automatically.
echo.
echo Unreal versions the Epic Launcher has finished installing:
powershell -NoProfile -Command "((Get-Content -Raw ($env:ProgramData + '\Epic\UnrealEngineLauncher\LauncherInstalled.dat') -ErrorAction SilentlyContinue) | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -like 'UE_*' } | ForEach-Object { '  ' + $_.AppName + '  ' + $_.InstallLocation }" 2>nul
echo   (end of list)
echo.
echo If it is installed, paste its folder here. It is the one that contains a folder called Engine.
set "ANSWER="
set /p "ANSWER=Folder, or just press Enter to stop: "
if not defined ANSWER goto :noengine
set "ANSWER=%ANSWER:"=%"
call :try "%ANSWER%"
if not defined FOUND goto :noengine

:haveengine
set "UE_ROOT=%FOUND%"
echo Using Unreal in %UE_ROOT%
if not defined SHARE goto :build

rem GitHub's own uploader does the last step. Without it, a browser page opens for you to drop the zip on.
call :findgh
if defined GH goto :login
echo.
echo Installing GitHub's own uploader, GitHub CLI. This only happens once.
winget install --id GitHub.cli --exact --source winget
call :findgh
if not defined GH goto :nogh
:login
"%GH%" auth status --hostname github.com >nul 2>nul
if not errorlevel 1 goto :build
echo.
echo Sign in to GitHub in the browser window that opens. This only happens once.
"%GH%" auth login --hostname github.com --git-protocol https --web
if not errorlevel 1 goto :build
set "GH="
:nogh
echo The game will be built and zipped, and then your browser will open for you to upload it.

:build
if defined SHARE if defined GH echo That is everything it needs from you. The rest takes a while, and then your friends can download it.
echo.

echo [1/6] Compiling the game code
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" TheCollapseEditor Win64 Development -Project="%PROJECT%" -WaitMutex
if errorlevel 1 goto :failed

echo [2/6] Preparing the characters and the cave materials
rem Unreal's own animated bodies. They stay on this PC and are not part of the game's repository.
set "BODIES=%UE_ROOT%\Templates\TemplateResources\High\Characters\Content\Mannequins"
if not exist "%BODIES%\Meshes\SKM_Manny_Simple.uasset" (
	echo Unreal's template characters were not found, so simple shapes will be used instead.
	echo To get them, turn on "Templates and Feature Packs" for Unreal 5.9 in the Epic Launcher.
	goto :material
)
robocopy "%BODIES%" "%GAME%\Content\Characters\Mannequins" /E /XF ABP_* AO_* BS_* /XD "%BODIES%\Anims\Pistol" "%BODIES%\Anims\Rifle\AIM" "%BODIES%\Anims\Rifle\Jog" "%BODIES%\Anims\Rifle\Jump" "%BODIES%\Anims\Rifle\Walk" /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 goto :failed

:material
set "MISSING="
rem Materials made by an older version of the script are thrown away and made again.
set "RECIPE=%GAME%\Content\Materials\MadeBy.txt"
fc /b "%GAME%\Tools\make_material.py" "%RECIPE%" >nul 2>nul
if errorlevel 1 del /q "%GAME%\Content\Materials\M_*.uasset" 2>nul
for %%M in (M_Cave M_Model M_Tile M_Flow M_Haze) do if not exist "%GAME%\Content\Materials\%%M.uasset" set "MISSING=1"
if not defined MISSING goto :package
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJECT%" -run=pythonscript -script="%GAME%\Tools\make_material.py" -unattended -nosplash
if not exist "%GAME%\Content\Materials\M_Cave.uasset" goto :failed
for %%M in (M_Model M_Tile M_Flow M_Haze) do if not exist "%GAME%\Content\Materials\%%M.uasset" echo The %%M material could not be made. The game will run, but parts of it will look plain. Please send me the lines above.
copy /y "%GAME%\Tools\make_material.py" "%RECIPE%" >nul

:package
echo [3/6] Packaging, which takes a while the first time
call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%PROJECT%" -noP4 -platform=Win64 -clientconfig=%CONFIG% -build -cook -stage -pak -prereqs -archive -archivedirectory="%GAME%\Builds" -utf8output
if errorlevel 1 goto :failed
if not exist "%GAME%\Builds\Windows\TheCollapse.exe" goto :failed

echo [4/6] Copying the game to where Steam looks for it
set "HOME_FOLDER=%USERPROFILE%\Games\The Collapse"
if defined COLLAPSE_FOLDER set "HOME_FOLDER=%COLLAPSE_FOLDER%"
rem Files of the last version are cleared out as well, so only copy over something that is this game.
if not exist "%HOME_FOLDER%\" goto :copy
if exist "%HOME_FOLDER%\TheCollapse.exe" goto :copy
echo %HOME_FOLDER% has something else in it, so it was left alone.
goto :notcopied

:copy
robocopy "%GAME%\Builds\Windows" "%HOME_FOLDER%" /MIR /XD Saved /R:2 /W:2 /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (
	echo Some files could not be copied. If the game is running, close it and run this again.
	goto :notcopied
)
echo The game is here: %HOME_FOLDER%\TheCollapse.exe
echo Point Steam at that file once. Every version after this one goes to the same place.
set "SHOW=%HOME_FOLDER%\TheCollapse.exe"
goto :zip

:notcopied
echo v%VERSION% is built, and is here: %GAME%\Builds\Windows\TheCollapse.exe
set "SHOW=%GAME%\Builds\Windows\TheCollapse.exe"

:zip
if not defined SHARE goto :end
echo [5/6] Making the zip for friends, which takes a few minutes
set "FOLDER=%GAME%\Builds\The Collapse"
robocopy "%GAME%\Builds\Windows" "%FOLDER%" /MIR /XF *.pdb Manifest_*.txt /XD Saved /R:2 /W:2 /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 goto :nozip
copy /y "%~dp0ForFriends.txt" "%FOLDER%\Read me first.txt" >nul
if exist "%ZIP%" del /q "%ZIP%"
rem Windows' own tar, by its full name, because the one that comes with Git cannot make a zip.
"%SystemRoot%\System32\tar.exe" -a -c -f "%ZIP%" -C "%GAME%\Builds" "The Collapse"
if errorlevel 1 goto :nozip
if not exist "%ZIP%" goto :nozip
rmdir /s /q "%FOLDER%"
powershell -NoProfile -Command "if ((Get-Item -LiteralPath $env:ZIP).Length -ge 2GB) { exit 1 }"
if errorlevel 1 goto :toobig

echo [6/6] Uploading it to GitHub
if not defined GH goto :browser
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
echo Your friends can download it now. This link always leads to the latest version:
echo   %LINK%
start "" "%LINK%"
goto :end

:browser
echo.
echo Your browser is opening a new release on GitHub, and a folder with the zip in it.
echo   1. Drag %NAME%.zip onto the box that says "Attach binaries".
echo   2. Wait for it to finish, then press Publish release.
echo   3. Send your friends this link. It always leads to the latest version:
echo        %LINK%
start "" explorer /select,"%ZIP%"
start "" "https://github.com/%REPO%/releases/new?tag=%NAME%&target=main&title=TheCollapse+for+Friends+v%VERSION%&body=Download+%NAME%.zip+below,+unzip+all+of+it,+and+open+TheCollapse.exe."

:end
echo.
echo Done, v%VERSION%.
start "" explorer /select,"%SHOW%"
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
start "" explorer /select,"%ZIP%"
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
if defined FOUND exit /b 0
if exist "%~1\Engine\Build\BatchFiles\RunUAT.bat" set "FOUND=%~1"
exit /b 0

:findgh
set "GH="
for %%G in (gh.exe) do if not "%%~$PATH:G"=="" set "GH=%%~$PATH:G"
if defined GH exit /b 0
if exist "%ProgramFiles%\GitHub CLI\gh.exe" set "GH=%ProgramFiles%\GitHub CLI\gh.exe"
if defined GH exit /b 0
if exist "%LOCALAPPDATA%\Programs\GitHub CLI\gh.exe" set "GH=%LOCALAPPDATA%\Programs\GitHub CLI\gh.exe"
exit /b 0
