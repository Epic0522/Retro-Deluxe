@echo off
setlocal
cd /d "%~dp0"
set "PYTHONUTF8=1"
set "PY=py -3"
where py >nul 2>nul || set "PY=python"
%PY% -c "import sys; sys.exit(sys.version_info < (3,11))" >nul 2>nul
if errorlevel 1 (
  echo Please install Python 3.11 or newer and add it to PATH.
  if "%~1"=="" pause
  exit /b 1
)
%PY% tools\build_rd.py --prompt %*
set "RESULT=%ERRORLEVEL%"
if "%~1"=="" pause
exit /b %RESULT%
