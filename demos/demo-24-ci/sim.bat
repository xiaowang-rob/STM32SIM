@echo off
rem 编译 + Wokwi 仿真 + 串口冒烟断言（Windows）
cd /d "%~dp0"
if "%WOKWI_CLI_TOKEN%"=="" (
  echo Set WOKWI_CLI_TOKEN first: https://wokwi.com/dashboard/ci
  exit /b 1
)
pio run
if errorlevel 1 exit /b 1
wokwi-cli . --timeout 20000 --serial-log-file serial.log --expect-text "Hello"
if errorlevel 1 exit /b 1
