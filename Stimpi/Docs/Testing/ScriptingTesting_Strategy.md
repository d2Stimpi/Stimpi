# Testing the Mono / C# scripting layer

30 December 2026. Companion to [EngineTesting_Strategy.md](EngineTesting_Strategy.md), which covers the engine as a whole. This document covers only C# scripting: correctness, robustness, stress testing and benchmarks.

The suspected bugs in section 3 come from reading the code. None of them has been reproduced yet.

## 1. Approach

**Recommendation: a small engine host that loads a dedicated C# test assembly**, with tests in layers: contract checks, bridge tests, lifecycle tests, then stress tests and benchmarks.

### What to set up first

- **Engine host.** It runs the scene, scripting and physics with a fixed timestep. Fully headless (no window or OpenGL) is the goal, but a `Scene` currently can't be created without loading shaders. Start with the hidden window that `EngineTesting_Strategy.md` has already shown to work.
- **Dedicated `Test-Scripts.dll`.** It holds small scripts with one purpose each, such as `ThrowsInUpdate`, `SpawnsInUpdate` and `AllFieldTypes`. Don't test against `Sandbox-Script`, because game code changes.
- **Observable errors.** Script exceptions currently go to `mono_print_unhandled_exception`, so a test can't see them. Route them through one callback that tests can assert on.
- **One Mono start per process.** Mono can't be reliably restarted after `mono_jit_cleanup`. Give each test a fresh scene, and run tests that may crash in a child process.

## 2. Correctness layers

| Layer | What it checks |
|---|---|
| **Contract** | Every C# `InternalCall` has a C++ registration with a matching signature. A mismatch can silently corrupt memory. All names currently match on both sides; signatures need a check too. |
| **Bridge** | Round trips for each type: `vec2`, `bool`, strings (null, empty, Unicode), arrays, and struct size and layout. |
| **API, written in C#** | `[Test]` methods found by reflection and reported through GoogleTest. This covers most of the API cheaply and exercises the real path. |
| **Lifecycle** | Order of `OnCreate`, `OnUpdate` and collisions; field restore; spawn and destroy; play and stop. |
| **Hot reload** | Fields kept, renamed, removed or retyped; script class deleted; DLL corrupt or half-written. |

The most important rule to test is that **no script mistake can kill the engine**. That covers exceptions in every callback, stale entity IDs, missing components and null arguments.

## 3. First tests: suspected bugs

| Test | Why it is likely to fail | Where |
|---|---|---|
| Spawn an entity inside `OnUpdate` | It inserts into `m_UnorderedEntityInstances` while `OnSceneUpdate` iterates it. A rehash invalidates the iterator. | `ScriptEngine.cpp`, `CreateScriptInstance` |
| Property getter or setter throws | `nullptr` is passed for the exception, so nothing catches it. | `ScriptEngine.cpp`, `ScriptProperty::GetData` / `SetData` |
| Bad asset DLL during reload | A failed load isn't checked before the assembly is used. | `ScriptEngine.cpp`, `ReloadAssetAssembly` |
| Script uses a stale entity ID | Some calls hit `ST_CORE_ASSERT`, which terminates the process when asserts are enabled. Throwing a C# exception would be safer. | `ScriptGlue.cpp`, for example `Entity_HasComponent` |
| Check the result of removing an entity | It always returns `false`. | `ScriptGlue.cpp`, `Entity_Remove` |
| Remove an entity whose script has an order attribute | Removal only checks the unordered set, so the request appears to be ignored. | `ScriptEngine.cpp`, `RemoveEntityScriptInstance` |

## 4. Stress and leak testing

- **Churn.** Spawn and destroy thousands of entities over many frames, and repeat play/stop and reload hundreds of times.
- **Assert on trends.** After warm-up and a forced GC, the handle count, managed heap and process memory should return to a plateau. `GetGCHandleCount`, `GetGCUsedSize` and `ForceGCCollect` already exist. `ScopedGCHandle` bypasses the handle counter, so include it.
- **GC torture.** Run the suite with `MONO_GC_DEBUG=collect-before-allocs`. It is very slow, but it exposes unrooted `MonoObject*` pointers that otherwise crash at random.
- **Seeded random operations.** Mix spawn, destroy, add/remove component, throw, collect and reload. Log the seed so failures can be replayed.
- **AddressSanitizer.** Useful for the C++ side, but try it early, because it can conflict with Mono's own signal and memory handling.

## 5. Benchmarks

Keep these separate from the tests and run them in Release, using something like Google Benchmark.

- **Micro:** empty C++ to C# call, empty C# to C++ call, string call, `GetComponent`, field get/set, instantiation.
- **Macro:** frame time for 100, 1,000 and 10,000 scripts, both empty and realistic; a spawn burst; reload time.
- **Metrics:** median, p95, p99 and maximum frame time, plus **bytes allocated per frame**. GC spikes hurt games more than the average does.
- **Method:** discard JIT warm-up, but record the first-call cost separately. Compare against a stored baseline from the same machine, and flag regressions of roughly 10 to 15% or more.

The results would also show whether replacing `mono_runtime_invoke` with unmanaged thunks for `OnUpdate` is worth it.

## 6. When to run what

| When | What |
|---|---|
| Every build | Contract, bridge, API and lifecycle tests, ideally in seconds |
| Before a merge | Hot reload and short stress runs |
| Nightly or manually | GC torture, long soak runs and benchmarks |

## 7. Order of work

1. Build the engine host, `Test-Scripts.dll` and the exception callback. Prove the setup with the spawn-in-`OnUpdate` test.
2. Add tests for the other suspected bugs in section 3.
3. Add the C# `[Test]` runner and grow API coverage.
4. Add the churn test, then the benchmarks.

The C# tests could later run in the web build too, which would help verify scripting there.
