@echo off
setlocal

set "SCRIPT_DIR=%~dp0"
set "HWID=6F70361E-AD32-4D82-93A1-6F44F0B5B111"
set "DEVCON_PATH="
set "DEVCON_NAME=devcon.exe"
set "INF_PATH="

set "DEVCON_PATH=%SCRIPT_DIR%%DEVCON_NAME%"

if exist "%SCRIPT_DIR%uniremotelitemirror.inf" set "INF_PATH=%SCRIPT_DIR%uniremotelitemirror.inf"

net session >nul 2>&1
if errorlevel 1 (
    echo Please run this script as Administrator.
    exit /b 1
)

if not exist "%DEVCON_PATH%" (
    echo %DEVCON_NAME% not found in current directory.
    exit /b 1
)

if not defined INF_PATH (
    echo Driver INF not found.
    exit /b 1
)

"%DEVCON_PATH%" install "%INF_PATH%" "%HWID%"
exit /b %ERRORLEVEL%
