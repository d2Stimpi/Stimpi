# Testing Stimpi: analysis and recommended direction

26 December 2026, based on branch `dev` around commit `bd7f4da`, plus the local changes.

## 1. Summary

**Recommendation: keep GoogleTest and build three layers on it, in this order.**

1. **Scene tests** that load real scenes into the real engine with a hidden window, run them for a fixed number of steps and check the result. These give Stimpi the most value for the least work.
2. **Unit tests** for the parts that are plain logic: serialization, undo/redo, UUIDs, hierarchy, sorting.
3. **Gameplay tests in C#**, running through the real script engine, plus screenshot comparison for rendering.

All of them should run on every push in GitHub Actions. Sanitizers, performance and long-running tests come later.

This order differs from the usual advice to start with many unit tests. The reason is Stimpi's design: a `Scene` cannot be created without loading shaders, and engine services are reached through singletons. Isolating classes would need refactoring first, while testing whole scenes works today.

**I tried it.** A small test program, built outside the repo and linked to the current `Stimpi.dll` without any engine change, gave these results:

| Test | Result |
|---|---|
| Start the engine with a hidden window | About 1 second |
| Simulate 600 steps (10 s of game time), scripts off | 10 to 110 ms, depending on the scene |
| Simulate 600 steps of DemoScene with scripts | About 0.8 s |
| Capture a DemoScene frame, twice in one run and again in a second run | All pixel-identical |
| Save, load and save again, 4 scenes | 3 pass. **DemoScene fails**: animations change order in the file |
| Simulate twice and compare, 4 scenes, scripts off | 2 pass. 2 fail **only** because entities without a saved UUID get a random one |
| Simulate DemoScene twice with scripts | **Fails**: enemies end up in different places |

**Fix first:** the existing `Testing` project does not compile, and its `main` returns 1 whether the tests pass or fail. No automated testing is possible until both are fixed (section 3).

## 2. How other engines test

| Engine | Framework | What is worth copying |
|---|---|---|
| **Unreal** | Own Automation Framework; Catch2 for Low-Level Tests | Two tiers: small, fast test programs for low-level code, and tests inside the running engine for features. One test body can run over many inputs, such as every map. Screenshots are compared with an approved "ground truth". [1][2][3] |
| **Unity** | NUnit-based Test Framework | *Edit mode* tests run without starting the game; *Play mode* tests run over many frames as coroutines. Separate packages cover image comparison and performance. [4][5][6] |
| **Godot** | doctest, compiled into the engine | `godot --headless --test`. Tests tagged `[SceneTree]` get a mock rendering server. Linux CI runs the unit tests in every build variant, including those with address, undefined-behaviour and thread sanitizers. [7][8] |
| **Bevy** | Rust's built-in tests | Tests build an app with a minimal plugin set and no window. Example programs run for a fixed number of frames in CI, and their screenshots are compared with the previous run. [9][10] |
| **O3DE** | GoogleTest and pytest | Tests are divided by *when they run*: Smoke (10 min limit) and Main (20 min) block a merge; Periodic and Benchmark run nightly; Sandbox holds flaky tests for a short time. [11] |
| **Box2D** | Own unit tests | A falling-hinges scene must reach sleep at an exact step with an exact hash of all transforms, on several compilers and CPUs, for every pull request. [12] |
| **Factorio** | Not stated | Each integration test builds a small map, runs it and compares a CRC. A heavy mode saves and reloads the game every tick. Tests run after each commit. [13][14] |
| **Sea of Thieves** (Rare) | Unreal's framework, extended | Around 10,000 tests, 90% of them unit tests. A core set runs before every check-in, longer ones periodically. They credit it with a very low bug count and over 100 releases in 2 years. [15] |

The Rare figures come from a copy of the studio's slides on a third-party site. They are the studio's own claims.

**What they have in common:**

- **Several layers.** Many small tests, fewer large ones. No engine relies on one type.
- **Tests can run without a visible game**, using mock or minimal services.
- **Controlled time and randomness**, so a failure can be repeated.
- **A quick set blocks merging; slow tests run on a schedule.**
- **Approved results** (images, hashes, files) stand in for checks that are hard to write by hand.

Stimpi's closest models are **Factorio** (small scenes and state comparison), **Godot** (one C++ engine that tests itself) and **Unity** (gameplay tests in C#).

## 3. Where Stimpi stands today

### What blocks testing now

| Problem | Where | Consequence |
|---|---|---|
| `Testing` does not compile | `CmdStackTest.cpp:27, 36`, `EntitySortingTest.cpp:22, 40, 108` | The tests use code that has since been removed or changed: `Scene::GetEntitySorter`, `EntitySortData`, `CommandStack::Pop`, the old `EntityCommand::Create` |
| `main` ignores the test result and always returns 1 | `Testing/src/main.cpp` | A script or CI cannot tell pass from fail |
| Only 4 tests, one of them empty | `Testing/src` | Almost nothing is covered, and nobody noticed when the project stopped compiling |
| No CI | No `.github` folder | Nothing runs unless someone remembers |

### What makes testing easy

- **Time is already a parameter.** `Scene::OnUpdate(ts)` takes the timestep, and `Scene::OnSceneStep()` always uses 1/60 s. Tests don't depend on the clock.
- **Scenes, prefabs and animations are YAML text**, so test data is readable and results can be compared as text.
- **Rendering goes to a `FrameBuffer`**, which can be read back without showing a window.
- **`InputManager::AddEvent` accepts events from code**, so a test can press keys.
- **`Stimpi.dll` is separate from the editor**, so tests link to the same engine that ships.
- **A recursive clone has almost every dependency**, including the Mono, SDL2 and yaml-cpp binaries, which makes hosted CI realistic. Two things are missing: `Sandbox-Script.dll` is git-ignored, so CI must build it, and the Box2D submodule has a change to its `premake5.lua` that is not committed.

### What makes testing hard

| Obstacle | Where | What it affects | Suggested change |
|---|---|---|---|
| A `Scene` loads two shaders and registers custom ones when created | `Scene.cpp:84-93` | No scene without OpenGL | Later: a null render backend (4.6) |
| Services are singletons | Throughout | State leaks from one test to the next | Reset in the fixture; start a new process per group |
| UUIDs come from a random seed | `UUID.cpp:8-9` | Results that contain new UUIDs always differ | Add `UUID::SetSeed()` |
| Scripts use `new Random()` | `Enemy.cs:19`, `Explosion.cs:22` | Gameplay is not repeatable | Provide a seedable `Stimpi.Random` |
| Scripts without a priority run in `unordered_map` order | `ScriptEngine.cpp:286, 931` | Order is undefined, and spawning during the loop is unsafe | Use a container that keeps order |
| The game uses the measured frame time | `Application.cpp:115` | Physics depends on frame rate | Fixed step with an accumulator |
| Play and Step run in a different order | `Scene.cpp:149-168` and `291-308` | Play runs physics before scripts, Step runs scripts before physics. Tests using `OnSceneStep` don't exercise exactly what the player gets | Use one shared function |
| `ST_CORE_ASSERT(x)` fires when `x` is **true** and ends the process | `Log.h:95` | One failure stops the whole test run | Make the failure handler replaceable |
| Some classes are not exported from the DLL (`SceneSerializer`, `AssetManager`, `RenderAPI`) | Their headers | Tests can't call them directly | Go through `SceneManager`, or add `ST_API` where needed |
| The project file has an absolute path | `Sandbox.d2sproj:4` | Breaks in any other folder, including CI | Resolve relative to the project file |

The frame-rate and script-order items are engine problems as well as testing problems. Fixing them improves the engine for players too.

## 4. The approaches in detail

Overview first. *Value* and *effort* are my estimates for Stimpi specifically.

| | Approach | Value | Effort | When |
|---|---|---|---|---|
| 4.1 | Unit tests | High | Low | Phase 1 |
| 4.2 | Scene (integration) tests | **Very high** | Low | Phase 1 |
| 4.3 | Serialization round trips | **Very high** | Low | Phase 1 |
| 4.4 | Script bridge and C# gameplay tests | **Very high** | Medium | Phase 2 |
| 4.5 | Determinism and replay | High | Medium | Phase 2 |
| 4.6 | Rendering tests | High | Medium | Phase 3 |
| 4.7 | Sanitizers and static analysis | High | Low to medium | Phase 3 |
| 4.8 | Performance and soak tests | Medium | Medium | Phase 4 |
| 4.9 | Editor UI tests | Medium | High | Phase 4 |
| 4.10 | Fuzzing | Low for now | Medium | Later |
| 4.11 | Web build tests | Medium | Medium | Phase 4 |

### 4.1 Unit tests

**What it is.** A test of one class or function, with no window, files or scripts. It takes microseconds to milliseconds.

**Benefits.** A failure points at the exact function. The tests are fast enough to run on every build, and they document how the class should behave.

**Limits.** They don't find problems between systems, which is where most engine bugs are.

**Good candidates in Stimpi:** `CommandStack` and `EntityCommand` (undo, then redo, returns the same value), `UUID`, `FilePath`, YAML conversions for vectors and handles, `Timestep` unit conversion, camera matrices, animation frame selection.

```cpp
TEST(Timestep, ConvertsToSeconds)
{
    Timestep ts(500.0f);                    // milliseconds
    EXPECT_FLOAT_EQ(0.5f, (float)ts);       // the cast gives seconds
    EXPECT_FLOAT_EQ(500.0f, ts.GetMilliseconds());
}
```

**Steps**

1. Repair or delete the four old tests so the project compiles.
2. Add a second project, `UnitTests`, whose `main` starts nothing except the log. If a test needs a window, it belongs in the other project.
3. Write tests for the classes above. After that, add them when you change a class rather than trying to cover everything.

**Which framework?** Stay with GoogleTest.

| | GoogleTest | doctest | Catch2 |
|---|---|---|---|
| Already in the repo | **Yes** | No | No |
| Mocks included | **Yes** (GoogleMock) | No | No |
| Same test over many inputs | **`TEST_P`** | Limited | Generators |
| Used by | O3DE, some Unreal tests | Godot | Unreal Low-Level Tests |
| Main advantage | Features, XML reports, sharding | Very fast to compile | Readable sections |

doctest's advantage is compile time, which doesn't matter at this size. Changing would cost work and gain nothing.

### 4.2 Scene (integration) tests

**What it is.** Start the real engine once, then for each test load or build a scene, press Play, run N steps and check the state. This is Factorio's approach and Unity's Play mode.

**Benefits.** One short test covers ECS, physics, assets, scripts and serialization together. It needs no refactoring. Each scene that ever broke can become a permanent test.

**Limits.** A failure says that something is wrong, not where. Tests share singletons, so a careless test can affect the next one.

```cpp
TEST_F(SceneTest, BoxFallsUntilItHitsTheFloor)
{
    LoadScene("Tests/FallingBox.d2s");
    Play();
    Step(120);      // 2 seconds

    auto& box = Find("Box").GetComponent<QuadComponent>();
    EXPECT_NEAR(1.0f, box.m_Position.y, 0.05f);
}
```

`LoadScene`, `Play`, `Step` and `Find` are small fixture helpers you would write around `SceneManager` and `Scene`. The appendix has a complete program that compiles and runs.

**Steps**

1. Rename the current project's role to "engine tests". Fix `main`: hide the window, return the result of `RUN_ALL_TESTS()`.
2. Write a `SceneTest` fixture that creates a new scene in `SetUp` and calls `OnSceneStop` in `TearDown`.
3. Create `assets/scenes/Tests/` with very small scenes, one behaviour each. Don't test with `DemoScene` only: it changes whenever the game does.
4. Add a smoke test that loads **every** scene in `assets/scenes`, plays 60 steps and stops. Use `TEST_P`, so a new scene file is one more line.
5. Run with `--gtest_shuffle` regularly. It exposes tests that depend on each other.

### 4.3 Serialization round trips

**What it is.** Load a file, save it, load that, save again. The two saved files must match. The same idea applies to copying: entity → copy, entity → prefab → entity.

**Benefits.** Losing a user's work is the worst thing an editor can do. Adding a component to Stimpi touches about 10 files, and forgetting one gives no error; a round-trip test finds it. One test body covers every scene, prefab and animation.

**What it already found.** DemoScene changes each time it is saved, because `AnimatedSpriteComponent::m_Animations` is an `unordered_map` (`Component.h:519`) written in iteration order. No data is lost, but every save produces false differences in git. Writing the entries sorted by name fixes it.

**Limit.** A field missing from *both* save and load passes. Therefore also write one test per component that sets every field to a non-default value and checks each one after loading.

**Steps**

1. Add the round-trip test from the appendix over all scenes, then prefabs and animations.
2. Fix the map order.
3. Add the per-component "all fields" test, and add a line for it to the `add-component` skill's checklist.
4. Keep a few **old** scene files permanently. Loading them proves that new engine versions still open old projects.

### 4.4 Script bridge and C# gameplay tests

**What it is.** Three levels:

1. **Contract test.** Every `extern` method in `InternalCalls.cs` must have a registered C++ function with the same name and compatible parameters.
2. **API test.** A C# script calls each API function and checks the effect.
3. **Gameplay test.** A C# script acts as the test: it spawns a player, simulates input, waits and checks.

**Benefits.** The bridge has 87 calls and nothing checks them at build time. A wrong name fails when the call is first used, and a wrong parameter type silently passes garbage. `ScriptEngine_Analysis.md` (H4) listed three such errors. All three are now corrected, but nothing stops the next one. Writing gameplay tests in C# also tests the API the way a game uses it.

```csharp
class DamageTest : TestScript       // proposed base class
{
    protected override IEnumerator Run()
    {
        var enemy = Spawn("Enemy");
        Hit(enemy, 10);
        yield return Steps(5);
        Assert.AreEqual(90, enemy.Health);
    }
}
```

**Steps**

1. Contract test, names: at startup, use reflection to list the methods marked `InternalCall`, and compare them with a list that `ST_ADD_INTERNAL_CALL` fills in. Half a page of code.
2. Contract test, types: compare parameter types as well. This needs a small table that maps C++ types to C# types.
3. Add a C# test assembly with an `Assert` class. It reports failures to C++ through one new internal call, and a GoogleTest case turns them into normal test failures.
4. Add the coroutine-style `Run()` helper once simple tests work.
5. Turn known script bugs into the first tests: `Entity.Instantiate` calling `OnCreate` before fields are restored, and the inspector's script class change (both in `KnownBugList.md`).
6. Test hot reload: change a field value, reload the assembly, check that the value is kept.

Run the set on both the `x64` and `x64-NoDomain` platforms. The second one is the path the web build uses.

### 4.5 Determinism and replay

**What it is.** The same start and the same input always give the same result. A test runs a scene twice and compares the state, or compares it with a stored hash. *Replay* records a player's input and plays it back as a test.

**Benefits.** Failures can be repeated, which makes every other test type reliable. A recorded bug becomes a regression test. It is also the base for replays or networked play later.

**Current state.** Without scripts, the simulation is already repeatable: apart from random UUIDs, the results matched, in the same process and in two separate ones. With scripts it is not. The likely causes are `new Random()` in `Enemy.cs` and the undefined script order. I did not test which one contributes how much.

**Steps**

1. Add `UUID::SetSeed()` and a seedable `Stimpi.Random` for scripts. Seed both in the test fixture.
2. Run scripts in a defined order.
3. Give the game loop a fixed step:

```cpp
m_Accumulator += std::min(frameTime, 0.25f);    // limit after a long pause
while (m_Accumulator >= FIXED_STEP)
{
    scene->Step(FIXED_STEP);                    // physics and scripts, one shared order
    m_Accumulator -= FIXED_STEP;
}
```

4. Add a `Scene::StateHash()` over transforms and velocities, sorted by UUID. Use it for "run twice" tests first.
5. Record input as a list of (step number, event) and play it back through `InputManager::AddEvent`.

**Limits.** Fixed steps change how movement feels and usually need position interpolation for smooth rendering, so do it as its own change. Don't promise identical results between Windows and the web build: Box2D needed its own math functions and special compiler settings for that [12], and that work is in a newer version than the C++ API Stimpi uses. Compare runs of the same build only.

### 4.6 Rendering tests

Two methods that find different problems.

**A. Image comparison (golden images).** Render a frame, compare it with an approved image, and save the difference as a picture when it fails. Unity, Unreal and Bevy all do this.

- *Benefits:* finds broken shaders, sorting, blending and texture coordinates, which are nearly impossible to check any other way. It worked in my trial: the captured DemoScene frame was correct and identical between runs.
- *Limits:* different GPUs and drivers give slightly different pixels. Unity handles this with separate reference images per platform and graphics API, plus an adjustable tolerance [5].

**B. A recording render backend.** Add a second implementation of `RenderAPI` that draws nothing and records calls. Tests then check facts such as "100 sprites with one texture make 1 draw call".

- *Benefits:* no GPU, exact results, and it catches lost batching, which looks correct on screen but is slow. It also allows scenes without a window.
- *Limits:* says nothing about how the picture looks. It is more work than it first seems, because `Shader`, `Texture`, `FrameBuffer`, `BufferObject` and `VertexArrayObject` need a null version too.

**Recommendation:** start with A, using small scenes (sprites, sorting layers, circles, a custom shader). For batching, use the existing `Renderer2D::GetFrameDrawCallCount()` before building B.

**Steps**

1. Add a `FrameBuffer` readback with `glReadPixels`.
2. Compare with a tolerance. A starting point: a pixel differs if any channel is off by more than 2, and the test fails if more than 0.1% of pixels differ. Tune it on real results.
3. On failure, write `actual.png`, `expected.png` and `diff.png`.
4. Update approved images only with an explicit flag, and review them in git like code.
5. In CI, use Mesa's software renderer (llvmpipe) by placing its `opengl32.dll` next to the executable [16]. Every machine then draws the same way. Make the approved images with it too.

### 4.7 Sanitizers and static analysis

**What it is.** AddressSanitizer (ASan) is a compiler option that stops the program at the exact line of a memory error. Static analysis (`/analyze`, clang-tidy) finds suspicious code without running it.

**Benefits.** No new tests are needed: the existing ones find more. Stimpi's risks fit well, with raw pointers in `EntityCommand` and `RenderAPI`, Box2D user data, and containers changed while they are iterated.

**Steps**

1. Add an `ASan` configuration in `premake5.lua` for the engine and tests:

```lua
filter "configurations:ASan"
    symbols "On"
    editandcontinue "Off"
    buildoptions { "/fsanitize=address", "/MDd" }
    linkoptions { "/INCREMENTAL:NO" }
    -- also remove /RTC and rebuild the precompiled header with the same option
```

2. Run the unit tests with it first, then the scene tests with scripting off, then with scripting on.
3. Turn on `/W4` for the engine only, and fix warnings one folder at a time.

**Limits.** Edit and Continue, incremental linking and `/RTC` must be off [17]. Memory errors inside the prebuilt Mono and yaml-cpp libraries are mostly not detected. **Whether Mono's garbage collector runs cleanly under ASan is not verified**, which is why step 2 leaves scripting for last. MSVC has no thread or undefined-behaviour sanitizer.

### 4.8 Performance and soak tests

**What it is.** A *performance test* measures one operation many times and compares it with a stored value. A *soak test* runs a scene for a long time and watches memory and entity counts.

**Benefits.** Finds slowdowns when they are introduced. Soak tests find leaks and slow growth that short tests never show.

**Limits.** Shared CI machines vary a lot, so time limits there cause false failures.

**Steps**

1. In CI, check **counts** instead of time: draw calls, entities, script instances. They don't vary.
2. Measure time on your own machine: 10,000 sprites, 1,000 bodies, 1,000 scripts. Run several warm-up rounds, then compare medians. Record the results in a CSV file with the commit.
3. Soak test: DemoScene for 100,000 steps, then compare memory at 10% and 100%. At the measured speed this takes a little over 2 minutes in Debug.
4. Load and unload a scene 200 times, and check that memory settles.

### 4.9 Editor UI tests

**What it is.** The Dear ImGui Test Engine lets a test find a widget by its label, click it, type and drag, using simulated input.

**Benefits.** Covers workflows that no other layer reaches: create an entity, change a value, undo, save.

**Limits.** UI tests need the most upkeep, since they break when labels or layout change. The library has its own licence: free for individuals, open source and small companies, paid for larger ones [18]. Its version must match Dear ImGui, and Stimpi's is `1.89.8 WIP`.

**Recommendation.** Move editor logic out of the panels first and test it directly; `CommandStack` is a good example. Then add about five UI tests for the main workflows, not more.

### 4.10 Fuzzing

**What it is.** A tool generates millions of damaged inputs and looks for crashes. The target would be scene and prefab loading.

**Value for Stimpi.** Low while you create all project files yourself. It becomes useful if players can load levels made by others. MSVC's `/fsanitize=fuzzer` is still marked experimental.

**Cheaper alternative now:** a folder of about 20 hand-damaged files (missing key, wrong type, unknown script class, cut off halfway). Each must give a logged error and no crash.

### 4.11 Web build tests

**What it is.** Open the web build in headless Chrome, load DemoScene, press Play, take a screenshot, and fail on any console error. I used this method when testing the presentation's live demo, and it worked.

**Benefits.** The web build differs in script loading, main loop, and OpenGL ES, so desktop tests can't cover it.

**Steps.** One smoke test is enough. Run it nightly, not on each push, because the Emscripten build is slow.

## 5. Recommended structure

<svg viewBox="0 0 680 300" width="100%" xmlns="http://www.w3.org/2000/svg" font-family="Segoe UI, sans-serif" font-size="13">
<g stroke="#fff" stroke-width="2">
<rect x="150" y="10" width="140" height="48" fill="#8a5a9e"/><rect x="110" y="66" width="220" height="48" fill="#3f7fb5"/><rect x="70" y="122" width="300" height="48" fill="#2f8f83"/><rect x="30" y="178" width="380" height="48" fill="#4d8b3d"/></g>
<g fill="#fff" text-anchor="middle" font-weight="600"><text x="220" y="39">Editor UI, web</text><text x="220" y="95">Golden images</text><text x="220" y="151">C# gameplay tests</text><text x="220" y="207">Scene and round-trip tests</text></g>
<rect x="30" y="234" width="380" height="48" fill="#5c6670"/><text x="220" y="263" fill="#fff" text-anchor="middle" font-weight="600">Unit tests</text>
<g fill="#333"><text x="430" y="39">About 5 tests, nightly</text><text x="430" y="95">10 to 20 small scenes, every push</text><text x="430" y="151">One per game rule or API area</text><text x="430" y="207">Every scene, prefab and fixed bug</text><text x="430" y="263">Grows with every class you change</text></g>
</svg>

**Projects**

| Project | Starts | Contains |
|---|---|---|
| `UnitTests` (new) | Log only | 4.1 |
| `Testing` (existing) | Hidden window, OpenGL, project, Mono | 4.2 to 4.6 |
| `Sandbox-Tests` (new, C#) | Loaded by `Testing` | C# gameplay tests |

**When each set runs** (O3DE's model, sized for one developer)

| Set | When | Limit | Contents |
|---|---|---|---|
| **Smoke** | Every build on your machine | 30 s | Unit tests, load every scene |
| **Main** | Every push; must pass before merging to `main` | 10 min, build included | All of 4.1 to 4.6 |
| **Nightly** | Scheduled | 1 hour | ASan, soak, `x64-NoDomain`, web, shuffled and repeated runs |

Select sets by test name, for example `--gtest_filter=Smoke*`.

**CI.** A starting point for `.github/workflows/tests.yml`. I have not run it:

```yaml
on: [push, pull_request]
jobs:
  test:
    runs-on: windows-2022
    timeout-minutes: 30
    steps:
      - uses: actions/checkout@v4
        with: { submodules: recursive }
      - uses: microsoft/setup-msbuild@v2
      - name: Build
        working-directory: Stimpi
        run: |
          .\premake5.exe vs2022
          msbuild Stimpi.sln /restore /m "/t:Tests\Testing;Scripting\Stimpi-ScriptCore;Scripting\Sandbox-Script" /p:Configuration=Debug /p:Platform=x64
      # Add here: copy Mesa's opengl32.dll next to Testing.exe
      - name: Test
        working-directory: Stimpi/Testing
        run: ..\bin\Debug-x64-x86_64\Testing\Testing.exe --gtest_output=xml:results.xml
      - uses: actions/upload-artifact@v4
        if: always()
        with: { name: results, path: Stimpi/Testing/results.xml }
```

Expect these problems on the first run: the absolute `ProjectDir`, the missing OpenGL driver on hosted machines, and files or changes that exist only on your computer, such as the Box2D one in section 3. Building a fresh clone in a new folder finds the last kind before CI does.

**Three rules that keep it working**

1. **Every fixed bug gets a test that failed before the fix.** This is the most useful rule for a small project: tests collect where the bugs are.
2. **A test that sometimes fails is fixed or removed within a week.** Otherwise people stop trusting the results.
3. **`main` is always green.** A red result means stop and fix.

Don't set a coverage target. Coverage is useful for finding untested areas; OpenCppCoverage is a free tool for it on Windows.

## 6. Roadmap

Durations are left out, because they depend on how much time you have. Each phase is useful even if you stop after it.

### Phase 1: Tests that run and mean something

1. Make `Testing` compile, and return the real result from `main`.
2. Hide the window.
3. Add the `SceneTest` fixture, the "load every scene" smoke test and the round-trip tests.
4. Add `UUID::SetSeed()`, and sort the animations when saving.
5. Make `ProjectDir` relative, and commit the Box2D submodule change. Build a fresh clone once, then add the CI workflow with Mesa.

**Done when** a push that breaks scene loading shows a red mark on GitHub.

### Phase 2: Scripts and repeatable gameplay

1. Script bridge contract test (names, then types).
2. C# test assembly and `Assert`.
3. Defined script order and a seedable `Random`.
4. Fixed timestep in the game loop, shared by Play and Step.
5. Tests for each entry in `KnownBugList.md`, and for the open findings in `ScriptEngine_Analysis.md`.

**Done when** DemoScene with scripts gives the same result twice, and a wrong internal-call name fails a test.

### Phase 3: Rendering and memory safety

1. Golden images for 10 to 20 small scenes.
2. ASan configuration, running nightly.
3. A replaceable assert handler, so one failure doesn't end the run.
4. `/W4` on the engine.

**Done when** a deliberately broken shader and a deliberate use-after-free are both caught.

### Phase 4: Production readiness

1. Soak test and performance history.
2. Web smoke test.
3. A few editor workflow tests.
4. Tests of the *exported* game. Today the runtime uses the editor's asset manager because `AssetManagerRuntime` is unfinished, so the path a released game should use can't be tested yet.

**Done when** a release is a green nightly run and a short manual check.

### If you only do five things

1. Fix `Testing` and its return value.
2. Load and play every scene in one test.
3. Round-trip every scene and prefab.
4. Check the script bridge automatically.
5. Run it all on every push.

## 7. What was checked, and what was not

**Checked by running it** (Debug x64, one Windows PC with a GPU): the `Testing` build failure, all results in section 1, and the appendix program.

**Read in the code, not run:** the obstacles in section 3, including the different order of Play and Step.

**Not verified:** the CI workflow, Mesa with Stimpi, ASan with Mono, the ImGui Test Engine with this ImGui version, and the examples marked as proposed.

**About the sources:** engine details come from official documentation and developer blogs where possible. The Rare figures are from a copy on a third-party site.

## Appendix: a working test program

This compiled and ran against the current `Stimpi.dll`. Working directory: `Stimpi/Testing`. The first argument is a folder for output files. It is a good starting point for the new `main.cpp`.

Of its 6 tests, 4 pass and 2 fail, for the reasons in section 1: the DemoScene round trip (animation order) and the PhysicsTest simulation (random UUIDs).

```cpp
#include "stpch.h"
#include <gtest/gtest.h>
#include <glad/glad.h>

#include "Stimpi/Log.h"
#include "Stimpi/Core/Runtime.h"
#include "Stimpi/Core/WindowManager.h"
#include "Stimpi/Graphics/OpenGL.h"
#include "Stimpi/Graphics/Renderer2D.h"
#include "Stimpi/Scene/ResourceManager.h"
#include "Stimpi/Scene/SceneManager.h"
#include "Stimpi/Scripting/ScriptEngine.h"

using namespace Stimpi;

static std::string s_OutDir;    // folder for files the tests write, never the repo
static const std::string s_Scenes = "../assets/scenes/";

static std::string SaveAndRead(const std::string& name)
{
    std::string path = s_OutDir + "/" + name;
    SceneManager::Instance()->SaveScene(path);
    std::ifstream file(path, std::ios::binary);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

class SceneFiles : public testing::TestWithParam<const char*> {};

// Load, save, load, save: both saved files must be the same
TEST_P(SceneFiles, RoundTrip)
{
    SceneManager::Instance()->LoadScene(s_Scenes + GetParam());
    std::string first = SaveAndRead("first.d2s");
    ASSERT_FALSE(first.empty());

    SceneManager::Instance()->LoadScene(s_OutDir + "/first.d2s");
    EXPECT_EQ(first, SaveAndRead("second.d2s"));
}

static std::string Simulate(const std::string& scenePath, int steps)
{
    SceneManager::Instance()->LoadScene(scenePath);
    auto scene = SceneManager::Instance()->GetActiveSceneRef();
    scene->SetScriptingEnabled(false);
    scene->OnScenePlay();
    for (int i = 0; i < steps; i++)
        scene->OnSceneStep();           // always steps by 1/60 s
    std::string state = SaveAndRead("state.d2s");
    scene->OnSceneStop();
    return state;
}

// The same scene simulated twice must end in the same state
TEST_P(SceneFiles, SimulationIsRepeatable)
{
    std::string path = s_Scenes + GetParam();
    EXPECT_EQ(Simulate(path, 600), Simulate(path, 600));
}

INSTANTIATE_TEST_SUITE_P(All, SceneFiles,
    testing::Values("PhysicsTest.d2s", "PrefabTest.d2s", "Demo/DemoScene.d2s"));

#undef main     // SDL.h renames main
int main(int argc, char** argv)
{
    testing::InitGoogleTest(&argc, argv);
    s_OutDir = argc > 1 ? argv[1] : ".";

    Log::Init();
    Log::Disable();
    SET_EDITOR_RUNTIME_MODE

    std::unique_ptr<Window> window(Window::CreateAppWindow());
    SDL_HideWindow(SDL_GetWindowFromID(window->GetID()));
    GLContext context;
    context.CreateContext(window.get());
    gladLoadGL();
    WindowManager::Instance()->SetActiveWindow(window.get());

    ResourceManager::LoadDefaultProject();
    ScriptEngine::Init();

    int result = RUN_ALL_TESTS();
    ScriptEngine::Shutdown();
    return result;
}
```

## Sources

1. Unreal, [Automation Test Framework](https://dev.epicgames.com/documentation/unreal-engine/automation-test-framework-in-unreal-engine)
2. Unreal, [Low-Level Tests](https://dev.epicgames.com/documentation/en-us/unreal-engine/lowlevel-tests-in-unreal-engine)
3. Unreal, [Screenshot Comparison Tool](https://dev.epicgames.com/documentation/en-us/unreal-engine/screenshot-comparison-tool-in-unreal-engine)
4. Unity, [Edit mode and Play mode tests](https://docs.unity3d.com/Manual/test-framework/edit-mode-vs-play-mode-tests.html)
5. Unity, [Graphics Test Framework](https://docs.unity3d.com/Packages/com.unity.testframework.graphics@8.9/manual/index.html)
6. Unity, [Performance Testing: Measure.Method](https://docs.unity3d.com/Packages/com.unity.test-framework.performance@3.1/manual/measure-method.html)
7. Godot, [Unit testing](https://docs.godotengine.org/en/stable/engine_details/architecture/unit_testing.html)
8. Godot, [Linux CI workflow](https://github.com/godotengine/godot/blob/master/.github/workflows/linux_builds.yml)
9. Bevy, [How to test apps](https://docs.rs/crate/bevy/latest/source/tests/how_to_test_apps.rs)
10. Bevy, [Example runner](https://github.com/TheBevyFlock/bevy-example-runner)
11. O3DE, [Test suites](https://github.com/o3de/sig-testing/blob/main/test_suites.md)
12. Box2D, [Determinism](https://box2d.org/posts/2024/08/determinism/)
13. Factorio, [Friday Facts 60](https://factorio.com/blog/post/fff-60)
14. Factorio, [Friday Facts 315](https://factorio.com/blog/post/fff-315)
15. Rare, [Automated Testing for Multiplayer Game AI (slides, third-party copy)](https://www.sambuz.com/doc/automated-testing-for-multiplayer-game-ai-automated-ppt-presentation-901544)
16. Mesa, [llvmpipe](https://docs.mesa3d.org/llvmpipe.html), and [prebuilt Windows files](https://github.com/pal1000/mesa-dist-win)
17. Microsoft, [AddressSanitizer known issues](https://learn.microsoft.com/en-us/cpp/sanitizers/asan-known-issues)
18. [Dear ImGui Test Engine](https://github.com/ocornut/imgui_test_engine)
