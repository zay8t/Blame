@echo off
setlocal
rem Compiles the game and starts it. If Unreal is elsewhere, run:  BuildAndPlay.bat "D:\Epic\UE_5.8"
call "%~dp0Prepare.bat" %1
if errorlevel 1 (
  pause
  exit /b 1
)
start "" "%UE%\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Blame.uproject" -game -windowed -ResX=1600 -ResY=900
