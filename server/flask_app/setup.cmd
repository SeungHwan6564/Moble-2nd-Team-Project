@echo off
cd /d "%~dp0"
if not exist ".env" copy ".env.example" ".env" >nul
echo Configure API_BASE_URL in .env. No MySQL setup or credentials are needed for Flask.
echo Install requirements.txt, then run start.cmd. See README.md.
pause
