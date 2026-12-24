@echo off
setlocal
rem Makes a standalone Windows game in the Packaged folder. Takes a while the first time.
set "UE=%~1"
if "%UE%"=="" set "UE=C:\Program Files\Epic Games\UE_5.8"
if not exist "%UE%\Engine\Build\BatchFiles\RunUAT.bat" (
  echo Unreal was not found at "%UE%". Give its folder: MakeExe.bat "D:\Epic\UE_5.8"
  pause
  exit /b 1
)
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%~dp0Blame.uproject" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive -archivedirectory="%~dp0Packaged"
pause
