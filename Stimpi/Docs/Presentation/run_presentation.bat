@echo off
rem Opens the presentation with the live demo. Needs Python 3.
rem The folder also works on a PC without the repository, once web\ has been filled by running this here.
setlocal EnableExtensions
cd /d "%~dp0"
set "SRC=%~dp0..\..\bin\Release-Web\wwwroot"

rem ---- Copy the latest Release web build next to the slides ----
if not exist "%SRC%\index.html" goto :nobuild
robocopy "%SRC%" "%~dp0web" /MIR /XF *.br *.gz /NJH /NJS /NDL /NFL /NP >nul
if errorlevel 8 echo Could not copy the web build from "%SRC%" & pause & exit /b 1
goto :serve

:nobuild
if exist "web\index.html" echo No Release web build found, using the existing copy in web\ & goto :serve
echo No web build found: the demo slide will show a picture.
echo To build it, run: Runtime-Web\build_web.bat Release

rem ---- Serve this folder and open the browser ----
:serve
set "PY="
py -3 --version >nul 2>&1 && set "PY=py -3"
if not defined PY python --version >nul 2>&1 && set "PY=python"
if not defined PY echo Python 3 not found. Install it from python.org & pause & exit /b 1
%PY% serve.py %*
if errorlevel 1 pause
