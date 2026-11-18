@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0run.ps1" %*
if errorlevel 1 (
  echo.
  echo LLBP-X did not finish. Read the message above for the missing requirement or error.
) else (
  echo.
  echo LLBP-X finished successfully.
)
pause
