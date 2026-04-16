@echo off
setlocal

set "SCRIPT_DIR=%~dp0"
set "HWID=6F70361E-AD32-4D82-93A1-6F44F0B5B111"
set "DEVCON_PATH="
set "DEVCON_NAME=devcon.exe"

net session >nul 2>&1
if errorlevel 1 (
    echo Please run this script as Administrator.
    exit /b 1
)

set "DEVCON_PATH=%SCRIPT_DIR%%DEVCON_NAME%"

if not exist "%DEVCON_PATH%" (
    echo %DEVCON_NAME% not found in current directory.
    exit /b 1
)

"%DEVCON_PATH%" remove "%HWID%"
exit /b %ERRORLEVEL%
