@echo off
chcp 65001 >nul
cd /d "%~dp0"
lab2.exe
if errorlevel 1 goto failed
py make_gif.py
if errorlevel 1 goto failed
echo Press any key to continue . . .
pause >nul
exit /b 0
:failed
echo GIF creation failed. Check the output above.
pause >nul
exit /b 1
