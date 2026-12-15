@echo off
cd /d "%~dp0backend"
set NDM_ENV_FILE=none
pytest -q
