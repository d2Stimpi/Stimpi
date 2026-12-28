# Web scripting: IL converter or Mono runtime

Compares the two designs for running Stimpi's C# scripts in the browser, as of 2026-12-23:

- **Converter:** compile the script DLLs to C++, then to WebAssembly. See [CSharpToCppTranspiler.md](CSharpToCppTranspiler.md).
- **Runtime:** ship Microsoft's Mono WASM runtime and run the DLLs in it. See [MonoWasmRuntime.md](MonoWasmRuntime.md).

## Recommendation

**Start with the runtime, and build the converter only if measurements show it's needed.**

- It reuses the existing Mono glue, so scripts reach the browser with far less new code.
- Its riskiest part can be tested in a small prototype (W0) before committing.
- The web port of the engine is needed for both designs, so that work isn't lost if you switch.

Choose the converter first if you already know that you want **no Mono in any shipped build**, need the smallest possible download, or want to target platforms Mono doesn't support.

## Summary

| | Converter | Runtime |
|---|---|---|
| Script speed | **Best expected** | Lower when interpreted, closer with AOT |
| Download size | **Smallest** | Adds roughly 3 MB compressed before trimming |
| New code to write | A compiler, a GC and ~70 library methods | **Mostly integration** |
| C# and .NET support | Only what you implement | **Nearly everything** |
| Time to first script in the browser | Later | **Earlier** |
| Correctness risk | High: you own the language semantics | **Low: mature runtime** |
| Dependency risk | **Low: you own the tool** | High: Mono on WASM is being replaced |
| Removes Mono from Windows builds | **Yes** | No |
| Web port of the engine | Needed | Needed |

Speed and effort ratings are judgements. Nothing has been benchmarked on Stimpi yet.

## Performance

### Script execution

- **Converter:** scripts become ordinary C++ that Emscripten optimizes together with the engine. Null and bounds checks cost a little.
- **Runtime, interpreted:** the default. Hot paths are compiled while running, but it's the slowest of the three.
- **Runtime, AOT:** Microsoft says this greatly improves performance, at the cost of a larger download and slower startup.

Much of the demo's script work is calls into the engine, so the difference in a real frame may be much smaller than in a pure C# benchmark.

### Calls between C++ and C#

Component properties such as `Quad.Position` are internal calls, and scripts use them every frame.

- **Converter:** a direct C++ function call, which can often be inlined.
- **Runtime:** each call crosses between Mono and C++, and `OnUpdate` goes through `mono_runtime_invoke`. This is probably where the runtime loses most time.

### Garbage collection

- **Converter:** a simple collector you write. It runs between frames, so pauses are predictable, but each one scans every live object.
- **Runtime:** a mature generational collector that handles many short-lived objects well. You have less control over when it runs.

`GetComponent<T>()` creates a new C# object on every call, so allocation matters in both designs.

### Download size

Measured from the official .NET 10.0.0 package, **before trimming** and without the engine:

| Part | Size | Brotli compressed |
|---|---|---|
| Mono runtime (`dotnet.native.wasm`) | 3.0 MB | 1.1 MB |
| Core library (`System.Private.CoreLib.dll`) | 4.9 MB | 1.4 MB |
| Culture data (ICU, optional) | 0.55 MB | 0.17 MB |
| JavaScript loader and the basic libraries scripts use | 0.84 MB | 0.28 MB |
| **Total** | **9.3 MB** | **2.9 MB** |

Trimming would reduce this, and AOT would increase it. The converter ships none of it, only the converted scripts and its own small runtime. For comparison, the script DLLs are about 85 KB uncompressed.

### Startup and memory

The runtime has to start Mono and load assemblies before the first frame, and keeps type data in memory. The converter needs neither.

## Implementation complexity

| Work | Converter | Runtime |
|---|---|---|
| Web port of the engine | Large | Large |
| Separating the engine from Mono | Large: full backend interface and script API | Small: AppDomain use, startup and `CodeGen/` |
| Converting scripts | Large: about 100 opcodes, generics, delegates | None |
| .NET library | Medium: ~70 methods, growing with your scripts | None |
| Garbage collector | Medium, and hard to debug | None, but object pointers held in C++ need review |
| Build setup | Medium | Medium to large: matching .NET and Emscripten versions |
| Testing | Large: semantics, library and GC | Medium: integration and trimming |

The converter needs compiler and runtime knowledge. The runtime option needs toolchain knowledge, and its problems tend to be linking and version mismatches.

## Compatibility

- **Language and library:** with the converter, a script that uses a new .NET method fails to build until you add it. With the runtime, nearly everything works, apart from browser limits such as blocking threads.
- **Behaviour:** both can differ from the editor's Mono. The converter could differ anywhere it has a bug. The runtime uses the .NET 10 library instead of the bundled 4.5 one, so small library differences are possible.
- **Existing DLLs:** both designs use the DLLs you build today.

## Development experience

| | Converter | Runtime |
|---|---|---|
| Rebuilding after a script change | Convert, compile C++ and link | Replace the DLL (interpreted) |
| Debugging in the browser | Through generated C++, mapped back to C# | C# stack traces from the runtime |
| Script errors | You have to implement handling | Normal .NET exceptions |
| Editor hot reload | Unchanged | Unchanged |

## Long-term risk

**Runtime:** Microsoft is moving .NET WebAssembly from Mono to CoreCLR. .NET 11 still ships the Mono package, and .NET 12 is aimed at completing a smooth transition. The engine relies on the Mono embedding API, which may have no replacement. Pinning .NET 10 is supported until November 2028; after that you'd stay on an unsupported version, rewrite the glue, or switch to the converter.

**Converter:** no outside party can break it, but you maintain a compiler, a garbage collector and a library yourself for as long as the engine uses C#.

Godot is a useful warning. Its current documentation still says C# projects in Godot 4 can't be exported to the web, although it showed a prototype in May 2025. Godot's situation differs from Stimpi's, but it shows that integrating .NET into a C++ engine on the web can take a long time.

## How to decide

1. **Do the W0 prototype first.** It answers whether the existing glue works with Mono on WASM, and gives real numbers.
2. **Start the web port of the engine.** Both designs need it.
3. **Then choose:**
   - Prototype works and the numbers are acceptable → continue with the runtime.
   - Prototype fails, or speed or size is unacceptable even with AOT and trimming → build the converter.
   - You want Mono out of the Windows builds too → build the converter, optionally after shipping the runtime version.

If you may switch later, keep Mono-specific code behind a small interface from the start. The converter's backend can then replace it.

## Sources

- [.NET 10 WebAssembly features: AOT, trimming, jiterpreter](https://github.com/dotnet/runtime/blob/v10.0.0/src/mono/wasm/features.md)
- [Native dependencies in .NET WebAssembly](https://learn.microsoft.com/en-us/aspnet/core/blazor/webassembly-native-dependencies)
- [Microsoft's plan to move WebAssembly to CoreCLR](https://github.com/dotnet/runtime/issues/121511)
- [.NET 10 support dates](https://github.com/dotnet/core/blob/main/release-notes/10.0/README.md)
- [Runtime package used for the size measurements (10.0.0)](https://www.nuget.org/packages/Microsoft.NETCore.App.Runtime.Mono.browser-wasm/10.0.0)
- [Godot: exporting for the web](https://docs.godotengine.org/en/stable/tutorials/export/exporting_for_web.html)
- [Godot: web .NET prototype](https://godotengine.org/article/live-from-godotcon-boston-web-dotnet-prototype/)
