@echo off
REM Usage: run_ra6e2.bat         (this PC only)      run_ra6e2.bat lan   (reachable by the hardware on the same Wi-Fi)
cd /d "%~dp0backend"
set NDM_ENV_FILE=.env.ra6e2
set HOST=127.0.0.1
if /i "%1"=="lan" set HOST=0.0.0.0
uvicorn app.main:app --host %HOST% --port 8001 --no-server-header
