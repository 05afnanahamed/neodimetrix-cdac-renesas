@echo off
REM One-time setup for BOTH instances. Run from an Anaconda Prompt with the "neodim" environment active:
REM   conda activate neodim
REM   cd /d <this folder>
REM   setup_all.bat
setlocal
cd /d "%~dp0backend" || goto :err
echo === 1/3 installing Python packages ===
pip install -r requirements.txt || goto :err
call :inst aries aries_v3
call :inst ra6e2 ra6e2
echo.
echo ============================================================
echo  DONE. Next: run_all.bat   (starts both servers and checks them)
echo  Tokens: backend\seed_tokens_aries_v3.txt  backend\seed_tokens_ra6e2.txt
echo  Staff login: admin@demo.local / ChangeMe!123
echo ============================================================
exit /b 0

:inst
echo.
echo === setting up instance %1 ===
set NDM_ENV_FILE=.env.%1
if exist neodim_%1.db (
  echo database neodim_%1.db already exists: keeping it ^(delete the file to start over^)
  alembic upgrade head || goto :err
  exit /b 0
)
alembic upgrade head || goto :err
python -m scripts.import_who --auto || goto :err
python -m scripts.seed || goto :err
exit /b 0

:err
echo.
echo *** Something failed. Scroll up for the first error and paste it to your assistant. ***
exit /b 1
