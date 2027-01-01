@echo off
rem Creates a folder with the game of Sandbox.d2sproj, which the Runtime can play. ProjectExporter will replace this script.
rem
rem Usage: CreateGameFolder.bat [Debug^|Release^|Dist]    creates Build\Game, with the Runtime of this configuration
rem        CreateGameFolder.bat data ^<folder^>            creates only the content of data\, for the web build
rem
rem The folder layout has to match Stimpi/src/Stimpi/Core/Paths.cpp
setlocal EnableExtensions
set "ROOT=%~dp0"
if /i not "%~1"=="data" goto :game
if "%~2"=="" echo CreateGameFolder: error: no folder given & exit /b 1
set "DATA=%~f2"
call :check "%DATA%"
if errorlevel 1 exit /b 1
goto :data

:game

set "CONFIG=%~1"
if not defined CONFIG set "CONFIG=Debug"
set "GAME=%ROOT%Build\Game"
set "DATA=%GAME%\data"
set "BIN=%ROOT%bin\%CONFIG%-x64-x86_64\Runtime"
if not exist "%BIN%\Runtime.exe" echo CreateGameFolder: error: %BIN%\Runtime.exe not found, build Runtime first & exit /b 1

if not exist "%GAME%" mkdir "%GAME%"
for %%F in (Runtime.exe Stimpi.dll SDL2.dll yaml-cppd.dll) do (
	copy /y "%BIN%\%%F" "%GAME%\" >nul || (echo CreateGameFolder: error: could not copy %%F & exit /b 1)
)

rem Kept if it exists, it can have been changed by hand
if not exist "%GAME%\config.ini" (
	(
		echo [Game]
		echo Name=Sandbox
		echo.
		echo [Window]
		echo Width=1280
		echo Height=720
		echo Fullscreen=false
		echo VSync=true
	) > "%GAME%\config.ini"
)

rem What the scripts use of .NET
set "MONO=%ROOT%mono\lib\mono\4.5"
if not exist "%DATA%\engine\mono" mkdir "%DATA%\engine\mono"
for %%F in (mscorlib System System.Core System.Xml System.Configuration System.Security System.Numerics Mono.Security) do (
	copy /y "%MONO%\%%F.dll" "%DATA%\engine\mono\" >nul || (echo CreateGameFolder: error: could not copy %%F.dll & exit /b 1)
)

:data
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
