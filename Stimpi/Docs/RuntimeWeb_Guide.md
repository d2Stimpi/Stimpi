# Runtime-Web: technical guide

How the Stimpi engine is built for and runs in the browser, how to use it, and how to extend it.

*Updated 2026-12-27 for branch `dev` (commit `f15e924`). Paths are relative to `Stimpi/`, the folder with `Stimpi.sln`.*

[TOC]

## 1. Overview

`Runtime-Web` is the browser version of the desktop `Runtime`. It compiles the same engine sources and the same `RuntimeApplication` and `RuntimeLayer`, and runs the same C# script DLLs. There is no separate web engine: differences are small `#ifdef ST_PLATFORM_WEB` blocks.

Two toolchains work together:

- **Emscripten** compiles the C++ code to WebAssembly.
- **.NET 10** supplies Mono, which runs the C# scripts, and does the final link.

.NET is in charge: it starts first and then calls the engine. On the desktop it is the other way round, and the engine starts Mono.

<div style="break-inside:avoid;margin:14px 0"><svg viewBox="0 0 720 420" width="100%" xmlns="http://www.w3.org/2000/svg" font-family="Segoe UI, Arial, sans-serif">
<defs><marker id="ah" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto"><path d="M0 0L10 5L0 10z" fill="#57606a"/></marker></defs>
<rect x="10" y="10" width="700" height="400" rx="8" fill="none" stroke="#9aa3ad" stroke-width="1.2" stroke-dasharray="5 4"/><text x="20" y="26" text-anchor="start" font-size="10.5" font-weight="600" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">Browser tab</text>
<rect x="30" y="40" width="320" height="52" rx="6" fill="#fdf3df" stroke="#b9822b" stroke-width="1.3"/><text x="190.0" y="63.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">index.html</text><text x="190.0" y="78.0" text-anchor="middle" font-size="10.5" fill="#4a525b">&lt;canvas id=&quot;canvas&quot;&gt;, page style</text>
<rect x="370" y="40" width="320" height="52" rx="6" fill="#fdf3df" stroke="#b9822b" stroke-width="1.3"/><text x="530.0" y="63.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">main.js</text><text x="530.0" y="78.0" text-anchor="middle" font-size="10.5" fill="#4a525b">starts .NET and gives it the canvas</text>
<line x1="350" y1="66" x2="370" y2="66" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<rect x="30" y="125" width="660" height="50" rx="6" fill="#f0ebfa" stroke="#7657b0" stroke-width="1.3"/><text x="360.0" y="147.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">.NET 10 WebAssembly runtime (Mono)</text><text x="360.0" y="162.0" text-anchor="middle" font-size="10.5" fill="#4a525b">dotnet.js, dotnet.runtime.js, System.*.wasm</text>
<line x1="530" y1="92" x2="530" y2="125" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<rect x="30" y="210" width="200" height="60" rx="6" fill="#e8f5ea" stroke="#3f8f52" stroke-width="1.3"/><text x="130.0" y="237.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">Program.cs</text><text x="130.0" y="252.0" text-anchor="middle" font-size="10.5" fill="#4a525b">Main() calls stimpi_web_start()</text>
<rect x="250" y="210" width="440" height="60" rx="6" fill="#e8f5ea" stroke="#3f8f52" stroke-width="1.3"/><text x="470.0" y="237.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">Script assemblies</text><text x="470.0" y="252.0" text-anchor="middle" font-size="10.5" fill="#4a525b">Stimpi-ScriptCore, Sandbox-Script, Demo-Script</text>
<line x1="130" y1="175" x2="130" y2="210" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="470" y1="175" x2="470" y2="210" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<rect x="30" y="300" width="660" height="95" rx="8" fill="none" stroke="#9aa3ad" stroke-width="1.2" stroke-dasharray="5 4"/><text x="40" y="316" text-anchor="start" font-size="10.5" font-weight="600" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke"></text>
<text x="680" y="316" text-anchor="end" font-size="10.5" font-weight="600" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">dotnet.native.wasm: everything native, linked into one file</text>
<rect x="42" y="325" width="190" height="58" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="137.0" y="351.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">Engine + Runtime</text><text x="137.0" y="366.0" text-anchor="middle" font-size="10.5" fill="#4a525b">Stimpi.a, incl. WebMain.cpp</text>
<rect x="244" y="325" width="215" height="58" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="351.5" y="351.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">Libraries</text><text x="351.5" y="366.0" text-anchor="middle" font-size="10.5" fill="#4a525b">SDL2, Box2D, yaml-cpp, Mono</text>
<rect x="471" y="325" width="207" height="58" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="574.5" y="351.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">Embedded game files</text><text x="574.5" y="366.0" text-anchor="middle" font-size="10.5" fill="#4a525b">scenes, textures, shaders</text>
<line x1="130" y1="270" x2="130" y2="325" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="300" y1="270" x2="200" y2="325" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/><text x="272" y="288" text-anchor="start" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">internal calls</text>
</svg><div style="font-size:9pt;color:#57606a;text-align:center;margin-top:4px">Figure 1. What runs in the browser tab.</div></div>

### Status

| Area | State |
|---|---|
| Debug build, DemoScene rendering in Chrome | Works. Checked at 100% and 125% display scaling |
| Release build | Works. DemoScene renders in Chrome. The first build took about 2.5 minutes |
| Dist build | Not tested. It runs the same commands as Release, with its own output folders |
| Play mode, C# scripts, keyboard and mouse | No recorded test yet |
| Firefox, Safari, phones | Not tested |
| `AssetManagerRuntime` | Not implemented. All builds use `AssetManagerEditor` for now (section 6) |

## 2. Quick start

**Needed once:**

| What | How |
|---|---|
| .NET 10 SDK with the WebAssembly tools | `dotnet workload install wasm-tools` (as administrator) |
| Visual Studio 2022 with *C++ CMake tools for Windows* | Visual Studio Installer. Supplies CMake and Ninja |
| Submodules, including SDL2 | `git submodule update --init --recursive` |
| Script DLLs | Build the `x64` platform once |
| Python, for the local server | Any Python 3 |

A separate Emscripten installation isn't needed, and `build_web.bat` ignores one if it exists.

**Build and run**, from `Stimpi/`:

```powershell
.\Runtime-Web\build_web.bat Debug
python -m http.server 8080 --bind 127.0.0.1 --directory bin\Debug-Web\wwwroot
```

Open <http://localhost:8080>. The game starts immediately, as in the desktop `Runtime`. Click the canvas to use the keyboard.

After another build, reload with **Ctrl+F5**. The server can keep running.

## 3. Project layout

| File in `Runtime-Web/` | Purpose |
|---|---|
| `build_web.bat` | Runs the whole build. Everything else is started from here |
| `CMakeLists.txt` | Compiles the engine and its C++ libraries to static libraries |
| `src/WebMain.cpp` | C++ entry point. Replaces `Core/EntryPoint.h` |
| `StimpiWeb.csproj` | Links everything and creates the site |
| `Program.cs` | C# entry point. Calls `WebMain.cpp` |
| `wwwroot/index.html` | The page and its canvas |
| `wwwroot/main.js` | Starts .NET and passes it the canvas |
| `premake5.lua` | Adds the project to `Stimpi.sln` as a Makefile project that calls `build_web.bat` |

`Runtime-Web.vcxproj` is generated by premake. `StimpiWeb.csproj` and `CMakeLists.txt` are written by hand, so edit those directly.

**Output folders:**

| Folder | Contents |
|---|---|
| `bin-int/<Config>-Web/engine` | CMake build, `Stimpi.a` and the library `.a` files |
| `bin-int/<Config>-Web/scripts` | The three script DLLs |
| `bin-int/<Config>-Web/vfs` | The game files, laid out as the engine will see them |
| `bin-int/<Config>-Web/dotnet` | .NET intermediate files |
| `bin/<Config>-Web/wwwroot` | **The finished site** |

## 4. The build

```
build_web.bat Debug|Release|Dist [build|rebuild|clean]
```

The defaults are `Debug` and `build`. `clean` deletes both output folders of that configuration, and `rebuild` does the same and then builds.

<div style="break-inside:avoid;margin:14px 0"><svg viewBox="0 0 720 370" width="100%" xmlns="http://www.w3.org/2000/svg" font-family="Segoe UI, Arial, sans-serif">
<defs><marker id="ah" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto"><path d="M0 0L10 5L0 10z" fill="#57606a"/></marker></defs>
<rect x="10" y="20" width="190" height="70" rx="6" fill="#f3f4f6" stroke="#7b838c" stroke-width="1.3"/><text x="105.0" y="45.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">C++ sources</text><text x="105.0" y="60.0" text-anchor="middle" font-size="10.5" fill="#4a525b">Stimpi/src, Runtime/src,</text><text x="105.0" y="74.0" text-anchor="middle" font-size="10.5" fill="#4a525b">SDL2, Box2D, yaml-cpp</text>
<rect x="10" y="115" width="190" height="60" rx="6" fill="#f3f4f6" stroke="#7b838c" stroke-width="1.3"/><text x="105.0" y="142.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">resources/scripts/*.dll</text><text x="105.0" y="157.0" text-anchor="middle" font-size="10.5" fill="#4a525b">made by the x64 build</text>
<rect x="10" y="200" width="190" height="70" rx="6" fill="#f3f4f6" stroke="#7b838c" stroke-width="1.3"/><text x="105.0" y="225.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">Project files</text><text x="105.0" y="240.0" text-anchor="middle" font-size="10.5" fill="#4a525b">Sandbox.d2sproj, assets/,</text><text x="105.0" y="254.0" text-anchor="middle" font-size="10.5" fill="#4a525b">resources/</text>
<rect x="10" y="295" width="190" height="60" rx="6" fill="#f3f4f6" stroke="#7b838c" stroke-width="1.3"/><text x="105.0" y="315.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">Web app sources</text><text x="105.0" y="330.0" text-anchor="middle" font-size="10.5" fill="#4a525b">StimpiWeb.csproj, Program.cs,</text><text x="105.0" y="344.0" text-anchor="middle" font-size="10.5" fill="#4a525b">wwwroot/</text>
<rect x="255" y="20" width="200" height="70" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="355.0" y="45.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">[1/4] Engine</text><text x="355.0" y="60.0" text-anchor="middle" font-size="10.5" fill="#4a525b">CMake + Ninja + Emscripten</text><text x="355.0" y="74.0" text-anchor="middle" font-size="10.5" fill="#4a525b">→ engine/*.a</text>
<rect x="255" y="115" width="200" height="60" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="355.0" y="142.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">[2/4] Script DLLs</text><text x="355.0" y="157.0" text-anchor="middle" font-size="10.5" fill="#4a525b">→ scripts/*.dll</text>
<rect x="255" y="200" width="200" height="70" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="355.0" y="225.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">[3/4] Game files</text><text x="355.0" y="240.0" text-anchor="middle" font-size="10.5" fill="#4a525b">robocopy /MIR</text><text x="355.0" y="254.0" text-anchor="middle" font-size="10.5" fill="#4a525b">→ vfs/</text>
<rect x="510" y="115" width="200" height="130" rx="6" fill="#f0ebfa" stroke="#7657b0" stroke-width="1.3"/><text x="610.0" y="156.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">[4/4] Web app</text><text x="610.0" y="171.0" text-anchor="middle" font-size="10.5" fill="#4a525b">dotnet publish</text><text x="610.0" y="185.0" text-anchor="middle" font-size="10.5" fill="#4a525b">links engine/*.a with Mono</text><text x="610.0" y="199.0" text-anchor="middle" font-size="10.5" fill="#4a525b">embeds vfs/</text><text x="610.0" y="213.0" text-anchor="middle" font-size="10.5" fill="#4a525b">converts DLLs to .wasm</text>
<rect x="510" y="295" width="200" height="60" rx="6" fill="#e8f5ea" stroke="#3f8f52" stroke-width="1.3"/><text x="610.0" y="322.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">bin/&lt;Config&gt;-Web/wwwroot</text><text x="610.0" y="337.0" text-anchor="middle" font-size="10.5" fill="#4a525b">the finished site</text>
<line x1="200" y1="55" x2="255" y2="55" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="200" y1="145" x2="255" y2="145" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="200" y1="235" x2="255" y2="235" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="200" y1="325" x2="440" y2="325" stroke="#57606a" stroke-width="1.4" />
<path d="M440 325 L482 325 L482 232 L510 232" fill="none" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="455" y1="60" x2="510" y2="130" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="455" y1="145" x2="510" y2="155" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="455" y1="235" x2="510" y2="205" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="355" y1="175" x2="355" y2="200" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="610" y1="245" x2="610" y2="295" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
</svg><div style="font-size:9pt;color:#57606a;text-align:center;margin-top:4px">Figure 2. The four steps of build_web.bat. Everything in between goes to bin-int/&lt;Config&gt;-Web.</div></div>

### Building from Visual Studio or MSBuild

In Visual Studio, select the `Web` platform and build `Runtime-Web`. From the command line:

```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe" `
    Stimpi.sln /t:Runtime-Web /p:Configuration=Debug /p:Platform=Web
```

`ST_PLATFORM_WEB` doesn't need to be passed. `CMakeLists.txt` defines it.

### Step 1: engine

`build_web.bat` finds the Emscripten 3.1.56 that belongs to .NET and passes it to CMake as the toolchain. Three things matter here:

**The compile flags must match .NET's own Mono build**, or linking fails or the app breaks at runtime:

```cmake
add_compile_options(-fwasm-exceptions -msimd128)
```

**SDL2 is compiled from source**, from `vendor/SDL2-src` (release 2.28.4). The usual `-sUSE_SDL=2` can't be used, because .NET's Emscripten has a read-only library cache without SDL2. The desktop build still uses the prebuilt SDL 2.0.20.

**Source files are found by pattern.** All `.cpp` files under `Stimpi/src` are included, except `Platform/Windows/`, along with `Runtime/src/*.cpp`:

```cmake
file(GLOB_RECURSE ENGINE_SRC CONFIGURE_DEPENDS ${ROOT}/Stimpi/src/*.cpp)
list(FILTER ENGINE_SRC EXCLUDE REGEX "/Platform/Windows/")
file(GLOB RUNTIME_SRC CONFIGURE_DEPENDS ${ROOT}/Runtime/src/*.cpp)
add_library(Stimpi STATIC ${ENGINE_SRC} ${RUNTIME_SRC} src/WebMain.cpp)
```

### Step 2: script DLLs

Copies `Stimpi-ScriptCore`, `Sandbox-Script` and `Demo-Script` from `resources/scripts`. **The web build doesn't compile C#.** After changing a script, build the `x64` platform first, then the web version.

### Step 3: game files

Copies the files the engine reads at runtime into `vfs/`. Section 6 describes this.

### Step 4: web app

`dotnet publish` links the `.a` files with Mono, embeds `vfs/`, converts the C# DLLs to `.wasm` files and writes the site. The important lines of `StimpiWeb.csproj`:

```xml
<WasmBuildNative>true</WasmBuildNative>
<EmccLinkOptimizationFlag Condition="'$(Configuration)' == 'Debug'">-O1</EmccLinkOptimizationFlag>
<EmccExtraLDFlags>-sMAX_WEBGL_VERSION=2 --embed-file "$(WebObjDir.Replace('\','/'))vfs@/"</EmccExtraLDFlags>
...
<TrimmerRootAssembly Include="Stimpi-ScriptCore;Sandbox-Script;Demo-Script" />
<NativeFileReference Include="$(WebObjDir)engine/Stimpi.a;..." />
```

| Setting | Why |
|---|---|
| `WasmBuildNative` | Links our C++ code instead of using the ready-made runtime |
| `EmccLinkOptimizationFlag` | The default, `-Oz`, takes minutes on the whole engine. Debug uses `-O1` |
| `-sMAX_WEBGL_VERSION=2` | Enables WebGL2 |
| `--embed-file` | Puts the game files into the app |
| `TrimmerRootAssembly` | The engine finds script classes by name, so .NET must not remove "unused" ones |

The `TrackGameFiles` target makes a changed game file trigger a new link. It compares file dates, so use `rebuild` after deleting files or adding files with old dates.

### What to rebuild after a change

| Changed | Do this |
|---|---|
| C++ code | `build_web.bat` |
| Scenes, textures, shaders, project file | `build_web.bat` |
| `index.html`, `main.js` | `build_web.bat`. The server uses the copy in `bin/`, not the one you edit |
| C# scripts | Build `x64`, then `build_web.bat` |
| Deleted asset files | `build_web.bat <Config> rebuild` |

## 5. Startup and frame loop

<div style="break-inside:avoid;margin:14px 0"><svg viewBox="0 0 720 430" width="100%" xmlns="http://www.w3.org/2000/svg" font-family="Segoe UI, Arial, sans-serif">
<defs><marker id="ah" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto"><path d="M0 0L10 5L0 10z" fill="#57606a"/></marker></defs>
<rect x="18" y="10" width="124" height="30" rx="6" fill="#fdf3df" stroke="#b9822b" stroke-width="1.3"/><text x="80.0" y="29.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">Browser</text>
<line x1="80" y1="40" x2="80" y2="425" stroke="#c3c9d0" stroke-width="1"/>
<rect x="173" y="10" width="124" height="30" rx="6" fill="#f0ebfa" stroke="#7657b0" stroke-width="1.3"/><text x="235.0" y="29.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">.NET / Mono</text>
<line x1="235" y1="40" x2="235" y2="425" stroke="#c3c9d0" stroke-width="1"/>
<rect x="328" y="10" width="124" height="30" rx="6" fill="#e8f5ea" stroke="#3f8f52" stroke-width="1.3"/><text x="390.0" y="29.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">Program.cs</text>
<line x1="390" y1="40" x2="390" y2="425" stroke="#c3c9d0" stroke-width="1"/>
<rect x="483" y="10" width="124" height="30" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="545.0" y="29.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">WebMain.cpp</text>
<line x1="545" y1="40" x2="545" y2="425" stroke="#c3c9d0" stroke-width="1"/>
<rect x="608" y="10" width="104" height="30" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="660.0" y="29.0" text-anchor="middle" font-weight="600" font-size="12.5" fill="#1f2328">Application</text>
<line x1="660" y1="40" x2="660" y2="425" stroke="#c3c9d0" stroke-width="1"/>
<line x1="80" y1="70" x2="235" y2="70" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/><text x="157.5" y="65" text-anchor="middle" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">main.js: create()</text>
<line x1="235" y1="100" x2="390" y2="100" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/><text x="312.5" y="95" text-anchor="middle" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">runMain → Main()</text>
<line x1="390" y1="130" x2="545" y2="130" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/><text x="467.5" y="125" text-anchor="middle" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">stimpi_web_start()</text>
<text x="537" y="155" text-anchor="end" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">Log::Init</text>
<line x1="545" y1="180" x2="660" y2="180" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/><text x="602.5" y="175" text-anchor="middle" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">CreateApplication</text>
<text x="652" y="203" text-anchor="end" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">load project + registry, open window, start scripting, load start scene</text>
<line x1="545" y1="230" x2="660" y2="230" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/><text x="602.5" y="225" text-anchor="middle" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">Run()</text>
<line x1="660" y1="260" x2="80" y2="260" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/><text x="370.0" y="255" text-anchor="middle" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">emscripten_set_main_loop_arg(...) registers the frame callback</text>
<line x1="660" y1="290" x2="545" y2="290" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)" stroke-dasharray="4 3"/><text x="602.5" y="285" text-anchor="middle" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">returns at once</text>
<line x1="545" y1="315" x2="390" y2="315" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)" stroke-dasharray="4 3"/><text x="467.5" y="310" text-anchor="middle" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">0</text>
<text x="382" y="335" text-anchor="end" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">&quot;Engine started&quot;</text>
<rect x="20" y="348" width="690" height="70" rx="8" fill="none" stroke="#9aa3ad" stroke-width="1.2" stroke-dasharray="5 4"/><text x="30" y="364" text-anchor="start" font-size="10.5" font-weight="600" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">then, on every screen refresh</text>
<line x1="80" y1="388" x2="660" y2="388" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/><text x="370.0" y="383" text-anchor="middle" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">callback</text>
<text x="652" y="406" text-anchor="end" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">FrameEnd, FrameBegin, RunFrame</text>
</svg><div style="font-size:9pt;color:#57606a;text-align:center;margin-top:4px">Figure 3. Startup and frame loop.</div></div>

**1. The page.** `main.js` hands the canvas to Emscripten. SDL needs it to create the WebGL context:

```js
const { runMain } = await dotnet
	.withModuleConfig({ canvas: document.getElementById('canvas') })
	.create();
await runMain();
```

**2. C# to C++.** `Program.cs` calls the engine through P/Invoke. The name `"Stimpi"` refers to `Stimpi.a`:

```csharp
[DllImport("Stimpi")]
private static extern int stimpi_web_start();
```

**3. The engine.** `stimpi_web_start()` creates the application and runs it. It catches C++ exceptions, which must not reach C#. The application is never deleted, because the browser keeps calling it after the function returns.

**4. Frames.** A `while` loop would freeze the tab, so `Application::Run()` registers a callback on the web and returns:

```cpp
Time::Instance()->FrameBegin();
emscripten_set_main_loop_arg([](void* arg)
{
	auto* app = static_cast<Application*>(arg);
	Time::Instance()->FrameEnd();	// A frame lasts from one call to the next
	Time::Instance()->FrameBegin();
	app->RunFrame();
	...
}, this, 0, false);
```

The browser sets the frame rate, so the FPS cap isn't used. `RunFrame()` holds the code shared with the desktop loop.

## 6. File system and packaging

A browser app can't open files from the disk. Emscripten provides **MEMFS** instead, a file system in memory that normal C++ file functions use. `std::filesystem` and `std::ifstream` work unchanged.

<div style="break-inside:avoid;margin:14px 0"><svg viewBox="0 0 720 338" width="100%" xmlns="http://www.w3.org/2000/svg" font-family="Segoe UI, Arial, sans-serif">
<defs><marker id="ah" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto"><path d="M0 0L10 5L0 10z" fill="#57606a"/></marker></defs>
<rect x="10" y="10" width="215" height="300" rx="8" fill="none" stroke="#9aa3ad" stroke-width="1.2" stroke-dasharray="5 4"/><text x="20" y="26" text-anchor="start" font-size="10.5" font-weight="600" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">On disk (Stimpi/)</text>
<rect x="252" y="10" width="215" height="300" rx="8" fill="none" stroke="#9aa3ad" stroke-width="1.2" stroke-dasharray="5 4"/><text x="262" y="26" text-anchor="start" font-size="10.5" font-weight="600" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">Staged (bin-int/&lt;Config&gt;-Web/vfs)</text>
<rect x="495" y="10" width="215" height="300" rx="8" fill="none" stroke="#9aa3ad" stroke-width="1.2" stroke-dasharray="5 4"/><text x="505" y="26" text-anchor="start" font-size="10.5" font-weight="600" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">In the browser (MEMFS)</text>
<rect x="22" y="38" width="191" height="32" rx="6" fill="#f3f4f6" stroke="#7b838c" stroke-width="1.3"/><text x="117.5" y="58.0" text-anchor="middle" font-size="11.5" fill="#1f2328">Sandbox.d2sproj</text>
<rect x="264" y="38" width="191" height="32" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="359.5" y="58.0" text-anchor="middle" font-size="11.5" fill="#1f2328">data/project.d2sproj</text>
<rect x="507" y="38" width="191" height="32" rx="6" fill="#e8f5ea" stroke="#3f8f52" stroke-width="1.3"/><text x="602.5" y="58.0" text-anchor="middle" font-size="11.5" fill="#1f2328">/data/project.d2sproj</text>
<line x1="213" y1="54" x2="264" y2="54" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="455" y1="54" x2="507" y2="54" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<rect x="22" y="82" width="191" height="32" rx="6" fill="#f3f4f6" stroke="#7b838c" stroke-width="1.3"/><text x="117.5" y="102.0" text-anchor="middle" font-size="11.5" fill="#1f2328">assets/</text>
<rect x="264" y="82" width="191" height="32" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="359.5" y="102.0" text-anchor="middle" font-size="11.5" fill="#1f2328">data/assets/</text>
<rect x="507" y="82" width="191" height="32" rx="6" fill="#e8f5ea" stroke="#3f8f52" stroke-width="1.3"/><text x="602.5" y="102.0" text-anchor="middle" font-size="11.5" fill="#1f2328">/data/assets/</text>
<line x1="213" y1="98" x2="264" y2="98" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="455" y1="98" x2="507" y2="98" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<rect x="22" y="126" width="191" height="32" rx="6" fill="#f3f4f6" stroke="#7b838c" stroke-width="1.3"/><text x="117.5" y="146.0" text-anchor="middle" font-size="11.5" fill="#1f2328">resources/shaders/</text>
<rect x="264" y="126" width="191" height="32" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="359.5" y="146.0" text-anchor="middle" font-size="11.5" fill="#1f2328">data/engine/shaders/</text>
<rect x="507" y="126" width="191" height="32" rx="6" fill="#e8f5ea" stroke="#3f8f52" stroke-width="1.3"/><text x="602.5" y="146.0" text-anchor="middle" font-size="11.5" fill="#1f2328">/data/engine/shaders/</text>
<line x1="213" y1="142" x2="264" y2="142" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="455" y1="142" x2="507" y2="142" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<rect x="22" y="170" width="191" height="32" rx="6" fill="#f3f4f6" stroke="#7b838c" stroke-width="1.3"/><text x="117.5" y="190.0" text-anchor="middle" font-size="11.5" fill="#1f2328">resources/vs/*.egh</text>
<rect x="264" y="170" width="191" height="32" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="359.5" y="190.0" text-anchor="middle" font-size="11.5" fill="#1f2328">data/graphs/</text>
<rect x="507" y="170" width="191" height="32" rx="6" fill="#e8f5ea" stroke="#3f8f52" stroke-width="1.3"/><text x="602.5" y="190.0" text-anchor="middle" font-size="11.5" fill="#1f2328">/data/graphs/</text>
<line x1="213" y1="186" x2="264" y2="186" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="455" y1="186" x2="507" y2="186" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<rect x="22" y="214" width="191" height="32" rx="6" fill="#f3f4f6" stroke="#7b838c" stroke-width="1.3"/><text x="117.5" y="234.0" text-anchor="middle" font-size="11.5" fill="#1f2328">Sandbox_Registry.d2ar</text>
<rect x="264" y="214" width="191" height="32" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="359.5" y="234.0" text-anchor="middle" font-size="11.5" fill="#1f2328">data/registry.d2ar</text>
<rect x="507" y="214" width="191" height="32" rx="6" fill="#e8f5ea" stroke="#3f8f52" stroke-width="1.3"/><text x="602.5" y="234.0" text-anchor="middle" font-size="11.5" fill="#1f2328">/data/registry.d2ar</text>
<line x1="213" y1="230" x2="264" y2="230" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="455" y1="230" x2="507" y2="230" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<rect x="22" y="258" width="191" height="32" rx="6" fill="#f3f4f6" stroke="#7b838c" stroke-width="1.3"/><text x="117.5" y="278.0" text-anchor="middle" font-size="11.5" fill="#1f2328">Stimpi-ScriptCore.dll</text>
<rect x="264" y="258" width="191" height="32" rx="6" fill="#e7f0fb" stroke="#3b73b9" stroke-width="1.3"/><text x="359.5" y="278.0" text-anchor="middle" font-size="11.5" fill="#1f2328">data/engine/scripts/</text>
<rect x="507" y="258" width="191" height="32" rx="6" fill="#e8f5ea" stroke="#3f8f52" stroke-width="1.3"/><text x="602.5" y="278.0" text-anchor="middle" font-size="11.5" fill="#1f2328">/data/engine/scripts/</text>
<line x1="213" y1="274" x2="264" y2="274" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<line x1="455" y1="274" x2="507" y2="274" stroke="#57606a" stroke-width="1.4" marker-end="url(#ah)"/>
<text x="238" y="328" text-anchor="middle" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">step 3: robocopy</text>
<text x="481" y="328" text-anchor="middle" font-size="10.5" font-weight="400" fill="#4a525b" stroke="#fff" stroke-width="4" stroke-linejoin="round" paint-order="stroke">step 4: --embed-file</text>
</svg><div style="font-size:9pt;color:#57606a;text-align:center;margin-top:4px">Figure 4. How a file on disk becomes a file the engine can open.</div></div>

`--embed-file "<vfs>@/"` means: take everything in the `vfs` folder and place it at `/`. The files are stored inside `dotnet.native.wasm`, so there are no extra downloads, and they exist before any engine code runs.

### Why the paths work

- The layout is the one of an exported game (`ProjectPaths::ForGame` and `EnginePaths::ForGame` in `Core/Paths.cpp`). `CreateGameFolder.bat` creates it. The desktop uses `Project > Export` in the Editor instead, which only includes assets that are used.
- The Runtime looks for `data/` in the folder that `SDL_GetBasePath` returns. That is `/` in the browser.
- A `config.ini` in the root is optional. There is none, so the default settings are used.
- The asset registry stores paths with `\`. `FilePath` changes them to `/` on anything but Windows.

### What isn't included

`resources/icons` and `resources/misc` are left out because only the editor uses them. Code that reads them works on the desktop but fails on the web.

**Everything in `assets/` is included**, whether a scene uses it or not, and anyone who opens the site can extract it. Check the folder before publishing.

### Limits

- **Nothing is saved.** Files written at runtime are lost when the page reloads. Section 9 has an option for this.
- **Names are case-sensitive.** `Capture.jpg` and `Capture.JPG` are the same file on Windows but not here.
- **All files stay in memory** and are part of the first download. The demo has about 2.3 MB of them.
- **Old absolute paths don't work.** Seven lines in `Sandbox_Registry.d2ar`, and some in `StartScene.d2s`, still contain `D:/` paths. DemoScene doesn't use any.

### Asset manager

`AssetManagerRuntime` isn't implemented, so `Project.cpp` defines `EDITOR_OVERRIDE_FALLBACK`. This makes every build use `AssetManagerEditor` and load the asset registry, whatever the runtime mode is. Remove the define once `AssetManagerRuntime` works.

## 7. Differences from the desktop

| Area | Desktop | Web | Where |
|---|---|---|---|
| Main loop | `while` loop | Browser callback | `Core/Application.cpp` |
| Graphics | OpenGL 3.3 with GLAD | WebGL2, which is OpenGL ES 3.0 | `Core/Window.cpp`, `Platform/OpenGLTypes.h` |
| High DPI | On | Off, the browser scales the image | `Core/Window.cpp` |
| Shaders | `#version 330` | Converted when loaded | `Platform/OpenGLShader.cpp` |
| Threads | Thread pools | `AddTask` runs the task immediately | `Utils/ThreadPool.h` |
| Mono | Started by the engine | Already running, uses the root domain | `Scripting/ScriptEngine.cpp` |
| Script loading | From the DLL's bytes | By assembly name | `Scripting/ScriptEngine.cpp` |
| Script hot reload | Yes | No | `Core/Core.h` |
| File dialogs, shell events | Windows API | Empty versions that log a warning | `Platform/Web/WebPlatformUtils.cpp` |

### Shaders

Keep writing shaders for desktop GLSL. On the web, the engine replaces the `#version` line:

```glsl
#version 300 es
precision highp float;
#line 2
```

`#line 2` keeps line numbers in error messages the same as in the file. GLSL ES is stricter about types, so use floats in float maths: `x * 2.0`, not `x * 2`.

### Script assemblies

.NET loads the script DLLs as part of the app, and the engine asks for them by name. The copies in the virtual file system are still needed: the engine lists `/assets/scripts` to find out which asset assemblies exist.

## 8. Serving and deploying the site

Opening `index.html` by double-clicking doesn't work. Browsers block modules and WebAssembly on `file://`, so the site needs a web server, but any static one will do. No code runs on the server.

### Local server

```powershell
# From Stimpi/
python -m http.server 8080 --bind 127.0.0.1 --directory bin\Debug-Web\wwwroot
```

| Part | Meaning |
|---|---|
| `8080` | The port. Use another one if it's taken |
| `--bind 127.0.0.1` | Only this PC can connect. Without it, others on your network can too |
| `--directory` | The folder to serve. Always the one in `bin/`, not `Runtime-Web/wwwroot` |

Stop it with **Ctrl+C**. It is meant for development only.

**Caching:** Python's server sends no cache rules, so the browser may show an old `index.html`. Use **Ctrl+F5**, or tick *Disable cache* on the Network tab of the F12 tools. That setting only applies while the tools are open.

### Publishing

Upload the contents of `bin/<Config>-Web/wwwroot`. Before that:

1. **Run `build_web.bat <Config> rebuild`.** File names contain a hash, and a normal build leaves the old versions behind. The Debug folder checked for this guide contained eight unused copies of `dotnet.native.wasm`.
2. **Use Release.** It is smaller than Debug and fully optimized.
3. **Check the server:**

| Requirement | Details |
|---|---|
| File types | `.wasm` as `application/wasm`, `.js` as `text/javascript` |
| Compression | Each file also has a `.br` and `.gz` version. Python ignores them, but a real server can send them |
| Caching | Files in `_framework` with a hash in their name can be cached for a long time. `index.html`, `main.js` and `dotnet.js` should be checked every time |
| HTTPS | Recommended. Browsers accept Brotli only over HTTPS or on localhost |

The build uses no threads, so the special `Cross-Origin-Opener-Policy` and `Cross-Origin-Embedder-Policy` headers aren't needed.

### Download size

Measured for this guide, for everything the page loads on the first visit, game files included:

| Build | Uncompressed | Brotli |
|---|---|---|
| Debug | 11.7 MB | 3.9 MB |
| Release | 7.4 MB | 3.2 MB |

Python's server sends the uncompressed files. Most of the size is `dotnet.native.wasm`, which contains the engine, Mono and the game files.

## 9. Extending it

Sections marked *untested* describe how to do something that hasn't been tried in this project.

### Add C++ code to the engine

Add the file under `Stimpi/src`. The web build finds it automatically. For Windows-only code, use `Platform/Windows/`, and add a web version to `Platform/Web/`:

```cpp
#if defined(__EMSCRIPTEN__) || defined(ST_PLATFORM_WEB)
// Web version of the same functions
#endif
```

Use a `#ifdef ST_PLATFORM_WEB` block for small differences. Common problems when porting:

- Include `Stimpi/Platform/OpenGLTypes.h`, never `glad/glad.h`.
- Don't block or wait: no `sleep`, no endless loops, no `std::thread`.
- Clang is stricter than MSVC. For example, it rejects passing a temporary object to a non-const reference.
- `typeid(T).name()` returns something else in Clang. Use `GetShortTypeName<T>()` from `Utils/TypeName.h`.

### Add a C++ library

1. Add a target to `CMakeLists.txt`, so it gets the same compile flags:

```cmake
file(GLOB_RECURSE FOO_SRC CONFIGURE_DEPENDS ${ROOT}/vendor/foo/src/*.cpp)
add_library(foo STATIC ${FOO_SRC})
target_include_directories(foo PUBLIC ${ROOT}/vendor/foo/include)
# and at the end of the file:
target_link_libraries(Stimpi PRIVATE Box2D yaml-cpp SDL2 foo)
```

2. Add `$(WebObjDir)engine/libfoo.a` to `NativeFileReference` in `StimpiWeb.csproj`. CMake only creates static libraries here, so `target_link_libraries` alone doesn't add it to the app.

Libraries that were compiled elsewhere usually don't work, because the Emscripten version and flags have to match.

### Add game files

- **Under `assets/`:** nothing to do. The folder is copied completely.
- **Another folder in `resources/`:** add it to `EnginePaths` in `Core/Paths.cpp`, and add a line to the other `:mirror` calls in `CreateGameFolder.bat`. For the desktop, add it to `ProjectExporter::AddEngineResources`:

```bat
call :mirror "%ROOT%resources\fonts" "%DATA%\engine\fonts" || exit /b 1
```

### Add a script assembly

A new class in `Sandbox-Script` or `Demo-Script` needs no changes here. A new DLL, called `Enemy-Script` in this example, must be added in two files:

1. `build_web.bat`, step 2: add the name to the `for` list.

```bat
for %%F in (Stimpi-ScriptCore Sandbox-Script Demo-Script Enemy-Script) do (
```

2. `StimpiWeb.csproj`: add a reference, and add the name to `TrimmerRootAssembly`.

```xml
<Reference Include="Enemy-Script"><HintPath>$(WebObjDir)scripts/Enemy-Script.dll</HintPath></Reference>
```

The DLL also has to be in `assets/scripts/`, where the engine looks for asset assemblies. A DLL that is there but not in `StimpiWeb.csproj` gives the error *"is it referenced in StimpiWeb.csproj?"* in the console, and the engine skips it.

### Add a call between C# and C++

This works as on the desktop: `ST_ADD_INTERNAL_CALL(Name)` in `ScriptGlue.cpp` and a matching `extern` method in `InternalCalls.cs`. Names and signatures must match exactly.

**Protect C# objects that only C++ holds.** In the W0 prototype, the browser's garbage collector freed objects that C++ still pointed to, which the desktop version didn't do. The collector can also move objects, which leaves the C++ pointer wrong. Use `ScopedGCHandle` from `ScriptEngine.h` when more C# objects are created while you hold one. It pins the object and releases it at the end of the block:

```cpp
MonoArray* array = mono_array_new(domain, klass, size);
ScopedGCHandle arrayHandle(array);
for (uint32_t i = 0; i < size; i++)
{
	MonoObject* object = mono_object_new(domain, klass);
	ScopedGCHandle objectHandle(object);
	// ... fill the object ...
	mono_array_setref(array, i, object);	// for objects. mono_array_set is only for plain values
}
```

**Calling a C# method that returns a value:** pass a variable for the result. `InvokeMethod` copies the value into it, so no pointer into a C# object is left over:

```cpp
bool result = true;	// unchanged if the call fails
scriptClass->InvokeMethod(instance, method, params, result);
```

It returns `false` if the method throws an exception or returns a different type. It only works for value types such as `bool`, `int` and structs, not for `string` or classes.

### Call JavaScript from C++ (untested)

```cpp
#include <emscripten.h>

EM_JS(void, web_set_title, (const char* title), {
	document.title = UTF8ToString(title);
});
```

If the linker drops the function or can't find it, put it in `WebMain.cpp`, which is always linked.

### Change the page

Edit `Runtime-Web/wwwroot/index.html`. Don't give the canvas a CSS size, border or padding: SDL sets its size and uses it to calculate mouse positions. The tab title is replaced at startup by the window title in `Core/Window.cpp`.

### Save files permanently (untested)

Emscripten's IDBFS stores a folder in the browser's IndexedDB. It would need `-lidbfs.js` in `EmccExtraLDFlags`, a mounted folder such as `/save`, and a call to `FS.syncfs` after every write. Loading is asynchronous, so it has to finish before the engine starts.

### Faster scripts with AOT (untested with the engine)

Scripts are interpreted by default. AOT compiles them to WebAssembly: pass `-p:RunAOTCompilation=true` to `dotnet publish` in step 4. In the W0 prototype, 1,000 `Ball` updates took 1.3 ms per frame instead of 3.1 ms, and the download grew from 1.0 to 1.8 MB (Brotli, without engine and assets).

## 10. Troubleshooting

Open the F12 tools and look at the **Console** tab first. The engine log is written there.

| Problem | Likely cause and fix |
|---|---|
| Changes don't show up | Old cached page: Ctrl+F5. Or the site wasn't rebuilt |
| Blank page, errors about modules or CORS | The page was opened from disk. Use the local server |
| `Emscripten 3.1.56 not found` | Run `dotnet workload install wasm-tools` |
| `install "C++ CMake tools for Windows"` | Add that component in the Visual Studio Installer |
| `vendor/SDL2-src is empty` | Run `git submodule update --init --recursive` |
| `<name>.dll not found, build the x64 platform first` | Build `x64`, then the web version |
| `clang frontend command failed due to signal` | Probably out of memory. Close programs, or run `set CMAKE_BUILD_PARALLEL_LEVEL=3` first to compile fewer files at once |
| `Failed to load script assembly` | The DLL isn't referenced in `StimpiWeb.csproj` |
| `null function` or `memory access out of bounds` | A C++ crash, often a null pointer. A missing asset caused the first one in this project |
| Game in the bottom-left corner, rest black | The canvas has more pixels than the engine draws. Check that high DPI is off for the web in `Window.cpp` |
| A shader fails only on the web | Whole numbers in float maths. Use `2.0`, not `2` |
| Works on Windows, file not found on the web | Upper and lower case in the name, or the folder isn't copied in step 3 |

These messages also appear when everything works: `GetClassInAssembly error loading class .<>c`, `CircleComponent not registerd` and the *Not implemented on Web build version* warnings.

## 11. Open points

1. Test input in the browser. `DemoScene` plays and its scripts run, checked on 1 January 2027 in Chrome.
2. Convert shaders generated by the node graph, if the current conversion doesn't cover them.
3. Implement `AssetManagerRuntime` and remove `EDITOR_OVERRIDE_FALLBACK`.
4. Scale the canvas to the window. It is fixed at 1280×720 now, and smaller windows get scrollbars.
5. Replace the hardcoded window title "Stimpi Editor v1.0".

**Related documents:** `Docs/Ideas/MonoWasmRuntime.md` (why this approach was chosen), `Docs/Ideas/EmscriptenEngineTodo.md` (the original porting list), `Prototypes/MonoWasmW0/README.md` (measurements).
