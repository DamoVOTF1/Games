@echo off
rem Builds The Collapse into Builds\Windows\TheCollapse.exe.
rem Usage: PackageWindows.bat [Shipping or Development]
rem The finished game is then copied to Games\The Collapse in your user folder, the same place for every version, so
rem that Steam always finds the latest. Set COLLAPSE_FOLDER to have it somewhere else.
setlocal
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Shipping"
for %%I in ("%~dp0..") do set "GAME=%%~fI"
set "PROJECT=%GAME%\TheCollapse.uproject"
set "VERSION=unknown"
for /f "tokens=2 delims==" %%V in ('findstr /b "ProjectVersion=" "%GAME%\Config\DefaultGame.ini"') do set "VERSION=%%V"
title The Collapse v%VERSION%
echo The Collapse v%VERSION%
echo.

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

echo [1/4] Compiling the game code
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" TheCollapseEditor Win64 Development -Project="%PROJECT%" -WaitMutex
if errorlevel 1 goto :failed

echo [2/4] Preparing the characters and the cave materials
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
echo [3/4] Packaging, which takes a while the first time
if exist "%GAME%\Builds\Built.txt" del /q "%GAME%\Builds\Built.txt"
call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%PROJECT%" -noP4 -platform=Win64 -clientconfig=%CONFIG% -build -cook -stage -pak -prereqs -archive -archivedirectory="%GAME%\Builds" -utf8output
if errorlevel 1 goto :failed
if not exist "%GAME%\Builds\Windows\TheCollapse.exe" goto :failed
rem So that ShareWithFriends.bat knows what this is.
>"%GAME%\Builds\Built.txt" echo %VERSION% %CONFIG%

echo [4/4] Copying the game to where Steam looks for it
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
echo.
echo Done, v%VERSION%: %HOME_FOLDER%\TheCollapse.exe
echo Point Steam at that file once. Every version after this one goes to the same place.
if defined COLLAPSE_SHARING exit /b 0
echo To give it to a friend, run Tools\ShareWithFriends.bat.
start "" explorer /select,"%HOME_FOLDER%\TheCollapse.exe"
pause
exit /b 0

:notcopied
echo.
echo v%VERSION% is built, and is here: %GAME%\Builds\Windows\TheCollapse.exe
if defined COLLAPSE_SHARING exit /b 0
start "" explorer /select,"%GAME%\Builds\Windows\TheCollapse.exe"
pause
exit /b 0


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
