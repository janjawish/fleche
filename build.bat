@echo off
rem Compile fleche.exe. Demande les outils C++ de Visual Studio (Build Tools suffit).
setlocal
cd /d "%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS echo Outils C++ de Visual Studio introuvables. & exit /b 1
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
cl /nologo /std:c++17 /utf-8 /O1 /MT /W4 /EHsc fleche.cpp /link /MANIFEST:EMBED /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF
