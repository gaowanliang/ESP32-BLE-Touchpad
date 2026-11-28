@echo off
where python >nul 2>&1
if errorlevel 1 (
  py -3 "%~dp0serve.py" --open
) else (
  python "%~dp0serve.py" --open
)
if errorlevel 1 pause
