@echo off
chcp 65001 >nul
set PYTHONDONTWRITEBYTECODE=1
cd /d "%~dp0"
python main.py --port COM6 --stream-url http://10.34.114.1:8080/stream --rotate 270 --auto-stream %*
pause
