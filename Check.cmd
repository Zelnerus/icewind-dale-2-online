@echo off
cd /d "%~dp0"
python -B check.py %*
pause
