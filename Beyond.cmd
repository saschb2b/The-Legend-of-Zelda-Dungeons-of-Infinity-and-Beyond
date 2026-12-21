@echo off
python "%~dp0portable.py" play %*
if errorlevel 1 (
  if not defined RECOMPLAUNCHER pause
  exit /b 1
)
