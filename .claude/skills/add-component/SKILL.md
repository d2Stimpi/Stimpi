---
name: add-component
description: Checklist for adding, renaming or changing an ECS component in Stimpi (C++ struct, YAML serialization, prefabs, editor UI, C# scripting exposure). Use whenever a task touches Scene/Component.h component definitions.
---

# Adding or changing an ECS component

A component touches many files and there's no compile-time check that you got them all. Use `SortingGroupComponent` as the reference: running `Grep "SortingGroupComponent"` over `Stimpi/` (exclude `vendor/`, `assets/`, `*.d2s`) shows every touchpoint. Copy what it does in each place.

Paths are relative to `Stimpi/`.

## 1. Engine core (required)

| File | What to add |
|---|---|
| `Stimpi/src/Stimpi/Scene/Component.h` | The `struct`: default ctor, copy ctor (needed, because `Scene::CopyEntity` copies every component storage generically), `Serialize(YAML::Emitter&)` writing a map keyed by the component name, and a `(const YAML::Node&)` deserialize ctor |
| `Stimpi/src/Stimpi/Scene/SceneSerializer.cpp` | Deserialize: `if (entityNode["XComponent"]) entity.AddComponent<XComponent>(entityNode["XComponent"]);` |
| `Stimpi/src/Stimpi/Scene/Entity.cpp` | `SERIALIZE_COMPONENT(XComponent);` |
| `Stimpi/src/Stimpi/Asset/Prefab.cpp` | Three macros: `BUILD_ENTITY_COMPONENT`, `REMOVE_ENTITY_COMPONENT`, `SERIALIZE_ENTITY_COMPONENT` |

## 2. Only if the component needs add/remove side effects

`Stimpi/src/Stimpi/Scene/Component.cpp`:
- Write `ComponentObserver::OnXConstruct` / `OnXDestruct`.
- Register each with `ENTT_REGISTER_COMPONENT_ON_CONSTRUCT/ON_DESTROY`, **and** remove each with the matching `ENTT_REMOVE_COMPONENT_ON_CONSTRUCT/ON_DESTROY`. Keep these pairs in sync.
- Watch the condition in destruct handlers. `OnScriptDestruct` currently has an inverted check (see `Docs/ScriptEngine_Analysis.md`, H2).

If the component depends on another one being created first (like SortingGroup on DefaultGroup), check the ordering in `Scene::CopyEntity`.

## 3. Editor UI

`Editor/src/Gui/Panels/SceneHierarchyWindow.{h,cpp}`:
- Declare and implement `XComponentLayout(XComponent&)`, including the settings popup with a "Remove component" entry.
- Add an entry to the "Add Component" menu (`if (!HasComponent<X>()) ... AddComponent<X>()`).
- Add a draw call in the inspector section (`if (HasComponent<X>()) XComponentLayout(...)`).

## 4. C# scripting exposure (optional)

- `ScriptGlue.cpp`: write the internal calls inside a `#pragma region XComponent` block, register them with `ST_ADD_INTERNAL_CALL(...)` in `RegisterFucntions`, and add `RegisterComponent<XComponent>();` in `RegisterComponents` (that enables `HasComponent`/`AddComponent<T>` from C#).
- `Stimpi-ScriptCore/Source/InternalCalls.cs`: matching `[MethodImpl(MethodImplOptions.InternalCall)] extern` declarations. The name and signature must match exactly. Mono doesn't check this when the call is registered, and a mismatch only shows up as a runtime error or memory corruption the first time the call is made.
- `Stimpi-ScriptCore/Source/Stimpi/Scene/Components.cs`: a `public class XComponent : Component` with properties that wrap the internal calls.
- After the C# change, rebuild `Stimpi-ScriptCore`. The editor hot-reloads the DLL.

## 5. Tests (if the component affects scene logic)

`Testing/src/SceneTest/SceneTestUtils.{h,cpp}`: add a `ComponentType` enum value and a `case` that adds the component, so scene tests can build entities with it.

## Verify

- Build `Stimpi` and `Editor`. If you exposed it to C#, also build `Stimpi-ScriptCore`.
- Round-trip: add the component in the editor, save the scene, reload it, and confirm the values persist. Then do the same with a prefab (`.fab`).
- Grep the new name and compare the hit list against the `SortingGroupComponent` hit list.
