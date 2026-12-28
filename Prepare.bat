@echo off
rem Finds Unreal, compiles the game, and imports the art once. The other scripts call this.
set "UE=%~1"
rem The Epic installer writes down where it put Unreal.
if "%UE%"=="" for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\EpicGames\Unreal Engine\5.8" /v InstalledDirectory 2^>nul ^| findstr /i InstalledDirectory') do set "UE=%%B"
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
  findstr /i /c:"must be installed in order to build" "%~dp0build-log.txt" >nul && echo The C++ compiler is missing. Install Visual Studio 2022 with "Game development with C++", then run this again.
  echo The build failed. Send build-log.txt back so it can be fixed.
  exit /b 1
)
if exist "%~dp0Content\City\made-15.txt" exit /b 0
echo Importing models, voices and materials. This runs once and takes a few minutes...
"%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%~dp0Blame.uproject" -run=pythonscript -script="%~dp0Tools\Unreal\make_materials.py" -unattended -nosplash > "%~dp0materials-log.txt" 2>&1
if not exist "%~dp0Content\City\made-15.txt" echo The import did not finish, so some models, voices or textures may be missing. Send materials-log.txt back.
exit /b 0
