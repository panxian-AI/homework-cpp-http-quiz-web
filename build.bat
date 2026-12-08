@echo off
setlocal
cd /d "%~dp0"

echo [1/3] Building C++ server...
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -finput-charset=UTF-8 -fexec-charset=UTF-8 -static server.cpp src\quiz.cpp src\questions.cpp -o algo_quiz_server.exe -lws2_32
if errorlevel 1 goto :failed

echo [2/3] Building C++ tests...
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -finput-charset=UTF-8 -fexec-charset=UTF-8 -static tests\quiz_tests.cpp src\quiz.cpp src\questions.cpp -o tests\quiz_tests.exe
if errorlevel 1 goto :failed

echo [3/3] Running C++ tests...
tests\quiz_tests.exe
if errorlevel 1 goto :failed

echo.
echo Build complete. Run run.bat to start the server.
exit /b 0

:failed
echo.
echo Build failed.
exit /b 1
