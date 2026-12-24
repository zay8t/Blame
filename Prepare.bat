@echo off
rem Finds Unreal, compiles the game, and makes the materials once. The other scripts call this.
set "UE=%~1"
if "%UE%"=="" set "UE=C:\Program Files\Epic Games\UE_5.8"
if not exist "%UE%\Engine\Build\BatchFiles\Build.bat" (
  echo Unreal was not found at "%UE%".
  echo Run this again with its folder, for example: BuildAndPlay.bat "D:\Epic\UE_5.8"
  exit /b 1
)
echo Compiling. The first time takes several minutes...
call "%UE%\Engine\Build\BatchFiles\Build.bat" BlameEditor Win64 Development -Project="%~dp0Blame.uproject" -WaitMutex > "%~dp0build-log.txt" 2>&1
if errorlevel 1 (
  type "%~dp0build-log.txt"
  echo.
  echo The build failed. Send build-log.txt back so it can be fixed.
  exit /b 1
)
if exist "%~dp0Content\City\M_Cloth.uasset" exit /b 0
echo Making materials...
"%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Blame.uproject" -run=pythonscript -script="%~dp0Tools\Unreal\make_materials.py" -unattended -nosplash > "%~dp0materials-log.txt" 2>&1
if not exist "%~dp0Content\City\M_Cloth.uasset" echo Materials were not made, so the game will use flat colours. Send materials-log.txt back.
exit /b 0
