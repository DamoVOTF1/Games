@echo off
rem Builds the game from the FullCircuit folder beside this file. Double-click it.
setlocal
set "FC_HERE=%~dp0"
call "%FC_HERE%FullCircuit\Tools\PackageWindows.bat" %*
set "FC_RESULT=%ERRORLEVEL%"
rem What Unreal said, kept here for whoever has to find out what went wrong.
robocopy "%LOCALAPPDATA%\UnrealBuildTool" "%FC_HERE%Logs\Compile" Log.txt /R:1 /W:1 /NFL /NDL /NJH /NJS /NP >nul
robocopy "%APPDATA%\Unreal Engine\AutomationTool\Logs" "%FC_HERE%Logs\Package" Log.txt /S /MAXAGE:1 /R:1 /W:1 /NFL /NDL /NJH /NJS /NP >nul
exit /b %FC_RESULT%
