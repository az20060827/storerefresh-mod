@echo off
set "VCINSTALLDIR=D:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC"
call "D:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul
cd /d "%~dp0"
call build.bat
