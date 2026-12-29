@echo off
rem Builds Full Circuit in Unreal and puts it in Games\Full Circuit in your user folder, the same place for every version.
rem Usage: PackageWindows.bat [Development]
rem   Development  a build that writes logs, for finding out what went wrong
rem Set FULLCIRCUIT_FOLDER to have the game somewhere else, or UE_ROOT if Unreal 5.9 is somewhere unusual.
rem Everything set in here starts with FC_, because Unreal and Visual Studio see it too, and read some names as orders to them.
setlocal
set "FC_CONFIG=Shipping"
if /i "%~1"=="Development" set "FC_CONFIG=Development"
for %%I in ("%~dp0..") do set "FC_GAME=%%~fI"
set "FC_PROJECT=%FC_GAME%\FullCircuit.uproject"
set "FC_VERSION=unknown"
for /f "tokens=2 delims==" %%V in ('findstr /b "ProjectVersion=" "%FC_GAME%\Config\DefaultGame.ini"') do set "FC_VERSION=%%V"
title Full Circuit v%FC_VERSION%
echo Full Circuit v%FC_VERSION%
echo.

set "FC_FOUND="
if defined UE_ROOT call :try "%UE_ROOT%"
call :try "%USERPROFILE%\Epic Games\UE_5.9"
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.9" /v InstalledDirectory 2^>nul') do call :try "%%B"
for %%D in (C D E F G H) do call :try "%%D:\Program Files\Epic Games\UE_5.9"
for %%D in (C D E F G H) do call :try "%%D:\Epic Games\UE_5.9"
if defined FC_FOUND goto :build
echo Unreal Engine 5.9 was not found. Paste its folder here: the one with a folder called Engine in it.
set "FC_ANSWER="
set /p "FC_ANSWER=Folder, or just press Enter to stop: "
if not defined FC_ANSWER goto :noengine
set "FC_ANSWER=%FC_ANSWER:"=%"
call :try "%FC_ANSWER%"
if not defined FC_FOUND goto :noengine

:build
set "UE_ROOT=%FC_FOUND%"
echo Using Unreal in %UE_ROOT%
echo.
rem Files compiled at the same time. Each takes over 1 GB, and one for every core is more than Windows has to give.
set "FC_ATONCE=8"
echo [1/4] Compiling the game code
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" FullCircuitEditor Win64 Development -Project="%FC_PROJECT%" -WaitMutex -MaxParallelActions=%FC_ATONCE%
if errorlevel 1 goto :failed

echo [2/4] Making the materials
rem Materials made by an older version of the script are thrown away and made again.
set "FC_MADE=%FC_GAME%\Content\Materials"
if not exist "%FC_MADE%" mkdir "%FC_MADE%"
fc /b "%FC_GAME%\Tools\make_materials.py" "%FC_MADE%\MadeBy.txt" >nul 2>nul
if errorlevel 1 del /q "%FC_MADE%\M_*.uasset" 2>nul
set "FC_ALL=M_Car M_Prop M_Plant M_Ground M_Sea M_Stone M_Glow M_Smoke M_Flash M_Mark M_Ring"
set "FC_MISSING="
for %%M in (%FC_ALL%) do if not exist "%FC_MADE%\%%M.uasset" set "FC_MISSING=1"
if not defined FC_MISSING goto :package
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%FC_PROJECT%" -run=pythonscript -script="%FC_GAME%\Tools\make_materials.py" -unattended -nosplash
if not exist "%FC_MADE%\M_Ground.uasset" goto :failed
for %%M in (%FC_ALL%) do if not exist "%FC_MADE%\%%M.uasset" echo The %%M material could not be made. The game will run, but parts of it will look plain. Please send Claude the lines above.
copy /y "%FC_GAME%\Tools\make_materials.py" "%FC_MADE%\MadeBy.txt" >nul

:package
echo [3/4] Packaging, which takes a while the first time
call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%FC_PROJECT%" -noP4 -platform=Win64 -clientconfig=%FC_CONFIG% -build -cook -stage -pak -prereqs -archive -archivedirectory="%FC_GAME%\Builds" -utf8output -ubtargs="-MaxParallelActions=%FC_ATONCE%"
if errorlevel 1 goto :failed
if not exist "%FC_GAME%\Builds\Windows\FullCircuit.exe" goto :failed

echo [4/4] Copying the game to where you play it
set "FC_HOME=%USERPROFILE%\Games\Full Circuit"
if defined FULLCIRCUIT_FOLDER set "FC_HOME=%FULLCIRCUIT_FOLDER%"
rem Files of the last version are cleared out as well, so only copy over something that is this game.
if not exist "%FC_HOME%\" goto :copy
if exist "%FC_HOME%\FullCircuit.exe" goto :copy
echo %FC_HOME% has something else in it, so it was left alone.
goto :notcopied

:copy
robocopy "%FC_GAME%\Builds\Windows" "%FC_HOME%" /MIR /XD Saved /R:2 /W:2 /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (
	echo Some files could not be copied. If the game is running, close it and run this again.
	goto :notcopied
)
set "FC_SHOW=%FC_HOME%\FullCircuit.exe"

echo Making a copy to give to a friend
for %%I in ("%FC_HOME%") do set "FC_LEAF=%%~nxI"
for %%I in ("%FC_HOME%\..") do set "FC_ABOVE=%%~fI"
set "FC_ZIP=%FC_ABOVE%\%FC_LEAF% v%FC_VERSION% for friends.zip"
del /q "%FC_ABOVE%\%FC_LEAF% v* for friends.zip" 2>nul
"%SystemRoot%\System32\tar.exe" -a -c -f "%FC_ZIP%" --exclude "*.pdb" --exclude "Manifest_*.txt" -C "%FC_ABOVE%" "%FC_LEAF%"
if errorlevel 1 (
	echo That did not work, but the game itself is fine.
	del /q "%FC_ZIP%" 2>nul
	set "FC_ZIP="
)
goto :end

:notcopied
set "FC_SHOW=%FC_GAME%\Builds\Windows\FullCircuit.exe"

:end
echo.
echo Done. Full Circuit v%FC_VERSION% is here: %FC_SHOW%
if defined FC_ZIP echo To give to a friend: %FC_ZIP%
start "" explorer /select,"%FC_SHOW%"
if not defined FC_ZIP goto :finished
echo.
rem Friends can only race you with the same version, so this comes up every time.
choice /c YN /m "Put v%FC_VERSION% on GitHub for friends"
rem Only a yes is 1. No is 2, and anything that goes wrong is something else.
if %ERRORLEVEL% EQU 1 call "%~dp0ShareWindows.bat"
exit /b 0

:finished
pause
exit /b 0

:noengine
echo.
echo Stopped: there is no Unreal Engine 5.9 to build with.
pause
exit /b 1

:failed
echo.
echo The build failed. Copy the first line above that says "error" and send it to Claude.
pause
exit /b 1

:try
if defined FC_FOUND exit /b 0
if exist "%~1\Engine\Build\BatchFiles\RunUAT.bat" set "FC_FOUND=%~1"
exit /b 0
