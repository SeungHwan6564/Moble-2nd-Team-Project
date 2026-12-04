@echo off
cd /d "%~dp0"
if not exist ".venv\Scripts\python.exe" (
    echo Create a Python environment and install requirements.txt. See README.md.
    pause
    exit /b 1
)
".venv\Scripts\python.exe" -X utf8 run.py
pause
