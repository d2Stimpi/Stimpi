# ScriptEngine: Architecture and Implementation

- **Scope:** `Stimpi/src/Stimpi/Scripting/` (ScriptEngine, ScriptGlue, ScriptGlueTypes, ScriptSerializer), plus code read for context: `Scene/Component.{h,cpp}` (`ScriptComponent` and its ECS observers), `Utils/FileWatcher.{h,cpp}` (hot reload), the C# side of the bridge in `Stimpi-ScriptCore/Source/` (`InternalCalls.cs`, `Scene/Entity.cs`, `Core/CustomAttribudes.cs`), and the callers in `Scene/Scene.cpp`, `Physics/ContactListener.cpp` and `Editor/src/Gui/PlayPanel.cpp`.
- **Date:** 2026-12-21, `main` at `6bf3b5c`. No local changes in scope.
- **Method:** static code reading only. Nothing was built or run.
- **Companion document:** [ScriptEngine_Analysis.md](ScriptEngine_Analysis.md) (findings, gaps, fix order).

---

## 1. Overview

The ScriptEngine hosts the Mono runtime inside the engine DLL and runs C# game scripts. Each entity with a `ScriptComponent` gets one managed object, an instance of a C# class derived from `Stimpi.Entity`. The engine calls that object's `OnCreate`, `OnUpdate` and `OnCollision*` methods. The C# code calls back into the engine through about 90 *internal calls*: static C++ functions registered with Mono under the names that `InternalCalls.cs` declares as `extern`.

Two design ideas explain most of the code:

1. **A reloadable app domain.** Mono's root domain lives for the whole process. All script assemblies are loaded into a child app domain, `StimpiScriptRuntime`. Hot reload throws that domain away and builds a new one, after saving the script field values to YAML so they can be restored.
2. **Entities are referenced by their EnTT handle.** A C# `Entity` carries only `uint ID`, the raw `entt::entity` value. Every internal call looks the entity up again in the *active* scene from that ID. No C++ pointer crosses into C#.

| Item | Value |
|---|---|
| Files | 11 C++ files in scope, 5,489 lines (C# side read for context) |
| Main types | `ScriptEngine` (static), `ScriptClass`, `ScriptInstance`, `ScriptObject`, `ScriptField`, `ScriptProperty`, `ScriptGlue`, `ScriptSeriaizer`, `ScriptComponent` |
| Entry points | `ScriptEngine::Init` (ScriptEngine.cpp:321), `OnScenePlay`/`OnSceneUpdate`/`OnSceneStop` (866/878/898), `OnScriptComponentAdd` (934), `GetScriptInstance` (1013), `Shutdown` (419) |
| Depends on | Mono (embedded, .NET 4.5 profile), `SceneManager`/`Scene` (EnTT), `ResourceManager` (paths), `FileWatcher` + Win32 shell notifications, yaml-cpp, Box2D (through the physics internal calls) |
| Used by | `Application` (init/shutdown), `Scene` (play/update/stop), `ComponentObserver` (ScriptComponent add/remove), `ContactListener` (collision callbacks), editor panels (script fields, class list), `Testing` |

## 2. Files

| File | Lines | Role |
|---|---|---|
| `Stimpi/src/Stimpi/Scripting/ScriptEngine.h` | 306 | Declarations of `ScriptEngine`, `ScriptClass`, `ScriptInstance`, `ScriptObject`, `ScriptField`, `ScriptProperty`, `FieldType` |
| `Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp` | 1618 | All of the above, plus the `Utils` Mono helpers, `AssetAssembly`, `ScriptEngineData` |
| `Stimpi/src/Stimpi/Scripting/ScriptGlue.h` | 16 | `ScriptGlue::RegisterFucntions` / `RegisterComponents` |
| `Stimpi/src/Stimpi/Scripting/ScriptGlue.cpp` | 1778 | The 87 internal-call implementations and their registration |
| `Stimpi/src/Stimpi/Scripting/ScriptGlueTypes.h` | 18 | Managed type and method names shared by C++ (`"Stimpi.Entity"`, `"AttributeLookup"`, …) |
| `Stimpi/src/Stimpi/Scripting/ScriptSerializer.h` | 21 | `ScriptSeriaizer` interface |
| `Stimpi/src/Stimpi/Scripting/ScriptSerializer.cpp` | 200 | YAML (de)serialization of script fields, by field type name |
| `Stimpi/src/Stimpi/Scene/Component.h` | 1196 | `ScriptComponent` (lines 856-973): script name, instance pointer, field snapshot |
| `Stimpi/src/Stimpi/Scene/Component.cpp` | 231 | `ComponentObserver::OnScriptConstruct/OnScriptDestruct` (58-81) |
| `Stimpi/src/Stimpi/Utils/FileWatcher.h` | 39 | Watcher entry and API |
| `Stimpi/src/Stimpi/Utils/FileWatcher.cpp` | 66 | Path → listener dispatch for shell change events |

## 3. Types and responsibilities

```
ScriptEngine (all static; state in file-static ScriptEngineData* s_Data)
 ├─ Mono domains   m_RootDomain "StimpiJitRuntime" (process lifetime)
 │                 m_AppDomain  "StimpiScriptRuntime" (recreated on hot reload)
 ├─ Assemblies     Core   = resources/scripts/Stimpi-ScriptCore.dll  (engine API)
 │                 Client = resources/scripts/Sandbox-Script.dll     (game scripts)
 │                 Asset  = assets/scripts/*.dll → m_AssetAssemblies  (one Entity class each)
 ├─ Class registry m_EntityClasses  name → ScriptClass   (subclasses of Stimpi.Entity)
 │                 m_Classes        name → ScriptClass   (non-entity classes loaded on request)
 ├─ Instances      m_EntityInstances          entt id → ScriptInstance  (editor / load time)
 │                 m_UnorderedEntityInstances entt id → ScriptInstance  (runtime update set)
 │                 m_PriorityEntityInstances  vector                     (runtime, has [ScriptOrder])
 │                 m_EntitiesToRemove         ids queued by C# Entity.Destroy
 └─ m_AttributeLookup  instance of C# Stimpi.AttributeLookup, used to read attributes

ScriptClass     wraps MonoClass*: method lookup, invoke, list of public fields
ScriptInstance  one managed object per entity + cached MonoMethod* for the callbacks
ScriptObject    MonoObject* + pinned GC handle + map name → ScriptField
ScriptField     MonoClassField* wrapper: raw get/set, FieldType, type name
ScriptProperty  MonoProperty* wrapper: getter/setter invoke
ScriptGlue      internal calls (C# → C++) and the component-type registry for Has/Add/Remove
ScriptSeriaizer field type name → (de)serialize function (only Entity and Component today)
ScriptComponent ECS component: script class name, shared_ptr<ScriptInstance>, YAML snapshot
```

### 3.1 ScriptEngine and ScriptEngineData

`ScriptEngine` is a static class. All of its state lives in one heap object, `ScriptEngineData`, reached through a file-static pointer:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:255-273
struct ScriptEngineData
{
	MonoDomain* m_RootDomain = nullptr;
	MonoDomain* m_AppDomain = nullptr;
	// ...
	ScriptClass m_EntityClass; // Used for the Entity class;
	std::vector<std::string> m_ScriptClassNames;
	std::unordered_map<std::string, std::shared_ptr<ScriptClass>> m_EntityClasses;

	// Scene data - Class Instances per entity
	std::shared_ptr<Scene> m_Scene;
	std::unordered_map<uint32_t, std::shared_ptr<ScriptInstance>> m_EntityInstances;
	std::vector<uint32_t> m_EntitiesToRemove;
```

`m_Scene` is the single active scene. A `SceneManager` change listener updates it (ScriptEngine.cpp:326-330), and the runtime-state checks in `CreateScriptInstance` read it.

Class discovery (`LoadClassesFromAssembly`, ScriptEngine.cpp:548) walks the assembly's TypeDef metadata table. It keeps every class for which `mono_class_is_subclass_of(klass, Stimpi.Entity)` is true, under its full name (`Namespace.Class`). The editor's script picker lists these names through `GetScriptClassNames()`.

### 3.2 ScriptClass

`ScriptClass` wraps a `MonoClass*`. When it is constructed, it records the class's **own public fields** (`LoadFields`, ScriptEngine.cpp:1183). `InvokeMethod` is the one place where managed code is called:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:1150-1165
void* ScriptClass::InvokeMethod(MonoObject* instance, MonoMethod* method, void** params)
{
	MonoObject* exception = nullptr;
	MonoObject* returnObj = nullptr;
	void* retVal = nullptr;
	returnObj = mono_runtime_invoke(method, instance, params, &exception);
	if (returnObj)
		retVal = mono_object_unbox(returnObj);

	if (exception)
	{
		mono_print_unhandled_exception(exception);
	}

	return retVal;
}
```

The return value is the unboxed payload of the result, so callers read it as `*(bool*)res`.

### 3.3 ScriptInstance

A `ScriptInstance` is the managed object for one entity. Its constructor allocates the object, runs the default constructor, then calls the one-argument `Entity` constructor to set `ID`, and caches the callback methods by name and parameter count:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:1212-1228
ScriptInstance::ScriptInstance(std::shared_ptr<ScriptClass> scriptClass, Entity entity)
	: m_ScriptClass(scriptClass), m_Entity(entity)
{
	m_Instance = std::make_shared<ScriptObject>(m_ScriptClass->Instantiate());
	m_Constructor = s_Data->m_EntityClass.GetMethod(".ctor", 1);
	m_OnCreateMethod = m_ScriptClass->GetMethod("OnCreate", 0);
	m_OnUpdateMethod = m_ScriptClass->GetMethod("OnUpdate", 1);
	// ...
	void* param = &entity;
	m_ScriptClass->InvokeMethod(m_Instance->GetMonoObject(), m_Constructor, &param);
}
```

A second constructor, `ScriptInstance(std::shared_ptr<ScriptClass>)`, creates a non-entity object. Only `AttributeLookup` uses it.

### 3.4 ScriptObject, ScriptField, ScriptProperty

`ScriptObject` holds a raw `MonoObject*` and a **pinned** GC handle (`GetGCHandle(obj, true)`, ScriptEngine.cpp:1375). The pin keeps the raw pointer valid, because the GC cannot move a pinned object. It builds a `ScriptField` for every public field of the object's class. The static `s_GCHandleCount` counts the live handles for the editor's debug view.

`ScriptField::GetValue/SetValue` are thin wrappers over `mono_field_get_value/set_value`. The caller passes a buffer of the right size. `FieldType` sorts fields into five kinds: float, int, uint, class and struct. Every other Mono type (`bool`, `double`, `string`, arrays, generics) is `UNKNOWN`.

`ScriptObject::GetFieldAsObject(name, createNew)` returns a class-typed field as a new `ScriptObject`. With `createNew = true` and a `null` field, it creates an object of the field's type and stores it in the field.

`ScriptProperty` exists so the serializer can reach the `Component.Entity` property, whose setter is `internal`.

### 3.5 ScriptGlue

`ScriptGlue::RegisterFucntions()` (ScriptGlue.cpp:1652) registers 87 functions with this macro:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptGlue.cpp:25
#define ST_ADD_INTERNAL_CALL(Name)	mono_add_internal_call("Stimpi.InternalCalls::" #Name, Name);
```

Almost every component call follows the same pattern. Look up the active scene, resolve the entity from its ID, check for the component, then read or write it. The return value says whether the component exists:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptGlue.cpp:254-269
static bool QuadComponent_GetPosition(uint32_t entityID, glm::vec2* outPosition)
{
	bool hasComponent = false;
	auto scene = SceneManager::Instance()->GetActiveScene();
	ST_CORE_ASSERT(!scene);
	auto entity = scene->GetEntityByHandle((entt::entity)entityID);
	ST_CORE_ASSERT(!entity);

	if (entity.HasComponent<QuadComponent>())
	{
		*outPosition = entity.GetComponent<QuadComponent>().m_Position;
		hasComponent = true;
	}

	return hasComponent;
}
```

`ST_CORE_ASSERT(x)` terminates the process when `x` is **true** (`Log.h:92-97`), so `ST_CORE_ASSERT(!scene)` means "scene must not be null". Asserts are compiled out when `NDEBUG` is defined.

`RegisterComponents()` (ScriptGlue.cpp:1766) fills three maps keyed by the managed `MonoType*` of each C# component class. These maps back the generic `Entity.HasComponent<T>/AddComponent<T>/RemoveComponent<T>`. The C# name comes from the C++ type name: `"struct Stimpi::QuadComponent"` → `"Stimpi.QuadComponent"`.

| Group | Calls |
|---|---|
| Entity | `HasComponent`, `AddComponent`, `RemoveComponent`, `FindEntityByName`, `FindAllEntitiesByName`, `Remove`, `IsValidEntityID`, `Instantiate`, `InstantiatePrefab`, `GetScriptInstace`, `CreateScriptInstance` |
| Components | Tag (1), Quad (6), Sprite (3), SortingGroup (2), AnimatedSprite (20), RigidBody2D (9), BoxCollider2D (16), Camera (4) |
| Input | 7 (keys, mouse buttons, mouse world position) |
| Physics | 6 (forces, impulses, linear velocity) |
| Collision | 2 (impact velocity, contact array) |

### 3.6 ScriptSeriaizer

The serializer picks a function by the field's **type name**. A field whose object derives from `Stimpi.Component` is treated as `"Stimpi.Component"` (ScriptSerializer.cpp:122-137). Only two kinds of fields are registered:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptSerializer.cpp:156-162
void ScriptSeriaizer::RegisterSirializableTypes()
{
	ST_REGISTER_FIELD_TYPE_SERIALIZE(s_EntityType, EntitySerialize);
	ST_REGISTER_FIELD_TYPE_SERIALIZE(s_ComponentType, ComponentSerialize);
	ST_REGISTER_FIELD_TYPE_DESERIALIZE(s_EntityType, EntityDeserialize);
	ST_REGISTER_FIELD_TYPE_DESERIALIZE(s_ComponentType, ComponentDeserialize);
}
```

Both store the referenced entity's `ID` and `PrefabHandle`. A component field is stored as the entity that owns the component: the serializer reads the component's `Entity` property, and writes it back on load.

### 3.7 ScriptComponent

```cpp
// Stimpi/src/Stimpi/Scene/Component.h:856-862
struct ScriptComponent
{
	std::string m_ScriptName;
	std::shared_ptr<ScriptInstance> m_ScriptInstance;

	// Internal use only, for saving field values when reloading assembly
	YAML::Node m_FieldsSnapshot;
```

- `MakeFieldDataSnapshot()` serializes the instance's fields into `m_FieldsSnapshot`.
- `RestoreFiledData()` writes them back through `PopulateScriptInstanceData`, the same function the scene and prefab loaders use.
- The copy constructor copies the instance pointer and the snapshot, then takes a new snapshot (Component.h:865-871). `Scene::CopyEntity` relies on this to carry field values into the copy.

### 3.8 FileWatcher

`FileWatcher` keeps `(path, listener, handle)` entries. `ProcessShellEvent` calls every listener whose watch path is a substring of the event's file path (FileWatcher.cpp:48-62). The ScriptEngine registers three watchers: the core DLL, the client DLL, and the `assets/scripts` folder.

## 4. Lifecycle and control flow

### 4.1 Initialization

`Application::Init` calls `ScriptEngine::Init()` (`Core/Application.cpp:36`) after the window and GL context exist. `Init` (ScriptEngine.cpp:321-417) does the following, in order:

1. Allocates `s_Data` and caches the active scene. It registers two `SceneManager` listeners: on scene change, refresh `m_Scene`; before a scene is created, `ClearScriptInstances()` (326-338).
2. Resolves **absolute** paths for the core DLL, the client DLL and `assets/scripts`, because the FileWatcher needs them (341-343).
3. `InitMono()` sets the assembly path to `../mono/lib/mono/4.5` and calls `mono_jit_init` (731-740).
4. `LoadAssembly()` creates the app domain and loads core and client **from bytes in memory** (`mono_image_open_from_data_full`, 750-773), so the DLL files are not locked and can be rebuilt while the editor runs.
5. `LoadAssetAsseblies()` loads every file in `assets/scripts` (445-462).
6. `LoadClassesFromAssembly` for core and client (355-356), then `LoadInternalClasses()`, which creates the `AttributeLookup` instance (667-672).
7. Caches `Stimpi.Entity` as `m_EntityClass`, registers the internal calls, the component types and the field serializers (364-368).
8. Registers the hot-reload listeners and the three file watchers (371-416).

### 4.2 Script instances, play, update and stop

**Instance creation** happens whenever a `ScriptComponent` is constructed with a script name. Scene loading, prefab building, the editor, `Entity.Instantiate` and `Entity.Create<T>` all go through the same EnTT signal:

```
entity.AddComponent<ScriptComponent>(...) / storage.push(...)
  → EnTT on_construct → ComponentObserver::OnScriptConstruct      (Component.cpp:58)
  → ScriptEngine::OnScriptComponentAdd                              (ScriptEngine.cpp:934)
       ├─ OnScriptComponentRemove(entity)    drop any previous instance for this id
       └─ CreateScriptInstance(className, entity)                   (958)
            ├─ new ScriptInstance (alloc, default ctor, Entity(uint) ctor)
            ├─ scriptComponent.RestoreFiledData()
            ├─ scene STOPPED → m_EntityInstances[id]
            └─ otherwise     → m_UnorderedEntityInstances[id], then InvokeOnCreate()
  ← component.m_ScriptInstance = returned instance                  (Component.cpp:67)
```

The scene and prefab loaders then call `PopulateScriptInstanceData` with the saved fields (`Scene/SceneSerializer.cpp:87-88`, `Asset/Prefab.cpp:136-137`).

**Play** (editor Play button, `Editor/src/Gui/PlayPanel.cpp:50-56`). The editor saves the scene to `tmp.d2s`, then calls `Scene::OnScenePlay`:

```cpp
// Stimpi/src/Stimpi/Scene/Scene.cpp:477-485
void Scene::OnScenePlay()
{
	ST_PROFILE_FUNCTION();


	if (m_EnableScripting)
		InitializeScripts();

	InitializePhysics();
```

`InitializeScripts` → `ScriptEngine::OnScenePlay` (ScriptEngine.cpp:866-876). That function first splits the instances: classes with `[ScriptOrder]` go to `m_PriorityEntityInstances`, all others to `m_UnorderedEntityInstances` (`InstanceUpdateOrderSorting`, 914-932). Then it calls `OnCreate` on every entry of `m_EntityInstances`. Physics bodies are created next. `m_RuntimeState` becomes `RUNNING` at the very end (Scene.cpp:507).

**Update.** Each frame while `RUNNING`, `Scene::OnUpdate` steps physics, then calls `UpdateScripts` → `ScriptEngine::OnSceneUpdate`:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:883-895
for (auto& instance : s_Data->m_PriorityEntityInstances)
{
	instance->InvokeOnUpdate(ts);
}
for (auto& element : s_Data->m_UnorderedEntityInstances)
{
	auto& instance = element.second;
	instance->InvokeOnUpdate(ts);
}

CleanUpRemovedInstances();

Statistics::SetScriptingTime(Clock::Stop());
```

`Entity.Destroy(id)` from C# does not remove anything right away. It queues the id (`RemoveEntityScriptInstance`, 1048-1054), and `CleanUpRemovedInstances` removes the instance and the entity after the update loop (816-828).

**Stop.** `Scene::OnSceneStop` → `ScriptEngine::OnSceneStop` (898-911) clears `m_EntityInstances`. If a script DLL changed during play, it runs the deferred `ReloadAssembly()`, then clears the runtime sets. The editor then reloads `tmp.d2s` (`PlayPanel.cpp:87-89`), which builds fresh instances through the creation path above.

### 4.3 Shutdown

`Application::Run` calls `ScriptEngine::Shutdown()` after the main loop exits (`Core/Application.cpp:71`):

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:419-429
void ScriptEngine::Shutdown()
{
	ShutdownMono();

	FileWatcher::RemoveWatcher(s_Data->m_CoreScirptPath);
	FileWatcher::RemoveWatcher(s_Data->m_ClientScirptPath);
	FileWatcher::RemoveWatcher(s_Data->m_AssetsScriptPath);

	s_Data = nullptr;
	delete s_Data;
}
```

`ShutdownMono` calls `mono_jit_cleanup` on the app domain and then on the root domain (742-748). At this point the scene, its `ScriptComponent`s and their `ScriptObject`s still exist. They are destroyed later, with the layers and the `SceneManager`.

### 4.4 Hot reload

- **Core or client DLL changed** (`m_OnScriptUpdated`, 371-387). If the scene is `STOPPED` and the event is `SH_UPDATED`, `ReloadAssembly()` runs immediately (491-515):
  1. Snapshot all script fields to YAML.
  2. Switch to the root domain, run a GC, finalize, then `mono_domain_try_unload` the app domain. Clear every class registry, including the asset assemblies.
  3. Create a new domain, load core and client, rediscover their classes, `LoadInternalClasses()`, reload the asset assemblies.
  4. Rebuild `m_EntityClass`, re-register the internal calls and components.
  5. `CreateScriptInstances()`: a new instance for every `ScriptComponent`, then restore its snapshot (843-859).

  If the scene is playing or paused, the reload is postponed to `OnSceneStop` (`m_DeferreAsemblyReload`).
- **Asset script created or updated** (`m_OnAssetScriptsUpdated`, 389-412). `ReloadAssetAssembly(path)` loads the DLL into the **current** domain and re-registers its entity class (517-530). Rename and delete events are only logged.

### 4.5 Collision callbacks

Box2D reports contacts through `ContactListener` while `b2World::Step` is running. `ContactListener::InvokeCollisionEventMethod` (`Physics/ContactListener.cpp:33-63`) looks up the owner's instance with `ScriptEngine::GetScriptInstance` and calls `InvokeOnCollisionBegin/End/PreSolve/PostSolve` synchronously. The C++ `Collision` object is passed by pointer. The C# `Collision` struct mirrors only its first two fields, `OwnerID` and `OtherID`:

```csharp
// Stimpi-ScriptCore/Source/Stimpi/Physics/Collision.cs:20-23
public struct Collision
{
    public uint OwnerID;            // To mirror C++ struct layout
    public uint OtherID;            // ID of colliding Entity
```

The return value of `OnCollisionPreSolve` enables or disables the contact (`ContactListener.cpp:163-170`).

## 5. Data and state

| State | Lives in | Written by | Read by | Lifetime |
|---|---|---|---|---|
| Mono domains, assemblies, images | `s_Data` | `Init`, `ReloadAssembly` | everything | process / until reload |
| `m_EntityClasses`, `m_ScriptClassNames` | `s_Data` | class discovery | instance creation, editor script picker | until reload |
| `m_EntityInstances` | `s_Data` | `CreateScriptInstance` (scene `STOPPED`), `OnScriptComponentRemove` | `OnScenePlay`, `GetScriptInstance`, `GetManagedInstance` | cleared on scene pre-create and on stop |
| `m_UnorderedEntityInstances`, `m_PriorityEntityInstances` | `s_Data` | `InstanceUpdateOrderSorting`, runtime `CreateScriptInstance` | `OnSceneUpdate` | one play session |
| `ScriptComponent::m_ScriptInstance` | ECS component | `OnScriptConstruct`, `CreateScriptInstances` | serialization, editor | component lifetime (shared with the maps above) |
| `ScriptComponent::m_FieldsSnapshot` | ECS component | copy ctor, `MakeInstanceDataSnapshot` | `RestoreFiledData` | component lifetime |
| internal-call component maps | file statics in ScriptGlue.cpp | `RegisterComponents` | `Entity_Has/Add/RemoveComponent` | process (new keys added on each reload) |
| field (de)serializer maps | file statics in ScriptSerializer.cpp | `RegisterSirializableTypes` | `ScriptSeriaizer` | process |

**Ownership.** `ScriptInstance` is shared (`std::shared_ptr`) between the engine's maps and the `ScriptComponent`. Each `ScriptObject` owns one pinned GC handle and frees it in its destructor. `MonoClass*`, `MonoMethod*` and `MonoClassField*` pointers are borrowed from Mono and become invalid when the app domain is unloaded.

**Threads.** Everything runs on the main thread. File change events come from Win32 shell notifications that are delivered to the SDL window's subclassed window procedure (`Core/Window.cpp:15-28`), which calls `FileWatcher::ProcessShellEvent` directly. So hot reload runs on the main thread between frames. Collision callbacks run on the main thread inside `b2World::Step`.

## 6. Serialization and file formats

A `ScriptComponent` is saved inside the entity's YAML map. Each field the serializer understands is written under the key `Field`. The demo scene shows the format:

```yaml
# assets/scenes/Demo/DemoScene.d2s:74-88
    ScriptComponent:
      ScriptName: Demo.DemoPlayer
      ScriptFields:
        Field:
          Type: FIELD_TYPE_CLASS
          FieldTypeName: Stimpi.Entity
          Name: Cursor
          FieldData:
            ID: 4
        Field:
          Type: FIELD_TYPE_CLASS
          FieldTypeName: Stimpi.Entity
          Name: Camera
          FieldData:
            ID: 1
```

Files written by the current code also contain `PrefabHandle` under `FieldData` (ScriptSerializer.cpp:34-35). `ID` is the raw EnTT handle of the referenced entity. `PrefabHandle` is the prefab asset UUID when the field refers to a prefab instead of an entity. Fields of other types (`float`, `int`, `Vector2`, …) are not saved.

## 7. Integration points

| Direction | Mechanism | Where |
|---|---|---|
| Engine → scripts | `ScriptEngine::OnScenePlay/OnSceneUpdate/OnSceneStop` | `Scene/Scene.cpp:652, 667, 683` |
| ECS → engine | `on_construct`/`on_destroy` of `ScriptComponent` | `Scene/Component.cpp:58-81`, registered at 175 and 187 |
| Physics → scripts | `GetScriptInstance` + `InvokeOnCollision*` | `Physics/ContactListener.cpp:33-63` |
| Scripts → engine | internal calls registered by `ScriptGlue::RegisterFucntions`, declared in `InternalCalls.cs` | `ScriptGlue.cpp:1652-1764` |
| Loaders → engine | `PopulateScriptInstanceData` | `Scene/SceneSerializer.cpp:88`, `Asset/Prefab.cpp:137` |
| Editor → engine | `GetScriptClassNames`, `GetScriptClassByName`, `GetScriptInstance`, `ScriptField` get/set | `Editor/src/Gui/Panels/SceneHierarchyWindow.cpp:610-647`, `ScriptFieldFragment.cpp` |
| File system → engine | `FileWatcher` listeners | `ScriptEngine.cpp:371-416`, `Core/Window.cpp:26` |
| Debug views | `GetGCUsedSize`, `GetGCHeapSize`, `GetGCHandleCount`, `ForceGCCollect` | ScriptEngine.cpp:1091-1110 |

## 8. Usage examples

**A game script** derives from `Stimpi.Entity` and overrides the callbacks. Public fields of type `Entity` or a component type can be set in the editor and are saved with the scene. This is a real script from the client assembly:

```csharp
// Sandbox-Script/Source/Demo/Player/DemoPlayer.cs:34-35
        public Entity Camera;
        public Entity Cursor;
```

A minimal script (illustrative):

```csharp
// Example (not from the codebase)
using Stimpi;

[ScriptOrder(Priority = 10)]
public class Mover : Entity
{
    public Entity Target;

    public override void OnUpdate(float ts)
    {
        var quad = GetComponent<QuadComponent>();
        if (quad != null && Input.IsKeyDown(KeyCode.KEY_D))
            quad.Position += new Vector2(5.0f * ts, 0.0f);
    }
}
```

**From C++**, engine code reaches a script through its instance:

```cpp
// Example (not from the codebase)
if (auto instance = ScriptEngine::GetScriptInstance(entity))
{
    for (auto& [name, field] : instance->GetFields())
        ST_CORE_INFO("{} : {}", name, field->GetFieldTypeName());
}
```

## 9. Extension guide

**Add an internal call:**

1. Write a `static` function in `ScriptGlue.cpp` with C-compatible parameters. `ref`/`out` C# parameters arrive as pointers. `string` arrives as `MonoString*`, `Type` as `MonoReflectionType*`.
2. Register it in `ScriptGlue::RegisterFucntions` with `ST_ADD_INTERNAL_CALL(Name)`.
3. Declare it in `Stimpi-ScriptCore/Source/InternalCalls.cs` with `[MethodImpl(MethodImplOptions.InternalCall)] extern`, using **the same name** and a matching signature. Nothing checks this at build time. A wrong name fails only when the method is called, and a wrong parameter kind (value vs `ref`) passes garbage without any error.
4. Wrap it in a C# API class (`Components.cs`, `Physics.cs`, …).
5. Rebuild `Stimpi-ScriptCore`. The editor hot-reloads it.

**Expose a new component to C#:** use the `add-component` skill. On the scripting side, add a C# class deriving from `Component` with the same name, and add `RegisterComponent<XComponent>()` to `ScriptGlue::RegisterComponents`.

**Support a new serializable field type:** write `XSerialize`/`XDeserialize` in `ScriptSerializer.cpp`, register them under the managed type's full name, and add an editor fragment in `ScriptFieldFragment.cpp`.

## 10. Glossary

| Term | Meaning |
|---|---|
| Root domain | Mono's first domain, created by `mono_jit_init`. Never unloaded |
| App domain | `StimpiScriptRuntime`, the child domain that holds all script assemblies. Unloaded on hot reload |
| Core assembly | `Stimpi-ScriptCore.dll`, the C# engine API (`Entity`, components, `InternalCalls`) |
| Client assembly | `Sandbox-Script.dll`, the game's scripts |
| Asset assembly | A DLL in `assets/scripts/` (for example `Demo-Script.dll`), generated or built separately, expected to hold one entity class |
| Internal call | A C++ function that C# calls through an `extern` method marked `MethodImplOptions.InternalCall` |
| Entity ID | The raw `entt::entity` value of an entity, as a `uint`. 0 is reserved as invalid (`Scene.cpp:75`) |
| Snapshot | YAML copy of a script's serializable fields, kept on the `ScriptComponent` so a new instance can be filled after reload or copy |
| Priority / unordered instances | The runtime split of instances by whether their class has `[ScriptOrder]` |
