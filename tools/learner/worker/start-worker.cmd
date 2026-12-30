@echo off
title RL worker v34 - leave this window open (create STOP file to quit)
cd /d "%~dp0"
if exist STOP del STOP
:loop
python rl_worker_v34.py
if exist STOP (
  echo Stopped by the STOP file.
  pause
  exit /b 0
)
echo The worker exited. Restarting in 30 seconds. Close this window to stop.
timeout /t 30 /nobreak >nul
goto loop
