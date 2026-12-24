@echo off
chcp 65001 >nul
cd /d "%~dp0"
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -static lab2.cpp -o lab2.exe
if not errorlevel 1 echo OK
echo Press any key to continue . . .
pause >nul
