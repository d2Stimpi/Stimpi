@echo off
rem Usage: build_web.bat Debug|Release|Dist [build|rebuild|clean]
setlocal EnableExtensions
cd /d "%~dp0"

rem ---- Arguments ----
set "CONFIG=%~1"
if not defined CONFIG set "CONFIG=Debug"
set "ACTION=%~2"
if not defined ACTION set "ACTION=build"

set "BUILD_TYPE="
if /i "%CONFIG%"=="Debug"   set "BUILD_TYPE=Debug"
if /i "%CONFIG%"=="Release" set "BUILD_TYPE=Release"
if /i "%CONFIG%"=="Dist"    set "BUILD_TYPE=Release"
if not defined BUILD_TYPE echo build_web: error: unknown configuration "%CONFIG%" & exit /b 1

for %%I in ("%~dp0..") do set "ROOT=%%~fI"
set "OBJ=%ROOT%\bin-int\%CONFIG%-Web"
set "OUT=%ROOT%\bin\%CONFIG%-Web"

if /i "%ACTION%"=="build" goto :tools
if /i not "%ACTION%"=="clean" if /i not "%ACTION%"=="rebuild" echo build_web: error: unknown action "%ACTION%" & exit /b 1
if exist "%OBJ%" rmdir /s /q "%OBJ%"
if exist "%OUT%" rmdir /s /q "%OUT%"
if /i "%ACTION%"=="clean" exit /b 0

rem ---- Tools: the Emscripten that belongs to .NET, plus CMake and Ninja from Visual Studio ----
:tools
rem 32-bit MSBuild sets ProgramFiles to the x86 folder, ProgramW6432 is always the 64-bit one
set "PF64=%ProgramFiles%"
if defined ProgramW6432 set "PF64=%ProgramW6432%"
set "PACKS=%PF64%\dotnet\packs"
set "EMPACK=%PACKS%\Microsoft.NET.Runtime.Emscripten.3.1.56"
set "EMVER="
for /d %%D in ("%EMPACK%.Sdk.win-x64\10.*") do set "EMVER=%%~nxD"
if not defined EMVER echo build_web: error: Emscripten 3.1.56 not found, run: dotnet workload install wasm-tools & exit /b 1

set "EMTOOLS=%EMPACK%.Sdk.win-x64\%EMVER%\tools"
set "DOTNET_EMSCRIPTEN_LLVM_ROOT=%EMTOOLS%\bin"
set "DOTNET_EMSCRIPTEN_BINARYEN_ROOT=%EMTOOLS%"
for /f "delims=" %%F in ('dir /s /b "%EMPACK%.Node.win-x64\%EMVER%\node.exe"') do set "DOTNET_EMSCRIPTEN_NODE_JS=%%F"
for /f "delims=" %%F in ('dir /s /b "%EMPACK%.Python.win-x64\%EMVER%\python.exe"') do set "EMSDK_PYTHON=%%F"
set "EM_CACHE=%EMPACK%.Cache.win-x64\%EMVER%\tools\emscripten\cache"
set "EM_FROZEN_CACHE=1"
set "PYTHONUTF8=1"
rem Ignore any other emsdk set up on this PC
set "EM_CONFIG="
set "EMSDK="

set "MONOPACK="
for /d %%D in ("%PACKS%\Microsoft.NETCore.App.Runtime.Mono.browser-wasm\10.*") do set "MONOPACK=%%D"
if not defined MONOPACK echo build_web: error: Mono browser-wasm runtime pack not found & exit /b 1

set "VSDIR="
for /f "usebackq delims=" %%I in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath`) do set "VSDIR=%%I"
set "VSCMAKE=%VSDIR%\Common7\IDE\CommonExtensions\Microsoft\CMake"
set "CMAKE=%VSCMAKE%\CMake\bin\cmake.exe"
if not exist "%CMAKE%" echo build_web: error: install "C++ CMake tools for Windows" in the Visual Studio Installer & exit /b 1

rem ---- 1. Engine: C++ to static libraries ----
echo [1/4] Engine (%CONFIG%)
"%CMAKE%" -S . -B "%OBJ%\engine" -G Ninja ^
	"-DCMAKE_MAKE_PROGRAM=%VSCMAKE%\Ninja\ninja.exe" ^
	"-DCMAKE_TOOLCHAIN_FILE=%EMTOOLS%\emscripten\cmake\Modules\Platform\Emscripten.cmake" ^
	"-DMONO_INCLUDE=%MONOPACK%\runtimes\browser-wasm\native\include\mono-2.0" ^
	-DCMAKE_BUILD_TYPE=%BUILD_TYPE% || exit /b 1
"%CMAKE%" --build "%OBJ%\engine" || exit /b 1

rem ---- 2. Script DLLs: only ours, because resources\scripts also contains Roslyn ----
echo [2/4] Script DLLs
if not exist "%OBJ%\scripts" mkdir "%OBJ%\scripts"
for %%F in (Stimpi-ScriptCore Sandbox-Script Demo-Script) do (
	copy /y "%ROOT%\resources\scripts\%%F.dll" "%OBJ%\scripts\" >nul || (echo build_web: error: %%F.dll not found, build the x64 platform first & exit /b 1)
)

rem ---- 3. Game files: what the engine reads at runtime, embedded in the app as its file system ----
echo [3/4] Game files
set "VFS=%OBJ%\vfs"
call :mirror "%ROOT%\assets" "%VFS%\assets" || exit /b 1
call :mirror "%ROOT%\resources\shaders" "%VFS%\resources\shaders" || exit /b 1
call :mirror "%ROOT%\resources\vs" "%VFS%\resources\vs" || exit /b 1
call :mirror "%OBJ%\scripts" "%VFS%\resources\scripts" || exit /b 1
copy /y "%ROOT%\Sandbox.d2sproj" "%VFS%\" >nul || exit /b 1
copy /y "%ROOT%\resources\*.d2ar" "%VFS%\resources\" >nul || exit /b 1

rem ---- 4. .NET: link the engine with Mono and create the site ----
echo [4/4] Web app
dotnet publish StimpiWeb.csproj -c %BUILD_TYPE% -o "%OUT%" --nologo "-p:WebObjDir=%OBJ%/" || exit /b 1

echo Done: %OUT%\wwwroot
exit /b 0

rem Makes %2 an exact copy of %1. Robocopy returns 8 or more on failure, less than 8 is success
:mirror
robocopy %1 %2 /MIR /NJH /NJS /NDL /NFL /NP >nul
if errorlevel 8 echo build_web: error: could not copy %1 & exit /b 1
exit /b 0
