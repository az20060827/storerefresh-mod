@echo off
setlocal
cd /d "%~dp0"

rem Use an existing VS developer prompt if one is already active.
if not defined VCINSTALLDIR (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if not exist "%VSWHERE%" (
        echo [ERROR] vswhere.exe not found. Install Visual Studio 2019/2022 with the C++ workload.
        exit /b 1
    )
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
    if not defined VSDIR (
        echo [ERROR] No Visual Studio installation with C++ tools found.
        exit /b 1
    )
    call "%VSDIR%\VC\Auxiliary\Build\vcvars32.bat" >nul
)

if exist mod.dll del /q mod.dll
cl /nologo /LD /MT /O2 /EHsc /utf-8 storerefresh.cpp ^
   /link user32.lib kernel32.lib advapi32.lib gdi32.lib /OUT:mod.dll

if exist mod.dll (echo BUILD OK: mod.dll) else (echo BUILD FAILED & exit /b 1)
endlocal
