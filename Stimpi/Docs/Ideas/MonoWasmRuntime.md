# Web scripting by shipping the .NET/Mono WASM runtime

Plan based on the state of the repo on 2026-12-23. This is the alternative to [CSharpToCppTranspiler.md](CSharpToCppTranspiler.md); see [WebScriptingComparison.md](WebScriptingComparison.md) for the comparison. No code has been changed yet.

## Approach

Compile the engine to WebAssembly and link it with Microsoft's WebAssembly build of Mono. The script DLLs are shipped as they are and run in the browser:

`engine C++` + `Mono for WASM` → Emscripten → one `.wasm` module, which loads `Stimpi-ScriptCore.dll` + `Sandbox-Script.dll` + asset DLLs

By default Mono **interprets** the IL and compiles hot paths while running (the "jiterpreter"). The scripts can also be compiled to WebAssembly ahead of time (AOT) when publishing.

### Why it fits this engine

The engine already embeds Mono, and the official .NET 10 package (`Microsoft.NETCore.App.Runtime.Mono.browser-wasm`) contains a static Mono library and the embedding headers. Checked against `Stimpi/src`:

- All 70 Mono names the engine uses are declared in the package's headers.
- The 87 internal calls in `InternalCalls.cs` and most of `ScriptGlue.cpp` could therefore stay as they are.

### What doesn't carry over

- **AppDomains.** `mono_domain_create_appdomain` still exists but only returns `NULL`, and the unload functions do nothing. `ScriptEngine::LoadAssembly` and `UnloadAssembly` depend on them.
- **Assembly reload.** Without AppDomains, scripts can't be hot-reloaded this way in the browser. The editor keeps its current desktop Mono, so this only affects the web player.
- **The .NET library.** The web build uses the .NET 10 library instead of the bundled `mono/lib/mono/4.5`. The scripts target .NET Framework 4.7.2; the package includes a compatibility `mscorlib.dll`, but this has to be tested.

## Main design decision: who starts the runtime

| Option | How it works | For | Against |
|---|---|---|---|
| **A. Engine hosts Mono** | `main()` starts Mono through the embedding API, as on Windows | Closest to the current code | Startup, library loading, trimming and AOT have to be set up by hand. Not a documented use |
| **B. .NET SDK hosts the engine** | A .NET browser app links the engine as a native library, and both call each other through P/Invoke and callbacks | The documented route, with trimming and AOT included | All 87 internal calls and the callbacks need rewriting |
| **C. Hybrid** | The .NET SDK builds and starts the runtime, then the engine registers its internal calls through the embedding API | Keeps the glue code and gets trimming and AOT | Combines the two in an undocumented way |

**Recommendation:** try C first and fall back to B. The W0 prototype decides.

## Milestones

### W0: Prototype and decision

1. Install the .NET 10 SDK with the `wasm-tools` workload, and Emscripten **3.1.56**. Native code normally has to be built with the same Emscripten version as the runtime.
2. Build a minimal C++ program, without the engine, that runs in the browser, loads a small C# DLL, registers one internal call and invokes `OnUpdate` every frame.
3. Load the existing `Stimpi-ScriptCore.dll` and `Sandbox-Script.dll` in it, to test .NET Framework compatibility.
4. Measure frame cost with the interpreter and with AOT, plus download size and startup time.

**Done when:** one hosting option works in the browser, and the measurements are written down. If none does, or the numbers are unacceptable, stop here and use the converter.

### W1: Prepare the scripting layer

1. Run scripts in the root domain when AppDomains aren't available, and turn off `ReloadAssembly` in those builds.
2. Move `CodeGen/`, which depends on Roslyn, out of `Stimpi-ScriptCore` into an editor-only assembly, so it isn't shipped to the browser.
3. Make Mono startup and assembly loading replaceable per platform. A full `IScriptBackend` isn't needed, because both platforms use Mono.
4. Review the C++ code that holds raw `MonoObject*` pointers across calls into Mono. On WASM the garbage collector can't be relied on to find pointers held only in C++ local variables, so these need GC handles.

**Done when:** the editor and Windows `Runtime` behave as before, and `Runtime` also works with AppDomain use turned off.

### W2: Web engine

The same work as M3 in the converter plan:

1. Add an Emscripten build that links the engine statically and builds yaml-cpp from source, with exception and SIMD settings matching the runtime.
2. Turn the blocking `while (m_Running)` loop into a per-frame callback.
3. Target WebGL2: replace GLAD, and convert the `#version 330 core` shaders to `300 es`, including the generated node-graph shaders.
4. Preload assets into the virtual filesystem, stub `FileWatcher`, and make `ThreadPool` loading work single-threaded.

**Done when:** a scene without scripts renders in the browser.

### W3: First script in the browser

1. Link the engine and the runtime into one module, using the option chosen in W0.
2. Register the internal calls and components, and load the script assemblies.
3. Run `Ball` through its whole lifecycle: create, field loading, update, collisions, stop.

**Done when:** a scene with `Ball` runs in the browser using the same DLL as the Windows build.

### W4: Full demo

1. Load all script assemblies, including the ones in `assets/scripts`.
2. Fix .NET 10 differences the scripts run into.
3. Make sure script exceptions are logged and don't stop the game.
4. Play through the demo, including pooling, prefabs and scene changes.

**Done when:** the demo is playable in the browser with unmodified script DLLs.

### W5: Size and speed

1. Trim unused library code. Classes, fields and methods the engine finds by name must be listed explicitly, or trimming removes them.
2. Compare interpreter and AOT builds on the demo, and choose the default.
3. Leave out culture data (ICU) if the scripts don't need it.
4. Reduce calls between C++ and C# in hot paths, such as reading component properties every frame.
5. Compress the files with Brotli and show a loading screen.

**Done when:** the demo meets agreed limits for frame time, GC pauses, download size and startup time.

### W6: Verification and production quality

1. **Parity tests:** run the same DLL on Windows and in a headless browser with recorded input, a fixed timestep and seeded random numbers, and compare entity state.
2. **API tests:** call every internal call in both builds.
3. **Trimming tests:** run the full suite on the trimmed build, because missing members only show up at runtime.
4. **Soak test:** play for a long time and check that memory and the GC handle count stay stable.
5. **Build integration:** an editor "Build → Web" command, with pinned .NET and Emscripten versions.
6. **Documentation:** setup, supported .NET features, and how to upgrade the runtime.

**Done when:** one command produces the web build from a clean checkout, and the suite passes in CI.

## Order

`W0 → (W1 and W2 in parallel) → W3 → W4 → W5 → W6`

## Main risks

| Risk | Mitigation |
|---|---|
| **The runtime is changing.** Microsoft is moving .NET WebAssembly from Mono to CoreCLR, with .NET 12 aimed at a smooth transition. The Mono embedding API may have no replacement | Pin .NET 10, which is supported until November 2028. Keep Mono code in one place |
| The chosen hosting option isn't documented | W0 proves it before other work. Option B is the documented fallback |
| Interpreted scripts are too slow | Measure in W0, and use AOT if needed |
| Raw object pointers cause rare crashes | W1 review, and frequent forced collections in tests |
| Trimming removes something the engine looks up by name | Explicit keep list, and tests on the trimmed build |
| Emscripten 3.1.56 is old (.NET 11 already uses 6.0.2) | Keep the engine's web code free of version-specific features |

## Sources

- [Native dependencies in .NET WebAssembly](https://learn.microsoft.com/en-us/aspnet/core/blazor/webassembly-native-dependencies)
- [.NET 10 WebAssembly features: AOT, trimming, jiterpreter, memory](https://github.com/dotnet/runtime/blob/v10.0.0/src/mono/wasm/features.md)
- [AppDomain stubs in the .NET 10 Mono source](https://github.com/dotnet/runtime/blob/v10.0.0/src/mono/mono/metadata/external-only.c)
- [Emscripten version used by .NET 10](https://github.com/dotnet/runtime/blob/v10.0.0/src/mono/browser/emscripten-version.txt)
- [Microsoft's plan to move WebAssembly to CoreCLR](https://github.com/dotnet/runtime/issues/121511)
- [.NET 10 support dates](https://github.com/dotnet/core/blob/main/release-notes/10.0/README.md)
- [Runtime package inspected for this plan (10.0.0)](https://www.nuget.org/packages/Microsoft.NETCore.App.Runtime.Mono.browser-wasm/10.0.0)
