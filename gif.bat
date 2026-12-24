@echo off
chcp 65001 >nul
cd /d "%~dp0"
if not exist "frames\1_wire\frame_0000.ppm" (
    echo Rendering missing frames...
    lab2.exe
    if errorlevel 1 goto failed
)
py make_gif.py
if errorlevel 1 goto failed
echo GIF files are ready.
echo Press any key to continue . . .
pause >nul
exit /b 0
:failed
echo GIF creation failed. Check the output above.
echo Press any key to continue . . .
pause >nul
exit /b 1
