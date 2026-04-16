@echo off
setlocal
set "SCRIPT_DIR=%~dp0"
set "DDKROOT=C:\WinDDK\7600.16385.1"

if not exist "%DDKROOT%\bin\setenv.bat" (
    echo setenv.bat not found: %DDKROOT%\bin\setenv.bat
    exit /b 1
)

call %DDKROOT%\bin\setenv.bat %DDKROOT% fre x64 WIN7 no_oacr
if errorlevel 1 exit /b %ERRORLEVEL%

cd /d "%SCRIPT_DIR%"
build %*
exit /b %ERRORLEVEL%
