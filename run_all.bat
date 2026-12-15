@echo off
REM Starts the ARIES (8000) and RA6E2 (8001) servers in two windows, then runs the simulator checks on both.
REM Run from an Anaconda Prompt with the "neodim" environment active.
cd /d "%~dp0"
start "Neo Dimetrix ARIES :8000" /D "%~dp0backend" cmd /k "set NDM_ENV_FILE=.env.aries&& uvicorn app.main:app --port 8000 --no-server-header"
start "Neo Dimetrix RA6E2 :8001" /D "%~dp0backend" cmd /k "set NDM_ENV_FILE=.env.ra6e2&& uvicorn app.main:app --port 8001 --no-server-header"
python tools\demo_check.py
echo.
echo Open  http://127.0.0.1:8000  (ARIES)   and   http://127.0.0.1:8001  (RA6E2)
echo Login admin@demo.local / ChangeMe!123      Parent view: /parent
echo Close the two server windows to stop.
