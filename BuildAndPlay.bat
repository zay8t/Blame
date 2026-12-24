@echo off
setlocal
rem Compiles the game and starts it. If Unreal is elsewhere, run:  BuildAndPlay.bat "D:\Epic\UE_5.8"
set "UE=%~1"
if "%UE%"=="" set "UE=C:\Program Files\Epic Games\UE_5.8"
if not exist "%UE%\Engine\Build\BatchFiles\Build.bat" (
  echo Unreal was not found at "%UE%".
  echo Run this again with its folder, for example: BuildAndPlay.bat "D:\Epic\UE_5.8"
  pause
  exit /b 1
)
call "%UE%\Engine\Build\BatchFiles\Build.bat" BlameEditor Win64 Development -Project="%~dp0Blame.uproject" -WaitMutex > "%~dp0build-log.txt" 2>&1
if errorlevel 1 (
  type "%~dp0build-log.txt"
  echo.
  echo The build failed. Send build-log.txt back so it can be fixed.
  pause
  exit /b 1
)
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Blame.uproject" -game -windowed -ResX=1600 -ResY=900
