# ScriptEngine refactor: scene-owned script data

Proposal, 30 December 2026, based on `main` at `2872949`. Sections 2 to 5 describe the code and design before the work started, section 6 has the status.

Background: [ScriptEngine_Architecture.md](../ScriptEngine_Architecture.md) describes the current code. [ScriptEngine_Analysis.md](../ScriptEngine_Analysis.md) lists its known bugs; IDs such as M8 below refer to it.

## 1. Summary

**Recommendation: give each scene its own script object, `SceneScripts`, which owns the script instances and the Mono app domain they live in.** Destroying the scene then frees everything: instances, GC handles, loaded assemblies and C# static variables.

| Lifetime | Class | Holds |
|---|---|---|
| Process | `ScriptRuntime` | The Mono runtime, internal call registration, file watchers, a list of live `SceneScripts` |
| Process, rebuilt when a DLL changes | `ScriptCatalog` | Script class names and the DLL each one is in. Plain strings, no Mono pointers |
| Scene | `ScriptDomain` | One Mono app domain, its assemblies and everything looked up in them |
| Scene | `SceneScripts` | Script instances, update order, pending spawns and removals, pending reload |
| One call into C# | `ScriptScope` | Which scene and domain are current |

Three facts led to this design. They were measured with the Mono build in `vendor/mono` (section 3):

1. **Mono can't replace one assembly inside a domain.** Loading a rebuilt DLL with the same name silently returns the old code. The domain is the smallest unit that can be reloaded.
2. **A domain is cheap.** Creating one with both script assemblies takes about 2 ms, and unloading it about 5 ms.
3. **C# statics live as long as their domain.** No C++ cleanup can reset them while the domain is kept.

So "reload only what is relevant" means *reload only the scenes that use the changed DLL*, not *reload only part of a domain*.

**One behaviour to agree on first:** C# static data would no longer survive a scene change (section 7).

## 2. What is wrong today

`ScriptEngine.cpp` is 1,719 lines with seven classes. All its state is in one global struct, `s_Data`, which mixes three lifetimes: process, loaded assemblies and scene.

| Problem | Cause | Effect |
|---|---|---|
| **Two scenes overwrite each other's scripts** (M8) | Instance maps are keyed by EnTT id only, and ids restart in each scene | Already possible: `PrefabInspectWindow` has its own `Scene`. `SetScriptingEnabled(false)` doesn't help, because `ComponentObserver` creates instances anyway |
| **Loading checks the wrong scene** | During `LoadScene`, `s_Data->m_Scene` is still the *previous* scene | The previous scene's play state decides whether `OnCreate` runs for the new one |
| **Cleanup depends on the caller** | `LoadScene` clears instances through a listener, `NewScene` doesn't | `CSharpTests.cpp` has to call `ClearScriptInstances()` itself |
| **Four places hold instances** | Three maps in `s_Data`, plus a `shared_ptr` in `ScriptComponent` | They can disagree. Behind H2, M3 and M4 |
| **C# statics leak between play sessions** | Play and Stop keep the same domain | `DemoPlayer.OnCreate` clears three object pools by hand, with a FIXME comment about it |
| **Spawning in `OnUpdate` is unsafe** (H2) | The map is changed while it is iterated | Undefined behaviour |
| **Hot reload can release live objects** | Old GC handles are freed after the domain is unloaded | See below |
| **Asset script reload keeps the old code** | `ReloadAssetAssembly` loads into the same domain | See below |
| **Shutdown order** | `Shutdown` stops Mono first, then deletes `s_Data`. The active scene is freed even later, with the `SceneManager` static | GC handles are freed after Mono has shut down |

The two hot reload problems were marked "unverified" in the analysis document. The Mono behaviour behind both is now confirmed:

- **GC handles.** After an unload, Mono gives the same handle numbers to new objects. `ReloadAssembly` creates new instances while old ones still hold their handles, so freeing an old one can release a *new* object. In the test, 8 of 8 late frees did this. The affected script object can then be moved or collected while C++ still uses its address.
- **Asset scripts.** The second load returned the same `MonoAssembly*`, and the old method body ran.

## 3. What was measured

A small C++ program outside the repo, linked to `vendor/mono` (Release), using the real `Stimpi-ScriptCore.dll` and `Sandbox-Script.dll`.

| Question | Result |
|---|---|
| Start Mono | 17 ms, once per process |
| Create a domain | 0.6 ms |
| Load core / client assembly | 0.6 ms / 0.3 ms |
| Scan the client's 30 types | 0.1 ms |
| Unload a domain, including a full GC | 5.4 ms |
| Memory per extra domain | about 170 KB |
| Load a rebuilt DLL with the same name into the same domain | **Old code runs** |
| Load it into a new domain | New code runs |
| Two domains alive with different versions of one DLL | Works; unloading one doesn't affect the other |
| Internal calls registered once, used from a later domain | Works, no need to register again |
| C# statics in a new domain | Reset |
| Load a corrupt or half-written DLL | Returns an error, no crash inside Mono |

Times are medians of 20 runs. They don't include creating script instances or compiling methods on first use, so a real reload takes longer. The program tested Mono only, not the engine.

## 4. Global or per scene?

**Rule: anything that holds a `MonoClass*`, `MonoMethod*`, `MonoType*`, `MonoObject*` or GC handle belongs to a domain, and so to a scene.** Only data that stays valid without any domain may be global.

| Data today | Move to | Why |
|---|---|---|
| `m_RootDomain` | `ScriptRuntime` | Mono can only be started once per process |
| Script paths, assembly names, watcher listeners | `ScriptRuntime` | Files on disk belong to the project |
| `RegisterFucntions` (internal calls) | `ScriptRuntime`, once | Mono keeps them for the whole process |
| Serializer function tables | Stay global, constant | Keyed by type name, no Mono pointers |
| `m_ScriptClassNames` | `ScriptCatalog` | The inspector needs names, not loaded classes |
| `m_AppDomain`, assemblies, images | `ScriptDomain` | They define the domain |
| `m_EntityClasses`, `m_Classes`, `m_EntityClass`, `m_AttributeLookup` | `ScriptDomain` | Mono pointers |
| `s_Entity{Has,Add,Remove}ComponentFucntions` | `ScriptDomain` | Keyed by `MonoType*`. Today, old keys pile up on every reload |
| `m_AssetAssemblies` | `ScriptDomain`, loaded on demand | Only scenes that use one should load it |
| `m_EntityInstances`, `m_UnorderedEntityInstances`, `m_PriorityEntityInstances`, `m_EntitiesToRemove` | `SceneScripts`, as one collection | Keyed by this scene's entity ids |
| `m_Scene` | Removed | `SceneScripts` knows its scene |
| `m_DeferreAsemblyReload` | `SceneScripts` | One scene can be playing while another is not |
| `s_PendingEntityReferences`, `s_DeferEntityReferences` | The loading scope object | They only matter during one load |
| `s_GCHandleCount` | Keep global | Debug counter, useful as a leak check |

Some global state remains on purpose: one `ScriptRuntime` pointer and the current `ScriptScope`. Mono is process-wide, and internal calls are plain C functions with no context argument, so both need one known place to look.

## 5. Proposed design

### Ownership

```text
Application
 └─ ScriptRuntime                 process
     ├─ ScriptCatalog             class name -> DLL
     └─ list of live SceneScripts (not owned)

Scene
 └─ SceneScripts                  scene
     ├─ ScriptDomain              destroyed last
     └─ ScriptInstances           destroyed first
```

### ScriptRuntime

```cpp
class ST_API ScriptRuntime
{
public:
	ScriptRuntime();		// starts Mono, registers internal calls, adds file watchers
	~ScriptRuntime();		// asserts that no SceneScripts are left, then stops Mono

	static ScriptRuntime& Get();

	std::shared_ptr<ScriptDomain> CreateDomain();	// nullptr if core or client fails to load
	const ScriptCatalog& GetCatalog() const;

	void Update();			// once per frame: applies file changes and pending reloads
};
```

`Application` owns it. `Get()` is there because scenes are created in many places with `std::make_shared<Scene>()`, and passing a reference through all of them adds little.

### ScriptDomain

```cpp
class ScriptDomain
{
public:
	~ScriptDomain();		// unloads the app domain
	ScriptDomain(const ScriptDomain&) = delete;

	ScriptClass* FindEntityClass(const std::string& fullName);	// loads an asset DLL if the catalog names one
	bool UsesAssembly(const std::filesystem::path& path) const;

private:
	MonoDomain* m_Domain = nullptr;
	std::unordered_map<std::string, LoadedAssembly> m_Assemblies;
	std::unordered_map<std::string, std::unique_ptr<ScriptClass>> m_Classes;
	ComponentTypeMap m_ComponentTypes;		// was static in ScriptGlue.cpp
};
```

`ScriptClass` objects are created on first use. The class also looks up its callback methods (`OnCreate`, `OnUpdate`, ...) once, instead of once per instance as today.

### SceneScripts

```cpp
class ST_API SceneScripts
{
public:
	explicit SceneScripts(Scene& scene);
	~SceneScripts();

	ScriptInstance* Add(Entity entity, const std::string& className);
	void Remove(Entity entity);			// waits until the update loop ends if called from a script
	ScriptInstance* Find(entt::entity entity);

	void OnPlay();
	void OnUpdate(Timestep ts);
	void OnStop();

	bool Reload();

private:
	Scene& m_Scene;
	std::shared_ptr<ScriptDomain> m_Domain;		// declared first, so destroyed last
	std::unordered_map<entt::entity, std::unique_ptr<ScriptInstance>> m_Instances;
	std::vector<entt::entity> m_UpdateOrder;	// sorted by [ScriptOrder]
	std::vector<entt::entity> m_PendingAdd;
	std::vector<entt::entity> m_PendingRemove;
};
```

- **Destruction order does the cleanup.** C++ destroys members in reverse order, so instances release their GC handles before the domain unloads. This is what fixes the handle bug.
- **The domain is created on the first `Add`.** Scenes without scripts, such as those from `SceneImporter`, cost nothing.
- **Update order is a list.** It gives a repeatable order. New instances join after the loop, so spawning in `OnUpdate` is safe.
- **It is the only owner of instances.** `ScriptComponent` keeps the class name and saved field values, and no longer holds a `shared_ptr<ScriptInstance>`.

`Scene` gets one member, `std::unique_ptr<SceneScripts> m_Scripts`, declared after `m_Registry` so it is destroyed first.

### ScriptScope

Internal calls receive only an entity id. Today they all use `SceneManager::GetActiveScene()` (86 times in `ScriptGlue.cpp`), which is wrong as soon as another scene runs scripts.

```cpp
void SceneScripts::OnUpdate(Timestep ts)
{
	ScriptScope scope(*this);	// sets the current scene and Mono domain, restores both when it ends
	for (entt::entity entity : m_UpdateOrder)
		...
}

static bool Entity_IsValidEntityID(uint32_t entityID)
{
	Scene& scene = ScriptScope::CurrentScene();
	...
}
```

C# only calls C++ from inside a C++ to C# call, so a scope is always open. This needs **no change to the C# API**, unlike the scene id on `Entity` suggested in `MultiScenes.txt`. A scene id is only needed if one script must work with entities of two scenes. The limit is that scripts must not call the engine from their own threads, which is already unsafe today.

Every entry into C# must open a scope: play, update, collision callbacks, serialization and the inspector. Put it inside `SceneScripts` and the shared invoke helper so callers can't forget it.

### ScriptCatalog

It maps `"Demo.Enemy"` to a DLL path. To build it, load all script DLLs into a temporary domain, record the names of `Entity` subclasses, then unload it. It is rebuilt only when a DLL changes.

The inspector's class list reads from here, so asset DLLs don't have to be loaded in every scene to be selectable.

### Hot reload

| Changed file | Scenes that reload |
|---|---|
| `Stimpi-ScriptCore.dll` or `Sandbox-Script.dll` | Every scene that has a domain |
| A DLL in `assets/scripts/` | Only scenes that have loaded that DLL |

Mono, internal calls, watchers, serializer tables and other scenes stay as they are. For each affected scene:

1. Create a new domain and load the DLLs. **If that fails, log it and keep the old one running.**
2. Save field values from the current instances.
3. Destroy the instances, then switch to the new domain. The old one unloads.
4. Create the instances again and restore the fields.

File events only set a flag. `ScriptRuntime::Update()` acts on it at the start of a frame, about 200 ms after the last event, so a DLL that is still being written isn't read. A playing scene waits until it stops. In practice Stop reloads `tmp.d2s` into a new scene, which loads the new DLLs anyway.

### Files

```text
Scripting/
  ScriptRuntime.h/.cpp       process: Mono start and stop, watchers
  ScriptCatalog.h/.cpp       class names and DLL paths
  ScriptDomain.h/.cpp        app domain, assemblies, class lookup
  SceneScripts.h/.cpp        instances of one scene
  ScriptScope.h/.cpp         current scene and domain
  ScriptClass.h/.cpp
  ScriptInstance.h/.cpp
  ScriptObject.h/.cpp        ScriptObject, ScriptField, ScriptProperty
  ScriptSerializer.h/.cpp
  MonoUtils.h/.cpp           strings, errors, access flags, InvokeChecked, GCHandle
  Glue/
    ScriptGlue.h/.cpp        registration only
    EntityGlue.cpp, RenderingGlue.cpp, PhysicsGlue.cpp, InputGlue.cpp, ...
```

`ScriptGlue.cpp` (1,859 lines) already has `#pragma region` blocks that show where to split. Regenerate the projects with premake after adding files. The web build picks them up by itself, because its `CMakeLists.txt` searches `Stimpi/src`.

## 6. Steps

Each step should build, run and be committed on its own. Steps 1 to 4 prepare the code, 5 to 8 change the ownership, and 9 to 11 finish it.

### Status

All steps are done on the branch `ScriptingRefactor`. Decided for step 10: C# static data does not survive a scene change, each scene has its own domain. Differences from the design in section 5:

- A scene creates its domain with its first script instance. A scene without scripts has none.
- Code outside of a scene, such as editor tools, uses `ScriptRuntime::GetToolDomain()`.
- C# objects can only be used inside a `ScriptScope`. Debug builds stop with an error if it is missing.
- If a core or client DLL can't be read, all loaded scenes keep their old scripts. A scene that is opened in the meantime has no scripts until the next good build, and its field values are kept.
- While any scene is playing, reloads of all scenes wait.
- The pool clearing in `DemoPlayer.OnCreate` stays, the web build needs it because all scenes share one domain there.
- Measured with `DemoScene` in a Debug build: creating a domain takes 2 ms and unloading it 10 ms, loading the whole scene about 240 ms.
- `ScriptRuntime` doesn't assert that all scenes are gone when it is destroyed. It logs a warning and unloads their scripts.
- Functions that work with one domain are members of `ScriptDomain`, reached through `ScriptScope::GetDomain()`. Mono helpers without a domain are in `MonoUtils`.
- The list of deferred entity references in `ScriptSerializer.cpp` is still static. It is only used while a scene loads, and empty after that.
- `AppDomain` is a small class of its own, used by `ScriptDomain` and by the temporary domain of `ScriptCatalog`.
- Asset DLLs can use types of core and client, but not of each other. No asset DLL does this today.
- The misspelled functions (`RegisterFucntions`, `ScriptSeriaizer`, ...) were renamed after the refactor. This document uses the old names.

### Preparation

- [x] **1. Add safety tests.** The C# test runner in `Testing` already works. Add: spawn in `OnUpdate`, destroy an entity, play and stop twice, reload with field values kept, two scenes with the same entity ids. Some will fail today; mark them as known failures.
- [x] **2. Split the files, with no behaviour change.** Move the classes out of `ScriptEngine.cpp`, and split `ScriptGlue.cpp`. Keep renames of misspelled names in a separate commit.
- [x] **3. Add `InvokeChecked` and `GCHandle`.** One function for all `mono_runtime_invoke` calls that always catches and logs exceptions (M9). `GCHandle` is a move-only type that frees itself.
- [x] **4. Check assembly loads for null (M1).** Also free `fileData` on the error path of `LoadMonoAssembly`.

### Ownership

- [x] **5. Introduce `SceneScripts`.** Move the instance maps into it, still using one shared domain. `Scene` owns it. `ScriptEngine::OnScenePlay` and similar functions forward to it for now. Merge the maps into one collection with pending add and remove. **Fixes M8, H2 and M3.**
- [x] **6. Make it the only owner of instances.** Remove `m_ScriptInstance` from `ScriptComponent`, and update its serialization, `CopyEntity` and the inspector. Restore field values *before* `OnCreate`. **Fixes both open bugs in `KnownBugList.md`.**
- [x] **7. Add `ScriptScope`.** Replace the `GetActiveScene()` calls in the glue files. Remove `s_Data->m_Scene` and both `SceneManager` listeners.
- [x] **8. Introduce `ScriptDomain`.** Move the domain, assemblies, classes and component type maps into it. Still one domain, shared by all scenes through `shared_ptr`. On reload, destroy all instances before the domain unloads. **Fixes the GC handle bug.**

### Per-scene loading

- [x] **9. Add `ScriptCatalog`, and load asset DLLs on demand.** Point the inspector's class list at the catalog.
- [x] **10. Create one domain per scene.** This is a small change after step 8: `SceneScripts` asks for its own domain. Add selective reload, delayed file events and fallback to the old domain. Then remove the pool clearing from `DemoPlayer.OnCreate`, unless the web build still needs it (section 7). **Fixes asset script reload and the static leaks.**
- [x] **11. Replace the static `ScriptEngine` with `ScriptRuntime`.** `Application` owns it. Release the active scene and the prefab inspector's scene before it is destroyed. Delete `s_Data` and the forwarding functions.

**Good stopping points:** after step 7, two scenes can have scripts at the same time. After step 8, core and client reload is safe. Step 10 is the first one that changes how C# scripts behave.

### Done when

- `s_Data` is gone, and no Mono pointer is stored in a static variable.
- Loading a scene 100 times leaves the GC handle count unchanged.
- A failed or half-written DLL leaves the editor running with the old scripts.
- Rebuilding an asset DLL reloads only the scenes that use it.
- The two-scene test passes.

## 7. Decisions and risks

**Decide before step 10: should C# statics survive a scene change?**

| Option | Good | Bad |
|---|---|---|
| **One domain per scene (recommended)** | Full cleanup, clean start on every Play, selective reload | A score or inventory in a static is lost when the scene changes |
| One shared domain | Statics survive, scenes could share C# objects | Leaks between play sessions remain, and every reload affects all scenes |

Nothing depends on this yet: C# has no call to load a scene. If data must survive later, store it in the engine through a small `GameState` API, or let chosen scenes share a domain. `shared_ptr<ScriptDomain>` allows that without a redesign.

**Risks**

- **The web build has no app domains** (`ST_SCRIPT_HOT_RELOAD 0`), and neither does the `NoDomain` desktop configuration. There, `CreateDomain()` must always return the same shared domain. Instances are still cleaned up with the scene, but **statics are not**. Until scripts have an `OnDestroy` or a reset hook, keep the pool clearing in `DemoPlayer` for the web.
- **The C# test runner assumes one domain.** `CSharpTests.cpp` loads `Test-Scripts.dll` once and keeps a `ScriptClass`, while `NewScene()` runs before each test. From step 10 it must load the DLL into each new scene's domain.
- **Unloading can fail** if a script leaves a thread running. Log it, and don't free the same domain twice.
- **Domains can't share C# objects.** Never pass a `MonoObject*` from one scene to another.
- **Compiling scripts with Roslyn** (`ClassCompiler`) should get a separate long-lived domain for editor tools. Otherwise the compiler has to be loaded again for every scene.
- **`OnCreate` timing (H3)** is related but separate: it runs before physics bodies exist. Fix it after step 6, not together with it.

**Not verified:** none of the proposed classes has been built, the GC handle bug was reproduced in the test program but not in the editor, and the cost of creating many script instances after a reload wasn't measured.
