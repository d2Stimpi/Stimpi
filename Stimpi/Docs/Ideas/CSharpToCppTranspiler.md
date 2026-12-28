# Script converter: .NET IL to C++ to WebAssembly

Plan based on the state of the repo on 2026-12-23. It replaces the earlier version, which converted C# source code. No code has been changed yet.

## Approach

Convert the **compiled script assemblies** instead of the C# source:

`Stimpi-ScriptCore.dll` + `Sandbox-Script.dll` + asset DLLs → `Stimpi-IL2CPP` → C++ → MSVC (Windows) or Emscripten (WebAssembly)

`Stimpi-IL2CPP` is a working name for a separate C# console tool that reads assemblies with Mono.Cecil. Mono stays in the editor for fast iteration and hot reload. Shipped native and web builds use the generated C++.

### What gets simpler

- The C# compiler has already lowered lambdas, `foreach`, properties and string interpolation into plain classes and calls.
- The input is small and well defined. `Sandbox-Script.dll` and `Stimpi-ScriptCore.dll` (without `CodeGen/`) use only about 100 distinct opcodes between them.
- Evaluation order is explicit in IL, so it doesn't have to be reconstructed.
- The `Entity` and component API in `Stimpi-ScriptCore` is converted like any other code, instead of being rewritten by hand in C++.

### What stays hard

- **.NET library code.** The scripts call about 70 library methods (`List`, `Dictionary`, `HashSet`, `String`, `Math`, `Console`, `Random`, some LINQ and reflection). They need a C++ implementation.
- **Garbage collection and generics.** Both have to be handled by the converter and its runtime.
- **The web port of the engine.** This change doesn't affect it, and it's now the largest risk.
- **Readability.** The generated C++ will be hard to read, so debugging relies on mapping back to the C# source.

## Milestones

### M0: Decisions and baseline

1. List the supported opcodes and library methods. Anything else fails the build, naming the method and C# source line.
2. Implement the ~70 library methods by hand in C++, rather than converting Mono's 4.6 MB `mscorlib.dll`.
3. Use a mark-and-sweep GC that runs only between frames, when no script references are on the stack. WASM can't easily scan the stack for roots, and reference counting leaks on cycles.
4. Define behaviour for null access, array bounds, integer overflow and static lifetime. Null needs explicit checks, because reading address 0 in WASM doesn't trap.
5. Fix the script lifecycle bugs in `KnownBugList.md` first, so they don't have to be reproduced.

**Done when:** the lists are written, and every opcode and library call in the script assemblies is marked supported or rejected.

### M1: Separate the engine from Mono

1. Extract the logic in `ScriptGlue.cpp` into a plain C++ `ScriptAPI`, leaving the Mono glue as thin wrappers.
2. Put an `IScriptBackend` interface behind `ScriptEngine` for creating instances, lifecycle and collision callbacks, field access and script ordering.
3. Move the existing code into `MonoScriptBackend`, and add a build option that excludes Mono.
4. Move `CodeGen/`, which depends on Roslyn, out of `Stimpi-ScriptCore` into an editor-only assembly.

**Done when:** the editor behaves as before, and `Runtime` opens a scene without linking Mono.

### M2: First script end to end

1. Build the converter pipeline: load assemblies → find reachable code → turn stack operations into typed temporaries → emit C++.
2. Bind each `extern` method in `InternalCalls` to its `ScriptAPI` function.
3. Emit type, field and attribute tables, used for scene loading, `[SerializeField]`, `[ScriptOrder]` and type checks such as `As<T>`.
4. Build `NativeScriptBackend` and the C++ runtime: objects, strings, arrays, GC and the first library methods.

**Done when:** converted `Ball` runs in `Runtime` on Windows, and script fields load from an existing `.d2s` scene.

### M3: Web engine, in parallel with M2

1. Add an Emscripten build that links the engine statically and builds yaml-cpp from source.
2. Turn the blocking `while (m_Running)` loop into a per-frame callback.
3. Target WebGL2: replace GLAD, and convert the `#version 330 core` shaders to `300 es`, including the generated node-graph shaders.
4. Preload assets into the virtual filesystem, stub `FileWatcher`, and make `ThreadPool` loading work single-threaded.

**Done when:** a scene without scripts renders in the browser, then one with converted `Ball`.

### M4: Full coverage

1. Remaining opcodes, including boxing, `switch` and `constrained.` calls.
2. Virtual and interface calls, and delegates.
3. Generics, with one C++ copy per instantiation used.
4. `finally` blocks, which `foreach` produces, and a policy for `throw`.
5. The remaining library methods.

**Done when:** every script assembly converts unedited, and the demo is playable on Windows and in the browser.

### M5: Verification, starting during M2

1. **Behaviour tests:** run the same DLL under Mono, native and WASM, and compare output.
2. **Opcode tests:** small methods covering each supported opcode and library method, plus rejected input.
3. **Gameplay parity:** replay recorded input with a fixed timestep and seeded random numbers, and compare entity state per frame with a float tolerance.
4. **API parity:** fail the build if an `InternalCalls` method has no `ScriptAPI` binding.
5. Run AddressSanitizer, and a GC stress mode that collects every frame.

**Done when:** all three targets pass the same suite in CI, with headless-browser runs for WASM.

### M6: Production quality

1. **Build integration:** an editor "Build → Windows / Web" command, with incremental conversion and deterministic output.
2. **Debugging:** `#line` directives generated from the PDBs, so errors and breakpoints point to the C# source.
3. **Failure handling:** a script error logs its C# location and disables that script instead of crashing the game.
4. **Performance:** budgets for frame time, GC pauses, `.wasm` size and load time, checked in CI.
5. **Compatibility:** version the converter against the C++ runtime, and reject mismatches.
6. **Documentation:** supported opcodes and library methods, how to add an API call, and an updated `add-component` skill.

**Done when:** one command builds both targets from a clean checkout, and a long soak test shows no crashes or memory growth.

## Order and main risks

`M0 → M1 → (M2 and M3 in parallel) → M4 → M5 → M6`

| Risk | Mitigation |
|---|---|
| The web port takes longer than expected | Prove it in M3, before full coverage |
| Library methods behave differently from .NET | Compare against Mono from M2 onward |
| Scripts start using unsupported library code | The build fails with the C# location |
| GC bugs corrupt memory | GC stress mode and AddressSanitizer |
| The Mono and native backends drift apart | Shared `ScriptAPI` and the API parity check |

## Open question

Is the goal mainly web support, or removing Mono from all shipped builds?

If only the web matters, compare this plan with shipping a .NET/Mono WASM runtime. That avoids the converter, but adds download size and probably runs scripts slower. Only M3, the web port, is needed in full either way, so it's safe to start on. The runtime option needs just part of M1: moving `CodeGen/` out of `Stimpi-ScriptCore` and handling AppDomains. See [WebScriptingComparison.md](WebScriptingComparison.md).
