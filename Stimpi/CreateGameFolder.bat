@echo off
rem Creates the data folder of a game with Sandbox.d2sproj, for the web build. For Windows use Project ^> Export in the Editor.
rem
rem Usage: CreateGameFolder.bat data ^<folder^>
rem
rem The folder layout has to match Stimpi/src/Stimpi/Core/Paths.cpp
setlocal EnableExtensions
set "ROOT=%~dp0"
if /i not "%~1"=="data" echo Usage: CreateGameFolder.bat data ^<folder^>. For Windows use Project ^> Export in the Editor & exit /b 1
if "%~2"=="" echo CreateGameFolder: error: no folder given & exit /b 1
set "DATA=%~f2"
call :check "%DATA%"
if errorlevel 1 exit /b 1

call :mirror "%ROOT%assets" "%DATA%\assets" || exit /b 1
call :mirror "%ROOT%resources\shaders" "%DATA%\engine\shaders" || exit /b 1
call :mirror "%ROOT%resources\vs" "%DATA%\graphs" *.egh || exit /b 1
call :mirror "%ROOT%resources\scripts" "%DATA%\engine\scripts" Stimpi-ScriptCore.dll || exit /b 1
copy /y "%ROOT%Sandbox.d2sproj" "%DATA%\project.d2sproj" >nul || exit /b 1
copy /y "%ROOT%resources\Sandbox_Registry.d2ar" "%DATA%\registry.d2ar" >nul || exit /b 1

echo Done: %DATA%
exit /b 0

rem Files in the folder are deleted, so it must be a new one or one that was created by this script
:check
if not exist "%~1" exit /b 0
if exist "%~1\project.d2sproj" exit /b 0
dir /b /a "%~1" 2>nul | findstr "^" >nul || exit /b 0
echo CreateGameFolder: error: %~1 has other files, nothing is changed
exit /b 1

rem Makes %2 an exact copy of the files in %1, or only of those that match %3. Robocopy returns 8 or more on failure
:mirror
robocopy %1 %2 %3 /MIR /NJH /NJS /NDL /NFL /NP >nul
if errorlevel 8 echo CreateGameFolder: error: could not copy %1 & exit /b 1
exit /b 0
