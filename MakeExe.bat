@echo off
setlocal
rem Makes a standalone Windows game in the Packaged folder. Takes a while the first time.
call "%~dp0Prepare.bat" %1
if errorlevel 1 (
  pause
  exit /b 1
)
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%~dp0Blame.uproject" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive -archivedirectory="%~dp0Packaged"
pause
