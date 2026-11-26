@echo off
rem 构建 demo-24（Windows）
cd /d "%~dp0"
pio run
if errorlevel 1 exit /b 1
