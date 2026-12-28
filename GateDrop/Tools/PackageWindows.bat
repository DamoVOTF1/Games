@echo off
rem Builds Gate Drop in Unreal and puts it in Games\Gate Drop in your user folder, the same place for every version.
rem Usage: PackageWindows.bat [share] [Development]
rem   share        also zips it for friends and puts the zip on GitHub, as a release of its own for each version. Anything it has to
rem                ask is asked at the start, so you can leave it to get on with it
rem   Development  a build that writes logs. It is never uploaded
rem Set GATEDROP_FOLDER to have the game somewhere else.
rem Everything set in here starts with GD_, because Unreal and Visual Studio get to see it too, and they read some names as orders
rem to them. LINK is one.
setlocal
set "GD_CONFIG=Shipping"
set "GD_SHARE="
for %%A in (%*) do if /i "%%A"=="share" set "GD_SHARE=1"
for %%A in (%*) do if /i "%%A"=="Development" set "GD_CONFIG=Development"
if /i not "%GD_CONFIG%"=="Shipping" set "GD_SHARE="
for %%I in ("%~dp0..") do set "GD_GAME=%%~fI"
set "GD_PROJECT=%GD_GAME%\GateDrop.uproject"
set "GD_VERSION=unknown"
for /f "tokens=2 delims==" %%V in ('findstr /b "ProjectVersion=" "%GD_GAME%\Config\DefaultGame.ini"') do set "GD_VERSION=%%V"
title Gate Drop v%GD_VERSION%
echo Gate Drop v%GD_VERSION%
echo.
set "GD_REPO=DamoVOTF1/Games"
set "GD_NAME=GateDrop-for-Friends-v%GD_VERSION%"
set "GD_TITLE=GateDrop for Friends v%GD_VERSION%"
set "GD_ZIP=%GD_GAME%\Builds\%GD_NAME%.zip"
set "GD_LINK=https://github.com/%GD_REPO%/releases/tag/%GD_NAME%"
rem This must never be marked as the latest release: that link belongs to The Collapse.
rem What is new in this version, and which commit it is. Both are written when the version is published.
set "GD_NOTES=%~dp0ReleaseNotes.md"
if not exist "%GD_NOTES%" set "GD_NOTES=%~dp0ForFriends.txt"
set "GD_COMMIT="
if exist "%~dp0Commit.txt" set /p GD_COMMIT=<"%~dp0Commit.txt"
if not defined GD_COMMIT set "GD_COMMIT=main"

rem Look for Unreal: UE_ROOT if you set it, the registry, the Epic Launcher's own list, then the usual folders.
set "GD_FOUND="
if defined UE_ROOT call :try "%UE_ROOT%"
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul') do call :try "%%B"
for /f "usebackq delims=" %%P in (`powershell -NoProfile -Command "((Get-Content -Raw ($env:ProgramData + '\Epic\UnrealEngineLauncher\LauncherInstalled.dat') -ErrorAction SilentlyContinue) | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -eq 'UE_5.9' } | Select-Object -ExpandProperty InstallLocation" 2^>nul`) do call :try "%%P"
call :try "%USERPROFILE%\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\Program Files\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\UE_5.9"
if defined GD_FOUND goto :haveengine

echo Unreal Engine 5.9 was not found automatically.
echo.
echo Unreal versions the Epic Launcher has finished installing:
powershell -NoProfile -Command "((Get-Content -Raw ($env:ProgramData + '\Epic\UnrealEngineLauncher\LauncherInstalled.dat') -ErrorAction SilentlyContinue) | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -like 'UE_*' } | ForEach-Object { '  ' + $_.AppName + '  ' + $_.InstallLocation }" 2>nul
echo   (end of list)
echo.
echo If it is installed, paste its folder here. It is the one that contains a folder called Engine.
set "GD_ANSWER="
set /p "GD_ANSWER=Folder, or just press Enter to stop: "
if not defined GD_ANSWER goto :noengine
set "GD_ANSWER=%GD_ANSWER:"=%"
call :try "%GD_ANSWER%"
if not defined GD_FOUND goto :noengine

:haveengine
set "UE_ROOT=%GD_FOUND%"
echo Using Unreal in %UE_ROOT%
if not defined GD_SHARE goto :build

rem GitHub's own uploader does the last step. Without it, a browser page opens for you to drop the zip on.
call :findgh
if defined GD_GH goto :login
echo.
echo Installing GitHub's own uploader, GitHub CLI. This only happens once.
winget install --id GitHub.cli --exact --source winget
call :findgh
if not defined GD_GH goto :nogh
:login
"%GD_GH%" auth status --hostname github.com >nul 2>nul
if not errorlevel 1 goto :build
echo.
echo Sign in to GitHub in the browser window that opens. This only happens once.
"%GD_GH%" auth login --hostname github.com --git-protocol https --web
if not errorlevel 1 goto :build
set "GD_GH="
:nogh
echo The game will be built and zipped, and then your browser will open for you to upload it.

:build
if defined GD_SHARE if defined GD_GH echo That is everything it needs from you. The rest takes a while, and then your friends can download it.
echo.

rem Files compiled at the same time. Each takes over 1 GB, and one for every core is more than Windows has to give.
set "GD_ATONCE=8"
echo [1/6] Compiling the game code
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" GateDropEditor Win64 Development -Project="%GD_PROJECT%" -WaitMutex -MaxParallelActions=%GD_ATONCE%
if errorlevel 1 goto :failed

echo [2/6] Making the materials
rem Materials made by an older version of the script are thrown away and made again.
set "GD_RECIPE=%GD_GAME%\Content\Materials\MadeBy.txt"
fc /b "%GD_GAME%\Tools\make_material.py" "%GD_RECIPE%" >nul 2>nul
if errorlevel 1 del /q "%GD_GAME%\Content\Materials\M_*.uasset" 2>nul
set "GD_ALL=M_Kit M_Prop M_People M_Cloth M_Leaves M_Sign M_Number M_Ground M_Sea M_Lamp M_Dust M_Haze"
set "GD_MISSING="
for %%M in (%GD_ALL%) do if not exist "%GD_GAME%\Content\Materials\%%M.uasset" set "GD_MISSING=1"
if not defined GD_MISSING goto :package
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%GD_PROJECT%" -run=pythonscript -script="%GD_GAME%\Tools\make_material.py" -unattended -nosplash
if not exist "%GD_GAME%\Content\Materials\M_Ground.uasset" goto :failed
for %%M in (%GD_ALL%) do if not exist "%GD_GAME%\Content\Materials\%%M.uasset" echo The %%M material could not be made. The game will run, but parts of it will look plain. Please send Claude the lines above.
copy /y "%GD_GAME%\Tools\make_material.py" "%GD_RECIPE%" >nul

:package
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%GD_PROJECT%" -run=pythonscript -script="%GD_GAME%\Tools\make_material.py" -unattended -nosplash
if not exist "%GD_GAME%\Content\Materials\M_Cave.uasset" goto :failed
for %%M in (M_Model M_Tile M_Flow M_Haze) do if not exist "%GD_GAME%\Content\Materials\%%M.uasset" echo The %%M material could not be made. The game will run, but parts of it will look plain. Please send me the lines above.
copy /y "%GD_GAME%\Tools\make_material.py" "%GD_RECIPE%" >nul

:package
echo [3/6] Packaging, which takes a while the first time
call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%GD_PROJECT%" -noP4 -platform=Win64 -clientconfig=%GD_CONFIG% -build -cook -stage -pak -prereqs -archive -archivedirectory="%GD_GAME%\Builds" -utf8output -ubtargs="-MaxParallelActions=%GD_ATONCE%"
if errorlevel 1 goto :failed
if not exist "%GD_GAME%\Builds\Windows\GateDrop.exe" goto :failed

echo [4/6] Copying the game to where Steam looks for it
set "GD_HOME_FOLDER=%USERPROFILE%\Games\Gate Drop"
if defined GATEDROP_FOLDER set "GD_HOME_FOLDER=%GATEDROP_FOLDER%"
rem Files of the last version are cleared out as well, so only copy over something that is this game.
if not exist "%GD_HOME_FOLDER%\" goto :copy
if exist "%GD_HOME_FOLDER%\GateDrop.exe" goto :copy
echo %GD_HOME_FOLDER% has something else in it, so it was left alone.
goto :notcopied

:copy
robocopy "%GD_GAME%\Builds\Windows" "%GD_HOME_FOLDER%" /MIR /XD Saved /R:2 /W:2 /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (
	echo Some files could not be copied. If the game is running, close it and run this again.
	goto :notcopied
)
echo The game is here: %GD_HOME_FOLDER%\GateDrop.exe
echo Point Steam at that file once. Every version after this one goes to the same place.
set "GD_SHOW=%GD_HOME_FOLDER%\GateDrop.exe"
goto :zip

:notcopied
echo v%GD_VERSION% is built, and is here: %GD_GAME%\Builds\Windows\GateDrop.exe
set "GD_SHOW=%GD_GAME%\Builds\Windows\GateDrop.exe"

:zip
if not defined GD_SHARE goto :end
echo [5/6] Making the zip for friends, which takes a few minutes
set "GD_FOLDER=%GD_GAME%\Builds\Gate Drop"
robocopy "%GD_GAME%\Builds\Windows" "%GD_FOLDER%" /MIR /XF *.pdb Manifest_*.txt /XD Saved /R:2 /W:2 /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 goto :nozip
copy /y "%~dp0ForFriends.txt" "%GD_FOLDER%\Read me first.txt" >nul
if exist "%GD_ZIP%" del /q "%GD_ZIP%"
rem Windows' own tar, by its full name, because the one that comes with Git cannot make a zip.
"%SystemRoot%\System32\tar.exe" -a -c -f "%GD_ZIP%" -C "%GD_GAME%\Builds" "Gate Drop"
if errorlevel 1 goto :nozip
if not exist "%GD_ZIP%" goto :nozip
rmdir /s /q "%GD_FOLDER%"
powershell -NoProfile -Command "if ((Get-Item -LiteralPath $env:GD_ZIP).Length -ge 2GB) { exit 1 }"
if errorlevel 1 goto :toobig

echo [6/6] Uploading it to GitHub
if not defined GD_GH goto :browser
"%GD_GH%" release view "%GD_NAME%" --repo %GD_REPO% >nul 2>nul
if errorlevel 1 goto :new
rem This version is there already, so swap the file.
"%GD_GH%" release upload "%GD_NAME%" "%GD_ZIP%#%GD_TITLE%" --clobber --repo %GD_REPO%
if errorlevel 1 goto :browser
"%GD_GH%" release edit "%GD_NAME%" --repo %GD_REPO% --latest=false --notes-file "%GD_NOTES%" >nul
goto :shared
:new
"%GD_GH%" release create "%GD_NAME%" "%GD_ZIP%#%GD_TITLE%" --repo %GD_REPO% --target %GD_COMMIT% --latest=false --title "%GD_TITLE%" --notes-file "%GD_NOTES%"
if errorlevel 1 goto :browser

:shared
echo.
echo Your friends can download it now. This link is for this version:
echo   %GD_LINK%
start "" "%GD_LINK%"
goto :end

:browser
echo.
echo Your browser is opening a new release on GitHub, and a folder with the zip in it.
echo   1. Drag %GD_NAME%.zip onto the box that says "Attach binaries".
echo   2. Wait for it to finish, then press Publish release.
echo   3. Untick "Set as the latest release" before you publish. Then send your friends this link:
echo        %GD_LINK%
start "" explorer /select,"%GD_ZIP%"
start "" "https://github.com/%GD_REPO%/releases/new?tag=%GD_NAME%&target=%GD_COMMIT%&title=GateDrop+for+Friends+v%GD_VERSION%&body=Download+%GD_NAME%.zip+below,+unzip+all+of+it,+and+open+GateDrop.exe."

:end
echo.
echo Done, v%GD_VERSION%.
start "" explorer /select,"%GD_SHOW%"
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
start "" explorer /select,"%GD_ZIP%"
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
if defined GD_FOUND exit /b 0
if exist "%~1\Engine\Build\BatchFiles\RunUAT.bat" set "GD_FOUND=%~1"
exit /b 0

:findgh
set "GD_GH="
for %%G in (gh.exe) do if not "%%~$PATH:G"=="" set "GD_GH=%%~$PATH:G"
if defined GD_GH exit /b 0
if exist "%ProgramFiles%\GitHub CLI\gh.exe" set "GD_GH=%ProgramFiles%\GitHub CLI\gh.exe"
if defined GD_GH exit /b 0
if exist "%LOCALAPPDATA%\Programs\GitHub CLI\gh.exe" set "GD_GH=%LOCALAPPDATA%\Programs\GitHub CLI\gh.exe"
exit /b 0
