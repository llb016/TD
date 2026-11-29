@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0launch-contract.ps1" -Mode real
if errorlevel 1 pause
