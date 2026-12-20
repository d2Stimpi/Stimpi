# ScriptEngine: Implementation Analysis

- **Scope:** `Stimpi/src/Stimpi/Scripting/` (ScriptEngine, ScriptGlue, ScriptSerializer), plus the code it relies on: `Scene/Component.{h,cpp}` (ScriptComponent and its observers) and `Utils/FileWatcher.cpp`.
- **Date:** 2026-12-20, working tree on `main` (`e06e23b` + local changes).
- **Method:** static code reading only. Nothing was built or run. Each finding below points at the code it is based on.

---

## 1. Summary

The ScriptEngine embeds Mono (.NET 4.5 profile). It loads three kinds of C# assemblies (core API, client game scripts, and per-asset "visual script" DLLs), finds every class derived from `Stimpi.Entity`, and creates one managed instance per entity that has a `ScriptComponent`. It calls `OnCreate`/`OnUpdate`/collision callbacks with `mono_runtime_invoke`, and hot-reloads the core and client DLLs by unloading and recreating an AppDomain.

The overall structure is sound and follows the usual layout for a Mono-embedding engine (root domain + reloadable app domain, internal calls, reflection-driven field discovery). The weak spots are **lifecycle and bookkeeping**, not the Mono integration itself:

| Area | State |
|---|---|
| Mono init and assembly loading | Works. Error handling is thin: a missing DLL crashes the engine |
| Entity script lifecycle | Works for the main flow. Spawning or removing entities at runtime has real bugs |
| Hot reload (core/client) | Works. Asset assemblies are lost after a reload, and every change triggers two reloads |
| Hot reload (asset scripts) | Fragile: a newly created file crashes, and re-loading may not actually replace the code |
| Field serialization | Only `Entity` and `Component` reference fields are handled. Primitives are not saved |
| Script execution order | `[ScriptOrder]` is detected, but its value is never used for sorting |
| Shutdown | Incomplete: `s_Data` is leaked and Mono is never cleaned up |

Section 7 lists the fixes in priority order.

---

## 2. Architecture

### 2.1 Classes

```
ScriptEngine (static, state in a file-static ScriptEngineData* s_Data)
 ├─ Mono domains:   m_RootDomain (JIT, lives forever) → m_AppDomain "StimpiScriptRuntime" (reloadable)
 ├─ Assemblies:     Core (Stimpi-ScriptCore.dll) · Client (Sandbox-Script.dll) · AssetAssemblies (assets/scripts/*.dll)
 ├─ Class registry: m_EntityClasses  (name → ScriptClass)  — subclasses of Stimpi.Entity
 │                  m_Classes        (name → ScriptClass)  — explicitly requested non-entity classes
 ├─ Instances:      m_EntityInstances          (entt id → ScriptInstance)  — editor / STOPPED state
 │                  m_UnorderedEntityInstances (entt id → ScriptInstance)  — runtime update set
 │                  m_PriorityEntityInstances  (vector)                    — runtime, has [ScriptOrder]
 └─ m_AttributeLookup — instance of C# Stimpi.AttributeLookup, used to query custom attributes

ScriptClass     wraps MonoClass*: method lookup, invoke, public-field list
ScriptInstance  one managed object per entity + cached OnCreate/OnUpdate/OnCollision* MonoMethod*
ScriptObject    MonoObject* + pinned GC handle + map of ScriptField
ScriptField     MonoClassField* wrapper (get/set raw value, type classification)
ScriptProperty  MonoProperty* wrapper (getter/setter invoke)
ScriptSeriaizer type-name → (de)serialize function registry for script fields (YAML)
ScriptGlue      ~88 internal calls registered with ST_ADD_INTERNAL_CALL, mirrored in InternalCalls.cs
```

### 2.2 Startup (`ScriptEngine::Init`, ScriptEngine.cpp:321)

1. Cache the active scene and register two SceneManager listeners: on scene change, update `m_Scene`; on scene pre-create, run `ClearScriptInstances()`.
2. Resolve absolute DLL paths. The FileWatcher needs absolute paths.
3. `InitMono()`: set the assemblies path to `../mono/lib/mono/4.5` and call `mono_jit_init`.
4. `LoadAssembly()`: create the AppDomain, then load core and client from **in-memory bytes**, so the files are not locked and can be rebuilt.
5. `LoadAssetAsseblies()`: load every file in `assets/scripts/`.
6. `LoadClassesFromAssembly()` for core and client: walk the TypeDef table and keep the subclasses of `Stimpi.Entity`.
7. `LoadInternalClasses()`: instantiate `AttributeLookup`.
8. `ScriptGlue::RegisterFucntions/RegisterComponents`, then `ScriptSeriaizer::RegisterSirializableTypes`.
9. Register FileWatcher listeners for hot reload.

### 2.3 Entity script lifecycle

```
ScriptComponent added (deserialize / editor / C# Instantiate)
  → entt on_construct → ComponentObserver::OnScriptConstruct (Component.cpp:58)
  → ScriptEngine::OnScriptComponentAdd → CreateScriptInstance
       ├─ mono_object_new + default .ctor  (runs Entity() and derived ctor)
       ├─ invoke Entity::.ctor(uint id)     (sets ID)
       ├─ scene STOPPED  → m_EntityInstances[id]
       └─ scene RUNNING  → m_UnorderedEntityInstances[id] + immediate OnCreate()

Play   → OnScenePlay:  InstanceUpdateOrderSorting() (split into priority/unordered), OnCreate() on all
Update → OnSceneUpdate: OnUpdate(ts) on priority list, then unordered map; CleanUpRemovedInstances()
Stop   → OnSceneStop:  clear all instance maps; perform deferred assembly reload if one is pending
```

### 2.4 Hot reload

- **Core/Client DLL changes** (`m_OnScriptUpdated`). If the scene is STOPPED, `ReloadAssembly()` runs immediately: snapshot the field data to YAML, unload the domain, load the assemblies again, rebuild the class maps, re-register the glue, then `CreateScriptInstances()`, which restores the field data. If the scene is running, the reload is postponed to `OnSceneStop` through `m_DeferreAsemblyReload`.
- **Asset script changes** (`m_OnAssetScriptsUpdated`). On create or update, `ReloadAssetAssembly()` loads the DLL into the **current** domain without unloading anything first.
- FileWatcher events are delivered on the main thread (`Window.cpp:26` → `FileWatcher::ProcessShellEvent`), so there is **no threading hazard** in the reload path.

---

## 3. Correctness Findings

Severity: **High** = crash, data corruption or broken feature in a normal workflow. **Medium** = wrong behavior in a reachable but less common path. **Low** = latent, cosmetic, or dead code.

### H1. Spawning entities from a script changes the instance map while it is being iterated
`OnSceneUpdate` iterates `m_UnorderedEntityInstances` (ScriptEngine.cpp:880). A script's `OnUpdate` calling `Entity.Instantiate`/`InstantiatePrefab`/`CreateScriptInstance` reaches `ScriptGlue::Entity_Instantiate` (ScriptGlue.cpp:188), then `CopyEntity`, then `OnScriptConstruct`, then `CreateScriptInstance`. That function **inserts into the same `unordered_map`** (ScriptEngine.cpp:981) and also calls `OnCreate` synchronously (in the middle of another script's `OnUpdate`). An insertion that triggers a rehash invalidates the iterator in the loop, which is undefined behavior: a likely crash or skipped or duplicated updates once enough entities are spawned. `OnScriptComponentRemove` can `erase` from the same map during iteration too.
**Fix:** queue runtime-created instances in a `m_PendingInstances` vector and merge it after the update loop, the same way removals already go through `m_EntitiesToRemove`. Call `OnCreate` at merge time (or at the start of the next frame).

### H2. Removing a ScriptComponent never unregisters its instance
`ComponentObserver::OnScriptDestruct` (Component.cpp:77) has its condition inverted:
```cpp
if (!component.m_ScriptInstance)        // only when there is NO instance
    ScriptEngine::OnScriptComponentRemove(entity);
```
When an entity with a live script loses its ScriptComponent (removed in the editor, or the entity destroyed through the registry), the instance stays in `m_EntityInstances`/`m_UnorderedEntityInstances` and keeps receiving `OnUpdate` for an entity that may no longer exist. A later entity that reuses the same entt id can then be matched with the stale instance.
**Fix:** remove the `!`.

### H3. A core/client hot reload discards all asset-script (Demo-Script) classes
`UnloadAssembly` unloads the AppDomain and clears `m_EntityClasses`/`m_ScriptClassNames` (ScriptEngine.cpp:483-486). `ReloadAssembly` then reloads **only core and client** (lines 496-501). It never calls `LoadAssetAsseblies()`. As a result:

- `m_AssetAssemblies` still holds `MonoAssembly*`/`ScriptClass` pointers into the **unloaded** domain (dangling).
- Entities using asset-script classes fail in `CreateScriptInstances` with "invalid className", and their scripts quietly stop running until the editor restarts.

**Fix:** clear `m_AssetAssemblies` in `UnloadAssembly` and call `LoadAssetAsseblies()` in `ReloadAssembly`. The asset classes subclass `Stimpi.Entity` from the *new* core assembly, so they have to be loaded again anyway.

### H4. Creating a new asset script DLL dereferences null
`ReloadAssetAssembly` does `auto& assetAssembly = s_Data->m_AssetAssemblies[filenameStr];` (ScriptEngine.cpp:519) and then writes `assetAssembly->m_Assembly`. For a file that was not loaded at startup, which is exactly the `SH_CREATED` case wired up at line 397, `operator[]` inserts an empty `shared_ptr`, and the next line dereferences null.
**Fix:** `if (!assetAssembly) assetAssembly = std::make_shared<AssetAssembly>();`.

### H5. Every change to a watched DLL triggers two reloads
`FileWatcher::ProcessShellEvent` (FileWatcher.cpp:54-62) calls the listener when `path.find(watchPath) != npos` **and again** when `path == watchPath`. For the core and client watchers (exact file paths) both conditions hold, so `ReloadAssembly()` runs twice per event: two domain unloads and two full instance rebuilds. This is the "double event trigger" mentioned in the TODO at ScriptEngine.cpp:376. Compilers also usually write a DLL in several steps, so a reload can read a half-written file. See M1 for why that is fatal.
**Fix:** use `else if` (or a single check) in `ProcessShellEvent`, and debounce script reloads, for example by reloading ~200 ms after the last event.

### M1. A failed assembly load crashes instead of reporting an error
`LoadMonoAssembly` returns `nullptr` on a bad image (ScriptEngine.cpp:756), but every caller immediately calls `mono_assembly_get_image(nullptr)` (lines 438, 441, 457, 522). `FileSystem::ReadBytes` also returns `nullptr` for a missing file, and that null goes straight into `mono_image_open_from_data_full`. On that error path, `fileData` is leaked. A missing `Sandbox-Script.dll`, a partially written DLL during hot reload (H5), or a non-assembly file in `assets/scripts/` (`LoadAssetAsseblies` loads **every** file in the folder, `.pdb` included) takes the editor down.
**Fix:** check for null at every call site and skip with an error log. Only load `*.dll` from `assets/scripts`.

### M2. Field data is restored into the wrong instance on component add or copy
`CreateScriptInstance` calls `scriptComponent.RestoreFiledData()` (ScriptEngine.cpp:961-965) **before** the caller assigns the new instance to `scriptComponent.m_ScriptInstance` (Component.cpp:67). `RestoreFiledData` writes into `m_ScriptInstance`, which at that point is:

- `nullptr` for a fresh component. That is harmless only while the snapshot is empty; `PopulateScriptInstanceData` dereferences `m_ScriptInstance` without a check (Component.h:951).
- **the source entity's instance** for a copied component (`Entity.Instantiate` → `CopyEntity`, because the copy constructor copies the `shared_ptr`; Component.h:867). The snapshot is written back into the original, and the new copy gets no field data.

`CreateScriptInstances()` (the reload path) only works because it assigns the instance first and calls `RestoreFiledData()` a second time (line 849).
**Fix:** have `CreateScriptInstance` populate the new `classInstance` directly, for example by passing the snapshot node, and drop the call that goes through the component.

### M3. Destroying an entity that has `[ScriptOrder]` does nothing
`RemoveEntityScriptInstance` only queues removal if the id is in `m_UnorderedEntityInstances` (ScriptEngine.cpp:1043). `CleanUpRemovedInstances` only erases from that map (line 815). Priority-ordered instances live in `m_PriorityEntityInstances`, so `Entity.Destroy()` on them neither removes the entity nor stops its updates. The comment "we can safely assume all Instances are in Unordered list" is not true.
**Fix:** queue the removal whenever the instance is known. In cleanup, also remove the instance from the priority vector.

### M4. `ScriptField::IsSerializable` always returns false
It invokes `"s_HasSerializeFieldAttribute"` as a **string literal** (ScriptEngine.cpp:1564), but the C# method is named `HasSerializeFieldAttribute`. The intended constant is `s_HasSerializeFieldAttribute` from ScriptGlueTypes.h. The method lookup fails, so the function returns `false`. Today only a debug menu calls it (MainMenuBar.cpp:244), so the `[SerializeField]` attribute has no effect anywhere.
**Fix:** drop the quotes.

### M5. The Entity base constructor is chosen by declaration order and called with a C++ object
`m_Constructor = s_Data->m_EntityClass.GetMethod(".ctor", 1)` (ScriptEngine.cpp:1209). `Entity.cs` declares **two** one-argument constructors, `Entity(uint id)` and `Entity(ulong prefabHandle)`. `mono_class_get_method_from_name` returns whichever one comes first in metadata. The argument is `&entity`, a pointer to the C++ `Stimpi::Entity` (a `{entt::entity, Scene*}` struct, line 1219). This works only because the `uint` overload happens to be first and the handle is the first 4 bytes of the struct. Reordering the C# constructors would pass the handle plus padding bytes as a `ulong` PrefabHandle.

A related problem: `mono_runtime_object_init` has already run the derived default constructor, so user constructors and field initializers see `ID == 0`. The base part is effectively constructed twice.

**Fix:** look the constructor up by signature (`mono_method_desc_new("Stimpi.Entity:.ctor(uint)")`) and pass `uint32_t id = (uint32_t)entity;`.

### M6. Instances are keyed only by entt id, which breaks once there are several scenes
Every instance map is `uint32_t → ScriptInstance` (ScriptEngine.cpp:272, 278), and the runtime checks use the single `s_Data->m_Scene`. Entt ids are only unique within one registry. Any second scene that constructs ScriptComponents (the Prefab Inspect scene, or the multi-scene work in `MultiScenes.txt`) gets ids starting at the same values and **overwrites the main scene's instances**. `CreateScriptInstance` also picks STOPPED vs RUNNING behavior from `s_Data->m_Scene` rather than from the entity's own scene.
**Fix:** key by `(Scene*, entt::entity)` or by entity UUID, and use `entity.GetScene()` for the state check.

### M7. Managed exceptions are handled inconsistently
- `ScriptClass::InvokeMethod` prints exceptions with `mono_print_unhandled_exception` (stdout, not the engine log or editor console) and then carries on. It returns `nullptr`, so `InvokeOnCollisionPreSolve` silently falls back to `true`.
- `ScriptProperty::GetData/SetData` pass `nullptr` as the exception out-parameter (lines 1593, 1607). In embedded Mono, an exception thrown there is treated as unhandled and can abort the process.

**Fix:** use a single `InvokeChecked()` helper that always captures the exception, formats it (`mono_object_to_string` on the exception) into `ST_CORE_ERROR`, and returns a status.

### M8. `ScriptClass::InvokeMethod` unboxes every return value
`mono_object_unbox(returnObj)` (line 1150) is only valid for **value types**. Calling the public `ScriptInstance::InvokeMethod` on a method that returns a reference type (`string`, a class) returns a pointer into the middle of an object header. Today the only internal callers return `bool`. This is a hazard in the API, not a live bug.

### L1. `Shutdown()` leaks `s_Data` and never cleans up Mono
```cpp
s_Data = nullptr;
delete s_Data;       // deletes nullptr
```
(ScriptEngine.cpp:427-428). `ShutdownMono()` only sets the domain pointers to null and never calls `mono_jit_cleanup`. The two SceneManager listeners registered in `Init` also stay registered, so a scene change after `Shutdown` would dereference a null `s_Data`.

### L2. `Utils::GetPropertyAccessibility` has no `return`
ScriptEngine.cpp:145-192 computes `accessibility` and falls off the end, which is undefined behavior. It is currently unused. It also maps `FAM_OR_ASSEM` (C# `protected internal`) to PRIVATE|PROTECTED instead of PROTECTED|INTERNAL, and the field version at line 129 has the same mistake.

### L3. `ScriptObject::GetParent` returns the same object
`mono_object_castclass_mbyref` returns the same `MonoObject*`, and `PopulateFieldsData` calls `mono_object_get_class` on it, which gives the **derived** class again (lines 1438-1451). The resulting "parent" `ScriptObject` has the derived fields and its own extra pinned GC handle. `GetParentClass()` (which the serializer uses) is correct.

### L4. `ComponentSerialize`/`ComponentDeserialize` dereference lookups without null checks
`parent->GetPropertyByName("Entity")` can return `nullptr`, and so can `GetFieldAsObject` when `ScriptObject(typeName)` fails. The serializer dereferences both immediately (ScriptSerializer.cpp:65-68, 96-99). `ScriptObject(std::string)` only searches the **core** image (line 1377), so a client-assembly type for a field cannot be created there, which leaves `m_MonoObject == nullptr`. `CallDeserializeByTypeFunction` also calls `GetFieldAsObject(..., createNew=true)` for **every** class-typed field, which allocates objects for fields it is not going to deserialize.

---

## 4. Functional Gaps

| Gap | Where | Note |
|---|---|---|
| Primitive fields (`float`, `int`, `bool`, `string`, `Vector2`, enums) are not serialized | ScriptSerializer.cpp:156 registers only Entity/Component; Component.h:968 `// TODO: handle other types` | Values set in the editor are lost on save and on hot reload |
| `[ScriptOrder]` value is ignored | `InstanceUpdateOrderSorting` (line 907) only splits by "has attribute" and never sorts | Priority instances run in map order. `OnCreate` in `OnScenePlay` doesn't use the priority split at all |
| Update order is nondeterministic | `std::unordered_map` iteration | The same scene can behave differently between runs or after a rehash |
| Inherited public fields are invisible | `mono_class_get_fields` returns only the class's own fields (lines 1183, 1491) | A field declared on a user base class won't appear in the editor or be serialized |
| Private `[SerializeField]` fields are ignored | Only `PUBLIC` is accepted. See also M4 | The attribute exists in C# but has no effect |
| Field type classification is minimal | `GetFieldTypeFromMonoType` handles only R4/I4/U4/CLASS/VALUETYPE | `bool`, `double`, `string`, enums → `UNKNOWN` |
| Asset script delete/rename are only logged | Lines 403-411 | Stale classes stay registered |
| Reloading an asset script in the same domain may not swap the code | `ReloadAssetAssembly` | Mono can resolve a second load of an assembly with the same identity to the already-loaded one, and the old assembly can't be unloaded without the domain. Existing instances keep the old `ScriptClass` either way. *Plausible; not verified at runtime.* |

---

## 5. Performance Observations

1. **`mono_runtime_invoke` for every callback, every frame.** It is the slowest way to call managed code (it boxes arguments and dispatches through reflection). For `OnUpdate` and the collision callbacks, use **unmanaged thunks** (`mono_method_get_unmanaged_thunk`), which are typically several times faster. This is the main per-frame cost in `OnSceneUpdate`.
2. **Every `ScriptObject` is pinned** (`GetGCHandle(obj, true)`, line 1368). Pinning prevents SGen from compacting the heap, so many pinned script objects plus temporaries (every `GetFieldAsObject`/`GetParent` call creates another pinned wrapper) fragment the nursery. The raw `m_MonoObject` cache forces this design. Storing a normal handle and resolving it with `mono_gchandle_get_target` when needed would remove the requirement.
3. **Copying a ScriptComponent is expensive at runtime.** The copy constructor (Component.h:865) emits YAML, parses it back, and logs the whole document at INFO level (`ST_CORE_INFO(out.c_str())`, line 900). That runs for every `Entity.Instantiate` call during gameplay, so a projectile spawner logs a YAML document for every shot.
4. **Attribute queries look methods up by name on every call** (`ScriptInstance::InvokeMethod`, line 1351, where a comment already notes the cost). This is cheap enough during play-start sorting, but `IsSerializable` would run it for every field. Cache the three `AttributeLookup` `MonoMethod*`s once in `LoadInternalClasses`.
5. **Repeated `find()` then `at()`/`find()`** in `GetScriptClassByName`, `GetManagedInstance`, `GetScriptInstance`, and `OnScriptComponentRemove`. These are minor double lookups. `GetManagedInstance` is called from C# internal calls, so it is on a hot path.

---

## 6. Design and Maintainability Notes

- **Three overlapping instance collections.** `m_EntityInstances` (editor), `m_UnorderedEntityInstances` + `m_PriorityEntityInstances` (runtime), and the `shared_ptr` held by each `ScriptComponent` all have to stay in sync. Several bugs above (H1, H2, M2, M3) come from them disagreeing. A single `ScriptInstance` registry keyed by entity, with an ordered "update list" view rebuilt only when it changes, would remove a whole class of bugs.
- **ScriptEngine.cpp is 1,600 lines in one file** containing 6 classes and a utility class named `Utils`, which is generic enough to clash with others. Splitting `ScriptClass/Instance/Object/Field/Property` into `ScriptTypes.cpp` and the reflection helpers into `MonoUtils.cpp` would make the engine core easier to read.
- **The assert macros fire when the condition is *true*** (`ST_CORE_ASSERT(!m_Class)` means "abort if null"). This is the opposite of `assert()`, and asserts written in the standard style will pass silently. Consider renaming them (`ST_CORE_VERIFY`) or flipping the convention, and documenting it either way. Asserts compile out under `NDEBUG`, so Release builds have **no** null protection at the sites that rely on them.
- **Typos in the public API** (`RegisterFucntions`, `ScriptSeriaizer`, `RegisterSirializableTypes`, `LoadAssetAsseblies`, `RestoreFiledData`, `m_CoreScirptPath`, `m_DeferreAsemblyReload`) make the API hard to search. Fix them in one rename-only commit.
- **Dead code:** `HasScriptClass` is marked "Not used" but `LoadClassesFromAssetAssembly` uses it. `GetEntityClasses` (returns the map by value), `GetFieldName`, `LoadProperties` (empty), `GetPropertyAccessibility`, and the commented-out property, nested-type, and interface enumeration in `PopulateFieldsData` are all unused.
- **Hard-coded names:** the client assembly is always `Sandbox-Script.dll` (line 304) although the project file (`Sandbox.d2sproj`) already exists to configure such things. Move the assembly name into project settings.

---

## 7. Recommended Fix Order

| # | Fix | Effort | Addresses |
|---|---|---|---|
| 1 | Remove the `!` in `OnScriptDestruct`; null-guard `ReloadAssetAssembly`; quote fix in `IsSerializable`; `else if` in `FileWatcher::ProcessShellEvent`; fix `Shutdown` delete order | Minutes | H2, H4, H5, M4, L1 |
| 2 | Defer runtime-created instances to a pending list merged after the update loop | Small | H1 |
| 3 | Null-check `LoadMonoAssembly` results; only load `*.dll`; debounce reloads | Small | M1, H5 |
| 4 | Reload asset assemblies inside `ReloadAssembly` | Small | H3 |
| 5 | Restore field data into the *new* instance in `CreateScriptInstance` | Small | M2 |
| 6 | Resolve the Entity constructor by signature, pass `uint32_t` | Small | M5 |
| 7 | Single exception-reporting invoke helper routed to the engine log | Small | M7, M8 |
| 8 | Serialize primitive fields; honor `[SerializeField]`; include inherited fields | Medium | §4 |
| 9 | Sort priority instances by `ScriptOrder` value; use a deterministic container | Medium | §4 |
| 10 | Key instances by scene + entity (prerequisite for multi-scene) | Medium | M6 |
| 11 | Unmanaged thunks for `OnUpdate`/collision; unpinned GC handles | Medium | §5 |
| 12 | Consolidate the instance collections; split the file | Larger refactor | §6 |

Items 1–7 are local changes with low risk and no API change for C# scripts. Regression tests for them fit naturally in `Testing/src/Scripting/`, which already initializes the ScriptEngine. For example: spawn N entities from `OnUpdate` with no crash; remove a ScriptComponent and confirm it no longer receives updates; reload with an asset script in use.
