@echo off
if not "%~1"=="" if not "%~1"=="--data-dir" goto native
if not "%~3"=="" goto native
where /q python || goto web
if exist "%~dp0.build\gmrunner\gmrunner.exe" goto native
where /q gmrunner || goto web
:native
python "%~dp0portable.py" play %*
if errorlevel 1 (
  if not defined RECOMPLAUNCHER pause
  exit /b 1
)
exit /b 0
:web
start "" "https://saschb2b.github.io/The-Legend-of-Zelda-Dungeons-of-Infinity-and-Beyond/play/?play"
