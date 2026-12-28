# TODO: compile the core engine (Stimpi) with Emscripten

This is the compile part of W2 in [MonoWasmRuntime.md](MonoWasmRuntime.md). Paths are relative to `Stimpi/src/Stimpi/` unless they start with another folder. Line numbers are from 2026-12-26.

**How this list was made:** a temporary copy of the engine was compiled with .NET's Emscripten 3.1.56 and patched until nothing failed. With the fixes in steps 1-3, all 82 engine `.cpp` files (without `Platform/Windows/`) passed a syntax check.

**Not covered by that check:** linking, running, and the web version of SDL2. The Windows headers were replaced by stand-ins, and the SDL2 headers were the Windows ones from `vendor/`.

## Summary

| Step | What | Size |
|---|---|---|
| 1 | Portable C++ fixes | Small, about 10 one-line changes |
| 2 | Separate the Windows-only code | Medium |
| 3 | Mono headers and OpenGL headers | Small |
| 4 | SDL2 for the web | Medium, untested |
| 5 | Build and link | Small, untested |
| 6 | Needed before a scene runs | Large |

Steps 1-3 can be done and tested on Windows without breaking the current build.

## 1. Portable C++ fixes

MSVC accepts all of these, Clang doesn't.

- [ ] `Core/Core.h:6`: define `ST_API` as empty when `ST_PLATFORM_WEB` is set, instead of `__declspec`.
- [ ] `Core/UUID.h:5`: replace `<xhash>` with `<functional>`.
- [ ] `Core/UUID.h:18`: make the copy constructor take a `const UUID&`.
- [ ] `Log.h:71`: `glm::to_string` needs `#define GLM_ENABLE_EXPERIMENTAL` and `#include <glm/gtx/string_cast.hpp>`. This one stops every file.
- [ ] `Physics/Physics.h`: add `#include <list>`.
- [ ] `Asset/AssetManager.h`: add `#include "Stimpi/Core/Project.h"`.
- [ ] `Utils/Serializer.h`: include `Stimpi/Scene/Entity.h` instead of only declaring `Entity`.
- [ ] Non-const references to temporary objects:
  - [ ] `Core/Project.cpp:55`: `std::string defaultName`
  - [ ] `Scene/Component.h:607`: `auto anim`
  - [ ] `Asset/Prefab.cpp:364`: `auto&& i`
  - [ ] `Asset/Prefab.h:95`: store `entityNode[componentName]` in a local `YAML::Node` and pass that to `NodeReplace`
- [ ] `Scene/Scene.cpp:61` and `Scene/ResourceManager.cpp:73`: use `ST_CORE_ASSERT_MSG`, because `ST_CORE_ASSERT` takes no message.

## 2. Separate the Windows-only code

- [ ] `Utils/PlatformUtils.h:7`: remove `Windows.h` from this header. It reaches 40 source files.
  - [ ] `STSHELL_USER_EVENT` and `ShellUtils::ProcessEvent(WPARAM, LPARAM, ...)` are what need it. Move them to `Platform/Windows/`.
- [ ] `Core/Window.cpp`: guard or move `SubClassProc` (15), the `SDL_SysWMinfo` block and `SetWindowSubclass` (99-102), and the `CommCtrl.h` and `SDL_syswm.h` includes.
- [ ] `Core/Event.cpp`: remove `ShlObj_core.h` (5). Convert the `SHCNE_*` values (216-225) to an engine enum in the Windows code.
- [ ] Add `Platform/Web/WebPlatformUtils.cpp` with empty versions of `FileDialogs` and `ShellUtils`. `CMakeLists.txt` already skips `Platform/Windows/`, so without this the link fails.

## 3. Mono and OpenGL headers

- [ ] `Scripting/ScriptEngine.cpp`, `ScriptGlue.cpp`, `ScriptSerializer.cpp`: include the Mono headers explicitly, because the .NET 10 ones don't include each other:
  - `mono/metadata/`: `class.h`, `image.h`, `loader.h`, `metadata.h`, `object.h`, `reflection.h`, `row-indexes.h`, `debug-helpers.h`
  - `mono/utils/`: `mono-publib.h`, `mono-error.h`
- [ ] `Scripting/ScriptGlue.cpp:25`: cast to `(const void*)Name` in `ST_ADD_INTERNAL_CALL`.
- [ ] Replace the `<glad/glad.h>` includes with one engine header that includes `<GLES3/gl3.h>` on the web and GLAD on Windows.
- [ ] `Graphics/OpenGL.cpp:20`: skip `gladLoadGL()` on the web.

Already fine: every Mono function the engine calls exists in the web runtime, and every OpenGL call exists in WebGL2.

## 4. SDL2 for the web (untested)

.NET's Emscripten doesn't include SDL2, and its cache is read-only.

- [ ] Build SDL2 as a static library with the same Emscripten 3.1.56 and with `-fwasm-exceptions -msimd128`. Emscripten 3.1.56 normally uses SDL 2.28.4. The Windows build uses 2.0.20.
- [ ] Use a separate, writable Emscripten cache, or build SDL2 from source in `CMakeLists.txt`. Don't change the cache in `Program Files`.
- [ ] Add its headers and library to `Runtime-Web/CMakeLists.txt`. Don't use the headers in `vendor/SDL2-2.0.20`, which are configured for Windows.

## 5. Build and link (untested)

- [ ] `Stimpi/premake5.lua` and `Stimpi/vendor/Box2D/premake5.lua`: add `removeplatforms { "Web" }`, so Visual Studio doesn't also build them with MSVC.
- [ ] Run `Runtime-Web/build_web.bat Debug` until step 1 of 3 passes.
- [ ] `Runtime-Web/StimpiWeb.csproj`: add the SDL2 library, and link options for WebGL2 (`-sMAX_WEBGL_VERSION=2`).
- [ ] Call something from the engine in `Runtime-Web/src/WebMain.cpp`. The linker leaves out unused library code, so missing functions only show up once the code is used.
- [ ] Rebuild `x64` and `x64-NoDomain`, and check that the editor still works.

**Done when:** `build_web.bat Debug` finishes with the engine linked in, and the page loads without errors.

## 6. After it compiles: needed before a scene runs

These compile without errors but fail or do nothing at runtime.

- [ ] **`Asset/AssetManagerRuntime.cpp` isn't implemented.** All its functions only log a warning, so no asset loads outside editor mode. This also affects the Windows `Runtime`.
- [ ] **Paths:** `Sandbox.d2sproj` has `ProjectDir: C:/GitHub/Stimpi/Stimpi`, and `resources/Sandbox_Registry.d2ar` uses backslashes. The web needs relative paths with `/`.
- [ ] **Files:** put the project file, `assets/` and `resources/` into the web app's virtual filesystem.
- [ ] **Mono startup:** `ScriptEngine.cpp:748-750` must not call `mono_jit_init` on the web, because .NET has already started Mono. Use `mono_get_root_domain()`, and skip `mono_jit_cleanup`.
- [ ] **Main loop:** `Core/Application.cpp:49` blocks the browser. Move the loop body into a function and call it with `emscripten_set_main_loop`.
- [ ] **Frame limit:** skip `Time::FPSCapDelay()` (`Core/Time.cpp:45` sleeps). The browser sets the frame rate.
- [ ] **Threads:** `Utils/ThreadPool.h` starts 30 threads, which this build doesn't support. Run the tasks directly on the web.
- [ ] **OpenGL context:** request an ES 3.0 context in `Core/Window.cpp:78-80`.
- [ ] **Shaders:** convert `#version 330 core` to `#version 300 es`, and add `precision highp float;` to fragment shaders. In `pixelart.shader`, change whole numbers in float maths to floats (`0` to `0.0`). Generated node-graph shaders need the same.
- [ ] **GC handles:** protect objects that only C++ holds in `Entity_FindAllEntitiesByName`, `Collision_GetContacts` and `ScriptClass::InvokeMethod`. The browser's garbage collector frees them otherwise.
- [ ] **AOT only:** load script DLLs by name instead of `mono_image_open_from_data_full` (`ScriptEngine.cpp:771`).

## Suggested order

`1 → 2 → 3 → rebuild and test on Windows → 4 → 5 → 6`
