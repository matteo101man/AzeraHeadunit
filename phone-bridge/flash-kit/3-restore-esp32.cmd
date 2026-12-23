@echo off
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0esp32.ps1" restore
pause
