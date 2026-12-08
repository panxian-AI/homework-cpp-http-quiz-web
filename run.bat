@echo off
setlocal
cd /d "%~dp0"

if not exist "algo_quiz_server.exe" (
  echo algo_quiz_server.exe not found. Run build.bat first.
  exit /b 1
)

algo_quiz_server.exe %*
endlocal
