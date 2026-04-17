@echo off
setlocal
set DDKROOT=C:\WinDDK\7600.16385.1
cmd /c "call %DDKROOT%\bin\setenv.bat %DDKROOT% chk x64 WIN7 no_oacr && cd /d %~dp0 && build"
endlocal
