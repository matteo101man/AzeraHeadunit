@echo off
cd /d "%~dp0"
python source\server.py --open
if errorlevel 1 (
  echo Workbench could not start. The error is shown above.
  pause
)
