@echo off
REM Usage: run_aries.bat          (this PC only)      run_aries.bat lan   (reachable by the hardware on the same Wi-Fi)
cd /d "%~dp0backend"
set NDM_ENV_FILE=.env.aries
set HOST=127.0.0.1
if /i "%1"=="lan" set HOST=0.0.0.0
uvicorn app.main:app --host %HOST% --port 8000 --no-server-header
