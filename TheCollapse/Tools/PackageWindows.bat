@echo off
rem Builds The Collapse into Builds\Windows\TheCollapse.exe.
rem Usage: PackageWindows.bat [Shipping or Development]
setlocal
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Shipping"
for %%I in ("%~dp0..") do set "GAME=%%~fI"
set "PROJECT=%GAME%\TheCollapse.uproject"

rem Set UE_ROOT yourself if Unreal was not installed by the Epic launcher.
if not defined UE_ROOT for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.8" /v InstalledDirectory 2^>nul') do set "UE_ROOT=%%B"
if not defined UE_ROOT set "UE_ROOT=C:\Program Files\Epic Games\UE_5.8"
if not exist "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" goto :noengine

echo [1/3] Compiling the game code
call "%UE_ROOT%\Engine\Build\BatchFiles\Build.bat" TheCollapseEditor Win64 Development -Project="%PROJECT%" -WaitMutex
if errorlevel 1 goto :failed

echo [2/3] Creating the block material
if exist "%GAME%\Content\Materials\M_Block.uasset" goto :package
"%UE_ROOT%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJECT%" -run=pythonscript -script="%GAME%\Tools\make_material.py" -unattended -nosplash
if not exist "%GAME%\Content\Materials\M_Block.uasset" goto :failed

:package
echo [3/3] Packaging, which takes a while the first time
call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%PROJECT%" -noP4 -platform=Win64 -clientconfig=%CONFIG% -build -cook -stage -pak -prereqs -archive -archivedirectory="%GAME%\Builds" -utf8output
if errorlevel 1 goto :failed
if not exist "%GAME%\Builds\Windows\TheCollapse.exe" goto :failed

echo.
echo Done: %GAME%\Builds\Windows\TheCollapse.exe
start "" explorer /select,"%GAME%\Builds\Windows\TheCollapse.exe"
pause
exit /b 0

:noengine
echo Unreal Engine 5.8 was not found. Install it, or set UE_ROOT to its folder.
pause
exit /b 1

:failed
echo.
echo The build failed. Copy the first line above that says "error" and send it to Claude.
pause
exit /b 1
