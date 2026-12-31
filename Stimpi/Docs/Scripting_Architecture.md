# Scripting: Technical Documentation

- **Scope:** the C# scripting system: `Stimpi/src/Stimpi/Scripting/`, its C# side `Stimpi-ScriptCore`, and the places where the engine and the editor use it.
- **Date:** 2026-12-31, branch `SandboxScriptAsset`.
- **Audience:** developers who change the engine, add script API functions, or write C++ code that works with scripts.

Code snippets are shortened. The file named with each snippet has the full version.

## Contents

1. [Overview](#1-overview)
2. [Mono in five minutes](#2-mono-in-five-minutes)
3. [Architecture](#3-architecture)
4. [The classes in detail](#4-the-classes-in-detail)
5. [How Mono is embedded](#5-how-mono-is-embedded)
6. [Integration into the engine](#6-integration-into-the-engine)
7. [Lifecycle](#7-lifecycle)
8. [Calls between C++ and C#](#8-calls-between-c-and-c)
9. [Script fields and saving](#9-script-fields-and-saving)
10. [Hot reload](#10-hot-reload)
11. [Errors, threads and memory](#11-errors-threads-and-memory)
12. [Build variants](#12-build-variants)
13. [How to](#13-how-to)
14. [Testing and debugging](#14-testing-and-debugging)
15. [Known limitations](#15-known-limitations)
16. [Reference](#16-reference)

---

## 1. Overview

Game logic in Stimpi is written in C#. A script is a class derived from `Stimpi.Entity`. The engine creates one C# object for each entity that has a `ScriptComponent`, and calls its methods when the scene plays:

```csharp
using Stimpi;

[ScriptOrder(Priority = 1)]             // optional: lower values are updated first
public class Player : Entity
{
    public Entity Target;               // set in the inspector, saved with the scene

    private QuadComponent _quad;
    private float _speed = 20.0f;

    public override void OnCreate()
    {
        _quad = GetComponent<QuadComponent>();
    }

    public override void OnUpdate(float ts)
    {
        if (Input.IsKeyPressed(KeyCode.KEY_D))
            _quad.Position += new Vector2(_speed * ts, 0.0f);
    }

    public override void OnCollisionBegin(Collision collision)
    {
        Entity.Destroy(collision.OtherID);
    }
}
```

The C# code runs in Mono, which is embedded in the engine DLL.

![Overview of the scripting system](images/Scripting/01_overview.svg)

Four rules explain most of the design:

| Rule | What it means |
|---|---|
| **Scripts belong to a scene.** | Each `Scene` owns its script instances and a separate Mono app domain. Destroying the scene frees all of it. |
| **A Mono pointer is only valid in its domain.** | Classes, methods and objects are never stored in static variables, and never passed from one scene to another. |
| **C++ enters C# through a scope.** | A `ScriptScope` says which scene and which domain are current. Internal calls take their scene from it. |
| **C# only knows entity ids.** | A C# `Entity` holds a number, not a C++ pointer. Each call into the engine looks the entity up again. |

## 2. Mono in five minutes

This document uses the following Mono terms.

| Term | Meaning |
|---|---|
| **Runtime** | The Mono virtual machine: JIT compiler, garbage collector, reflection. It can be started only once per process. |
| **Assembly** | A compiled C# DLL. Its **image** (`MonoImage`) is the metadata: types, methods, fields. |
| **App domain** | An isolated container inside the runtime. Each domain loads its own copy of an assembly, with its own static variables. An assembly can't be unloaded alone, only together with its whole domain. |
| **Root domain** | The first domain. It exists until the runtime is stopped. |
| **Current domain** | The domain in which Mono loads assemblies, creates objects and runs code at this moment. |
| **GC handle** | Tells the garbage collector that C++ still uses an object. A *pinned* handle also keeps the object at the same address. |
| **Internal call** | A C# method without a body, declared `extern`. Mono runs a registered C++ function instead. |

The app domain matters most. Since an assembly can only be unloaded with its domain, **the domain is the smallest unit that can be reloaded or cleaned up**. That is why each scene has its own.

## 3. Architecture

### 3.1 Ownership

Objects belong to one of two lifetimes: the process or the scene.

![Ownership and lifetimes](images/Scripting/02_ownership.svg)

Destruction follows ownership, and no manual cleanup is needed. The order inside a scene matters: GC handles have to be released before the app domain is unloaded. The order of the members guarantees this, because C++ destroys them from last to first:

```cpp
// SceneScripts.h
// Declared first, so that they are destroyed before the domain is unloaded
std::shared_ptr<ScriptDomain> m_Domain;
std::unordered_map<uint32_t, std::shared_ptr<ScriptInstance>> m_Instances;	// by entity ID
```

```cpp
// ScriptDomain.h
AppDomain m_AppDomain;	// First, to be unloaded after everything else is destroyed
```

### 3.2 Domains

![Mono app domains](images/Scripting/03_domains.svg)

| Domain | Created | Unloaded |
|---|---|---|
| Root | When `ScriptRuntime` starts Mono | When Mono stops |
| Scene | With the first script instance of the scene. A scene without scripts has none. | With the scene, or on a reload |
| Tool | On the first call of `GetToolDomain()`, for code that has no scene | On a reload of an assembly it uses, or at shutdown |
| Catalog | Each time the class names are read | Right after that |

**Consequence for game code:** C# static variables start fresh in every scene, and each time Play is pressed. Two open scenes don't share them.

### 3.3 Who does what

| Class | Lifetime | Responsibility |
|---|---|---|
| `ScriptRuntime` | Process | Starts and stops Mono, creates domains, decides when to reload |
| `ScriptCatalog` | Process | Knows which DLL each script class is in, without keeping the DLLs loaded |
| `ScriptDomain` | Scene | One app domain with its assemblies, classes and component types |
| `AppDomain`, `AppDomainScope` | Owner / block | Create and unload a Mono domain; make it the current one |
| `SceneScripts` | Scene | The script instances of a scene: create, update, remove |
| `ScriptScope` | One block of C++ code | The current scene and domain |
| `ScriptClass` | Domain | A C# class: methods, fields, script order |
| `ScriptInstance` | Entity | A C# script object and its engine callbacks |
| `ScriptObject`, `ScriptField`, `ScriptProperty` | Owner | Access to any C# object and its members |
| `GCHandle` | Owner | Keeps a C# object alive and at the same address |
| `ScriptSerializer` files | None (functions) | Script fields to YAML and back |
| `ScriptGlue`, `Glue/*.cpp` | None (functions) | The C++ side of the script API |
| `MonoUtils` | None (functions) | Checked calls, assembly loading, strings, garbage collector statistics |

### 3.4 Files

```text
Stimpi/src/Stimpi/Scripting/
  ScriptRuntime.h/.cpp      Mono start and stop, file watching, reload
  ScriptCatalog.h/.cpp      class name -> DLL path
  ScriptDomain.h/.cpp       app domain, assemblies, class lookup
  AppDomain.h/.cpp          RAII wrappers for a Mono domain
  SceneScripts.h/.cpp       script instances of one scene
  ScriptScope.h/.cpp        current scene and domain
  ScriptClass.h/.cpp        a C# class
  ScriptInstance.h/.cpp     a script object of an entity
  ScriptObject.h/.cpp       ScriptObject, ScriptField, ScriptProperty
  ScriptSerializer.h/.cpp   script fields <-> YAML
  GCHandle.h/.cpp           pinned GC handle
  MonoUtils.h/.cpp          helpers around the Mono API
  MonoTypes.h               forward declarations, so that headers don't include Mono
  ScriptGlue.h/.cpp         registers everything in Glue/
  ScriptGlueTypes.h         names of C# types and methods used by C++
  Glue/                     internal calls: Entity, Rendering, Physics, Input, Containers

Stimpi-ScriptCore/Source/   the C# API, builds Stimpi-ScriptCore.dll
Sandbox-Script/Source/      the game scripts, builds Sandbox-Script.dll
assets/scripts/             the asset DLLs that the engine loads
```

## 4. The classes in detail

### 4.1 ScriptRuntime

The single entry point of the system, owned by `Application`. The constructor brings everything up:

```cpp
// ScriptRuntime.cpp
ScriptRuntime::ScriptRuntime()
{
	s_Runtime = this;

	m_CorePath = NormalizePath(ProjectManager::GetActiveProject()->GetScriptsDir() / s_CoreAssemblyName);
	m_AssetScriptsPath = NormalizePath(ProjectManager::GetActiveProject()->GetAssetsDir() / "scripts");

	StartMono();
	ScriptGlue::RegisterFunctions();	// Once, Mono keeps them for every app domain
	ScriptSerializer::RegisterSerializableTypes();
	BuildCatalog();
	AddFileWatchers();
}
```

The project has to be loaded before, because the paths come from it.

| Function | Use |
|---|---|
| `Get()`, `Exists()` | Global access. Scenes are created in many places, so they find the runtime this way. |
| `GetCatalog()` | The class names, for example for the class list in the inspector |
| `CreateDomain()` | A new domain for a scene. Called by `SceneScripts` |
| `GetToolDomain()` | A domain for code without a scene, such as editor tools |
| `Update()` | Once per frame and when a scene stops: applies file changes |
| `ReloadAssembly()` | Reloads the scripts of all scenes. Waits while a scene is playing |
| `ReloadAssetAssembly(path)` | Reloads only the scenes that use this DLL |
| `AddScriptAssembly(path)` | Adds a DLL from outside the project. The tests use it |

`ScriptRuntime` also keeps a list of all `SceneScripts`. It doesn't own them; they add and remove themselves.

### 4.2 ScriptCatalog

The catalog maps a class name such as `Demo.DemoPlayer` to the DLL that contains it. It holds only strings and paths, so it stays valid when domains come and go.

To read the names, it loads the DLLs into a temporary domain and lists all classes derived from `Stimpi.Entity`:

```cpp
// ScriptCatalog.cpp
AppDomain temporaryDomain;
AppDomainScope domainScope(temporaryDomain.Get());
...
MonoClass* entityClass = MonoUtils::FindClass(assemblies.front().second, s_CoreNamespace, "Entity");
...
for (MonoClass* monoClass : MonoUtils::GetDerivedClasses(assembly, entityClass))
	entry.m_ClassNames.push_back(MonoUtils::GetFullName(monoClass));
```

This has two benefits. The inspector can list every script class although most DLLs are not loaded. And a scene only loads the DLLs that it uses.

Rules:

- If the core DLL was known and can't be read any more, `Build`, `Update` and `Remove` return `false` and change nothing.
- If two DLLs contain a class with the same full name, the last one is used and a warning is logged.
- A second DLL with the same assembly name, such as a copy, is skipped with an error.
- Asset DLLs can use types from core, but not from each other. Code that several DLLs need belongs in `Stimpi-ScriptCore`.

### 4.3 ScriptDomain

Everything that Mono loads for one scene. There are two kinds of script DLLs:

| | Core | Asset DLL |
|---|---|---|
| File | `Stimpi-ScriptCore.dll` | `Sandbox-Script.dll`, `Demo-Script.dll`, any other DLL |
| Folder | `resources/scripts/` | `assets/scripts/` |
| Content | The script API | Game scripts |
| Loaded | With the domain | When one of its classes is used |
| Required | Yes | No |

`Sandbox-Script` has no special role. A project can have any number of asset DLLs, and the engine doesn't know their names.

Other classes ask `ScriptDomain` for classes, strings and reflection types.

```cpp
// ScriptDomain.cpp
bool ScriptDomain::LoadCore(const std::filesystem::path& corePath)
{
	AppDomainScope scope(GetMonoDomain());

	m_CoreAssembly = MonoUtils::LoadAssembly(corePath);
	if (m_CoreAssembly == nullptr)
		return false;

	m_EntityBaseClass = std::make_shared<ScriptClass>(s_CoreNamespace, "Entity", m_CoreAssembly);
	m_AttributeLookup = std::make_unique<ScriptInstance>(...);
	ScriptGlue::RegisterComponents(GetCoreImage(), m_ComponentTypes);

	m_Assemblies[corePath] = m_CoreAssembly;
	return true;
}
```

- **Core** is loaded when the domain is created.
- **Asset DLLs** are loaded the first time one of their classes is needed. `FindEntityClass` asks the catalog for the path, then calls `GetAssembly`.
- **A failed load is remembered**, so that it isn't tried again on each lookup. `RetryAssembly` clears that.
- **Classes are cached** by their full name, so all instances of a class share one `ScriptClass`.

### 4.4 SceneScripts

The script instances of one scene. `Scene` creates it in its constructor and reaches it through `Scene::GetScripts()`.

| Function | Called by | Effect |
|---|---|---|
| `CreateInstance(entity)` | `ComponentObserver`, inspector | Creates the C# object, restores its fields, calls `OnCreate` if the scene is playing |
| `RemoveInstance(id)` | `ComponentObserver` | Releases the C# object |
| `GetInstance(id)` | Physics, glue, editor | The instance of an entity, or `nullptr` |
| `OnPlay`, `OnUpdate`, `OnStop` | `Scene` | Run the scripts |
| `RemoveEntityAfterUpdate(id)` | `Entity.Destroy` in C# | Marks an entity for removal |
| `SaveFields(entity)` | Scene and prefab saving, copying | Copies the field values to the `ScriptComponent` |
| `Reload`, `Unload` | `ScriptRuntime` | Replace or release the domain |

**Update order.** Instances are sorted by the `[ScriptOrder]` priority, lowest first. Instances with the same priority keep the order in which they were created. Classes without the attribute come last.

**Changes during the update.** Scripts can create and destroy entities at any time, so the list that is being iterated must not change:

- The update list holds `weak_ptr`s. An instance that was removed is skipped.
- New instances go into a second list, which is merged in before the next update.
- `Entity.Destroy` only marks the entity. It is removed after all scripts have been updated.

```cpp
// SceneScripts.cpp, OnUpdate
RefreshUpdateList();
for (auto& entry : m_UpdateList)
{
	if (auto instance = entry.m_Instance.lock())
		instance->InvokeOnUpdate(ts);
}
RemoveEntities();
```

### 4.5 ScriptScope

Internal calls are plain C functions. Mono passes them the arguments from C#, but no information about which scene the script belongs to. `ScriptScope` provides it:

```cpp
// ScriptInstance.cpp
void ScriptInstance::InvokeOnUpdate(float ts)
{
	ScriptScope scope(m_Entity.GetScene());
	void* param = &ts;
	if (m_OnUpdateMethod)
		m_ScriptClass->InvokeMethod(m_Instance->GetMonoObject(), m_OnUpdateMethod, &param);
}
```

A scope sets three things and restores the previous values in its destructor:

1. the current scene, read with `ScriptScope::GetScene()`
2. the current `ScriptDomain`, read with `ScriptScope::GetDomain()`
3. the current Mono domain, with `mono_domain_set`

Scopes can be nested. For example, a script in scene A runs while a scope of scene B is opened and closed; after that, scene A is current again.

`ScriptInstance` and `SceneScripts` open a scope themselves. **Other code that uses `ScriptObject` or `ScriptField` has to open one**, as the inspector does. In debug builds, `MonoUtils::InvokeChecked` stops with an error if an object is used in the wrong domain.

### 4.6 ScriptClass, ScriptInstance, ScriptObject

These three wrap C# types and objects.

| Class | Wraps | Main functions |
|---|---|---|
| `ScriptClass` | `MonoClass*` | `Instantiate`, `GetMethod`, `InvokeMethod`, `GetPropertyByName`, `GetScriptOrder` |
| `ScriptObject` | `MonoObject*` and a `GCHandle` | `GetFieldValue`, `SetFieldValue`, `GetFieldAsObject`, `GetFields` |
| `ScriptInstance` | A `ScriptObject` with its `ScriptClass` and entity | `InvokeOnCreate`, `InvokeOnUpdate`, `InvokeOnCollision...`, `InvokeMethod` |

`ScriptInstance` looks up the engine callbacks once, when it is created. A frame then only invokes them.

`ScriptClass::InvokeMethod` returns values by copying them. It checks the type first, because unboxing a wrong type would abort the process:

```cpp
bool hasOrder = false;
if (attributeLookup->InvokeMethod("GetScriptOrderAttributeValue", 2, params, hasOrder) && hasOrder)
	m_ScriptOrder = order;
```

### 4.7 GCHandle

A move-only type that creates a pinned GC handle and frees it in the destructor. Without a handle, the garbage collector could free an object that only C++ knows about.

`GCHandle::GetCount()` returns the number of handles in use. It is a simple check for leaks: the number has to be the same before and after a scene is loaded and closed.

## 5. How Mono is embedded

### 5.1 Start and stop

```cpp
// ScriptRuntime.cpp, desktop
mono_set_assemblies_path(MONO_LIB_PATH);	// "../mono/lib/mono/4.5"
m_RootDomain = mono_jit_init("StimpiJitRuntime");
...
mono_jit_cleanup(m_RootDomain);
```

The library path is relative, so the executables have to run from a project folder such as `Stimpi/Editor/`. After `mono_jit_cleanup`, Mono can't be started again in the same process. For this reason there is exactly one `ScriptRuntime` per process.

### 5.2 Domains

```cpp
// AppDomain.cpp
AppDomain::AppDomain()
{
	m_Domain = mono_domain_create_appdomain((char*)"StimpiScriptRuntime", nullptr);
	s_DomainCount++;
}

AppDomain::~AppDomain()
{
	mono_gc_collect(mono_gc_max_generation());
	mono_domain_finalize(m_Domain, 2000);
	mono_gc_collect(mono_gc_max_generation());

	MonoObject* exception = nullptr;
	mono_domain_try_unload(m_Domain, &exception);
	...
}
```

A domain must not be the current one while it is unloaded, which a debug assert checks. If unloading fails, the error is logged and the domain stays in the count that `AppDomain::GetCount()` returns.

### 5.3 Loading assemblies

`MonoUtils::LoadAssembly` reads the DLL into memory and loads it from there. The file isn't locked, so Visual Studio can overwrite it while the editor is running. Files that are missing, empty, cut off or not an assembly give `nullptr` and an error in the log.

Mono doesn't replace an assembly inside a domain. If an assembly with the same name is already loaded, Mono returns the old one. A changed DLL therefore always needs a new domain.

### 5.4 Calling C\#

All calls go through one function:

```cpp
// MonoUtils.cpp
bool MonoUtils::InvokeChecked(MonoMethod* method, MonoObject* instance, void** params, MonoObject** outResult)
{
	ST_CORE_ASSERT_MSG(instance && mono_object_get_domain(instance) != mono_domain_get(),
		"C# object used without a ScriptScope of its scene");

	MonoObject* exception = nullptr;
	MonoObject* result = mono_runtime_invoke(method, instance, params, &exception);
	if (exception)
	{
		LogException(exception);
		return false;
	}

	if (outResult)
		*outResult = result;
	return true;
}
```

> `ST_CORE_ASSERT_MSG` fires when its condition is **true**.

## 6. Integration into the engine

| Engine part | File | How it uses scripting |
|---|---|---|
| `Application` | `Core/Application.cpp` | Owns `ScriptRuntime`, calls `Update()` once per frame |
| `Scene` | `Scene/Scene.cpp` | Owns `SceneScripts`, calls it on play, update and stop |
| `ScriptComponent` | `Scene/Component.h` | Holds the class name and the saved field values |
| `ComponentObserver` | `Scene/Component.cpp` | Creates and removes the instance with the component |
| `ContactListener` | `Physics/ContactListener.cpp` | Forwards Box2D contacts to the scripts |
| `SceneSerializer`, `Entity`, `Prefab` | `Scene/`, `Asset/` | Save fields before writing YAML |
| `FileWatcher` | `Utils/FileWatcher.cpp` | Reports changed DLLs |
| Inspector | `SceneHierarchyWindow.cpp`, `ScriptFieldFragment.cpp` | Selects the class, edits the fields |
| Play panel | `PlayPanel.cpp` | Play, pause, step and stop |
| Stats window | `EditorConfig.cpp` | GC statistics and a reload button |

### 6.1 Application

```cpp
// Application.h
std::unique_ptr<ScriptRuntime> m_ScriptRuntime;	// Before the layers, they can own scenes
LayerStack m_LayerStack;
```

```cpp
// Application.cpp
void Application::RunFrame()
{
	Timestep ts = Time::Instance()->DeltaTime();

	ProcessEvents();
	m_ScriptRuntime->Update();	// reload, if script files changed
	m_LayerStack.Update(ts);	// the scene is updated here
	...
}
```

### 6.2 ScriptComponent

The component holds only data. The C# object is in `SceneScripts`.

```cpp
// Component.h
struct ScriptComponent
{
	std::string m_ScriptName;	// full name, for example "Demo.DemoPlayer"

	// Field values set on each new instance. They are kept if the script class can't be found
	std::shared_ptr<const YAML::Node> m_SavedFields;
	...
};
```

EnTT calls the observer when the component is added or removed. This covers scene loading, prefabs, copies, the editor and scripts, without special code in each of them:

```cpp
// Component.cpp
void ComponentObserver::OnScriptConstruct(entt::registry& reg, entt::entity ent)
{
	Entity entity = { ent, m_Scene };
	if (!entity.GetComponent<ScriptComponent>().m_ScriptName.empty())
		m_Scene->GetScripts()->CreateInstance(entity);
}

void ComponentObserver::OnScriptDestruct(entt::registry& reg, entt::entity ent)
{
	Entity entity = { ent, m_Scene };
	m_Scene->GetScripts()->RemoveInstance(entity);
}
```

### 6.3 Physics

`ContactListener` gets each contact from Box2D and calls the scripts of both entities, each with its own `Collision` data. If one of them returns `false` from `OnCollisionPreSolve`, the contact is ignored for that physics step.

`OnCollisionEnd` is also called when an entity is destroyed during a contact. `Scene::RemoveEntity` removes the physics body first, while the entity is still complete.

### 6.4 Copies and prefabs

`Scene::CopyEntity` copies the `ScriptComponent` last, after saving the field values of the source. When `OnCreate` of the copy runs, all other components exist and the fields are set.

The prefab window has its own scene with scripting switched off (`SetScriptingEnabled(false)`). Instances exist there, so that fields can be edited, but the scripts never run.

## 7. Lifecycle

### 7.1 Creating a script instance

This happens in edit mode as well. Without an instance, the inspector would have no fields to show.

![Creating a script instance](images/Scripting/04_create_instance.svg)

Two details matter for script authors:

- **In the C# constructor, `ID` is still 0.** The engine sets it right after. Code that uses the entity belongs in `OnCreate`.
- **Fields are set before `OnCreate`**, so values from the inspector can be used there.

If the class isn't found, the entity simply has no instance. The error is logged, and the saved fields stay in the component.

### 7.2 Play and stop

![Edit, play and stop](images/Scripting/07_play.svg)

- **Play:** the editor saves the scene to `tmp.d2s`, then calls `Scene::OnScenePlay()`. All scripts get `OnCreate` in update order. The physics bodies are created after that.
- **Pause and Step:** a paused scene doesn't update. Step runs a single frame, but in a different order: scripts first, then physics. A paused scene still counts as playing, so a reload waits.
- **Stop:** the scripts stop, and a waiting reload is applied. The editor then loads `tmp.d2s` into a **new** `Scene`, which also gets a new domain. Changes made during play are gone, including those to static variables.

Scripts have no `OnDestroy` callback.

### 7.3 One frame

![One frame](images/Scripting/05_frame.svg)

Collision callbacks run before `OnUpdate` in the same frame. When a script destroys an entity in a collision callback, the entity is removed after the script update of that frame.

An entity created during the script update gets `OnCreate` immediately and its first `OnUpdate` in the next frame.

### 7.4 Closing a scene

When the last `shared_ptr` to a scene is released, `~SceneScripts` removes it from the runtime. Then the instances and their GC handles are destroyed, and the domain is unloaded with its assemblies and static variables.

### 7.5 Shutdown

![Shutdown order](images/Scripting/10_shutdown.svg)

The active scene is held by the `SceneManager` singleton, which outlives the application. `~Application` therefore releases it explicitly:

```cpp
// Application.cpp
Application::~Application()
{
	// Scenes have to be destroyed before the script runtime. The layers release theirs in ~LayerStack
	SceneManager::Instance()->CloseScene();
}
```

If a scene with scripts still exists when `ScriptRuntime` is destroyed, its scripts are unloaded and a warning is logged.

## 8. Calls between C++ and C\#

### 8.1 From C# to C++

![An internal call](images/Scripting/06_internal_call.svg)

A property of a component is a good example. It exists in three places.

**1. The C# API**, used by scripts:

```csharp
// Stimpi-ScriptCore/Source/Stimpi/Scene/Components.cs
public Vector2 Position
{
    set
    {
        if (!InternalCalls.QuadComponent_SetPosition(Entity.ID, ref value))
            Console.WriteLine($"Entity {Entity.ID} does not have QuadComonent (set pos)");
    }
}
```

**2. The declaration** without a body:

```csharp
// Stimpi-ScriptCore/Source/InternalCalls.cs
[MethodImplAttribute(MethodImplOptions.InternalCall)]
public extern static bool QuadComponent_SetPosition(uint entityID, ref Vector2 position);
```

**3. The C++ function** and its registration:

```cpp
// Scripting/Glue/RenderingGlue.cpp
static bool QuadComponent_SetPosition(uint32_t entityID, glm::vec2* position)
{
	auto scene = ScriptScope::GetScene();
	auto entity = scene->GetEntityByHandle((entt::entity)entityID);
	...
}

ST_ADD_INTERNAL_CALL(QuadComponent_SetPosition);
```

The macro registers the function as `Stimpi.InternalCalls::QuadComponent_SetPosition`. **Nothing checks that both signatures match.** A missing registration throws an exception at the first call. A wrong parameter type silently corrupts data.

There are 93 internal calls:

| File | Calls | Content |
|---|---|---|
| `EntityGlue.cpp` | 12 | Components, find, create, destroy, tag |
| `RenderingGlue.cpp` | 35 | Quad, sprite, sorting, animation, camera |
| `PhysicsGlue.cpp` | 33 | Rigid bodies, colliders, contacts |
| `InputGlue.cpp` | 7 | Keyboard and mouse |
| `ContainersGlue.cpp` | 6 | Spatial hash grid |

### 8.2 Data types

| C++ | C# parameter | Note |
|---|---|---|
| `uint32_t` entity handle | `uint` | `Entity.ID` |
| `AssetHandle` | `ulong` | Prefabs |
| `bool`, `int`, `float` | the same | By value |
| `glm::vec2*` | `ref Vector2`, `out Vector2` | The memory layout has to match |
| `glm::vec4*` | `ref Color`, `out Color` | The memory layout has to match |
| `MonoString*` | `string` | Convert with `MonoUtils::MonoStringToUTF8` |
| `MonoString**` | `out string` | Create with `ScriptScope::GetDomain().CreateString()` |
| `MonoArray*` | `Entity[]` | Create with `CreateEntityArray()` |
| `MonoReflectionType*` | `Type` | For generic functions such as `GetComponent<T>()` |
| `MonoObject*` | a class | Belongs to the domain of the scene |

### 8.3 Component types

`HasComponent<T>()` passes the type `T` as a `System.Type`. Each domain has a table from this type to C++ functions. `ScriptGlue::RegisterComponents` fills it when the domain is created:

```cpp
// EntityGlue.cpp
componentTypes[monoType] = {
	[](Entity entity) { return entity.HasComponent<TComponent>(); },
	[](Entity entity) { entity.AddComponent<TComponent>(); },
	[](Entity entity) { entity.RemoveComponent<TComponent>(); }
};
```

The C# class needs the same name as the C++ component, in the namespace `Stimpi`. `GetComponent<T>()` returns a new, small wrapper object on each call. It holds the entity, not the component data, so scripts should keep it in a field instead of calling `GetComponent` in every frame.

### 8.4 From C++ to C\#

| C# method | Called |
|---|---|
| `OnCreate()` | On play, or immediately when created during play |
| `OnUpdate(float ts)` | Every frame while the scene is running |
| `OnCollisionBegin(Collision)` | Two colliders start to touch |
| `OnCollisionPreSolve(Collision)` | Before the contact is solved. Return `false` to ignore it |
| `OnCollisionPostSolve(Collision)` | After the contact is solved |
| `OnCollisionEnd(Collision)` | The colliders separate, or one of them is destroyed |

All of them are optional. The base class `Stimpi.Entity` has a default version of each that writes a message to the console. Override `OnUpdate` even if it stays empty, otherwise that message is written every frame.

## 9. Script fields and saving

![Where field values are kept](images/Scripting/09_fields.svg)

While an instance exists, the value in the C# object is the real one. `SaveFields` copies the values to the `ScriptComponent` when they are needed: before saving a scene or prefab, before copying an entity, and before a reload.

**What is saved:** public fields of type `Entity`, and of types derived from `Component`. Other types, such as `float`, are not saved. The inspector shows numbers and lets you change them, but the change is lost when the scene is loaded again, which includes Stop.

```yaml
ScriptComponent:
  ScriptName: Demo.DemoPlayer
  ScriptFields:
    Field:
      Type: FIELD_TYPE_CLASS
      FieldTypeName: Stimpi.Entity
      Name: Cursor
      FieldData:
        UUID: 4365098979523029398
        PrefabHandle: 0
```

**Entity references** need a translation. In C#, an entity is its EnTT handle, which changes when a scene is loaded again. The file therefore stores the UUID. If a script refers to an entity that comes later in the file, the reference is resolved after all entities are loaded:

```cpp
// SceneSerializer.cpp
// Script fields can reference entities that appear later in the file
DeferredEntityReferencesScope deferredReferences;
```

Older scene files store the handle as `ID`. They can still be loaded, and are saved with the UUID.

An `Entity` field can also refer to a prefab. Then `PrefabHandle` is set and `ID` is 0, and `Instantiate` creates an entity from the prefab.

## 10. Hot reload

When a script DLL is rebuilt, the engine loads it without a restart.

![Hot reload](images/Scripting/08_reload.svg)

| Changed file | What is reloaded |
|---|---|
| `Stimpi-ScriptCore.dll` | All scenes with scripts |
| A DLL in `assets/scripts/`, such as `Sandbox-Script.dll` | Only the scenes that have loaded it |
| A DLL that no scene uses | Nothing. The class list is updated |

For each affected scene:

```cpp
// SceneScripts.cpp
void SceneScripts::Reload()
{
	Unload();					// save fields, destroy instances, release the domain
	CreateMissingInstances();	// the first one creates the new domain
}
```

Safety rules:

- **Files that are still being written.** Compilers write a DLL in several steps. The reload waits until there was no change for 200 ms.
- **Scenes that are playing.** The reload waits until no scene is playing, so that the state of a running game isn't lost. There is one exception: if a DLL could not be loaded before, it is tried again during play, because nothing of it has to be unloaded.
- **Core can't be read.** Loaded scenes keep their scripts. The reload is tried up to 5 times, and again when any script file changes.
- **An asset DLL can't be read.** If only this DLL changed, the loaded version stays. In a full reload, its scripts are missing until it can be read. This can happen for a moment when core and the game scripts are built together. It is tried again as well, and the field values are kept.

A scene that is opened while the core DLL is broken has no scripts until the next good build.

Reload can also be started by hand: **Reload Assembly** in the stats window.

## 11. Errors, threads and memory

**Exceptions.** An exception in a script is caught at the call from C++, logged with its stack trace, and ends only that call. Other scripts continue, and the same script is called again in the next frame. An exception in a constructor is also logged; the instance is still created.

**Asserts.** Debug builds check for a missing `ScriptScope`, a missing `ScriptRuntime` and unregistered component types. Release builds don't have these checks.

**Threads.** Scripting is limited to the main thread. The current scope is a plain static variable. C# code may use other threads for its own work, but must not call the engine from them. A thread that is still running can also prevent the domain from being unloaded.

**Memory.** Script objects are pinned as long as their entity exists. Temporary objects in C# are normal garbage and cost collector time, so avoid creating them in `OnUpdate`.

**Cost.** Measured with `DemoScene` in a Debug build:

| Operation | Time |
|---|---|
| Create a domain with core and `Sandbox-Script` | about 2 ms |
| Unload a domain, including garbage collection | about 10 ms |
| Load the whole scene, for comparison | about 240 ms |

## 12. Build variants

`ST_SCRIPT_HOT_RELOAD` in `Core/Core.h` tells whether app domains are available.

| | Desktop (`x64`) | `x64-NoDomain` | Web |
|---|---|---|---|
| `ST_SCRIPT_HOT_RELOAD` | 1 | 0 | 0 |
| Domains | One per scene | All scenes use the root domain | All scenes use the root domain |
| Static variables | Fresh in each scene | Kept until the process ends | Kept until the page is closed |
| Hot reload | Yes | No | No |
| Mono is started by | `ScriptRuntime` | `ScriptRuntime` | .NET, before the engine |
| DLLs are loaded from | File, through memory | File, through memory | The .NET app, by assembly name |

`x64-NoDomain` behaves like the web build but runs on the desktop, so it is easier to debug.

Game scripts that also run on the web must not rely on fresh static variables. `DemoPlayer.OnCreate` clears its object pools for this reason.

## 13. How to

### 13.1 Write a script

1. Add a public class derived from `Stimpi.Entity` to `Sandbox-Script/Source/`.
2. Build `Sandbox-Script`. The build copies the DLL to `assets/scripts/`, and an open editor reloads it.
3. Select an entity, add a **Script** component, and choose the class.

### 13.2 Add a script DLL

1. Copy the `Sandbox-Script` project folder, and change the project name in its `premake5.lua`. The build step there copies the DLL to `assets/scripts/`.
2. Include the new folder in the main `premake5.lua`, and generate the projects again.
3. For the web build, also follow `RuntimeWeb_Guide.md`.

### 13.3 Add a function to the script API

1. Declare it in `Stimpi-ScriptCore/Source/InternalCalls.cs` as `extern`.
2. Write the C++ function in the matching `Scripting/Glue/*.cpp` file. Get the scene from `ScriptScope::GetScene()`.
3. Register it with `ST_ADD_INTERNAL_CALL(Name)` in the `Register...Glue()` function at the end of that file.
4. Wrap it in a friendly C# method or property.
5. Compare both signatures, then build the engine and `Stimpi-ScriptCore`.

A new file in `Glue/` also needs a line in `Glue.h` and `ScriptGlue.cpp`, and the projects have to be generated again with premake.

### 13.4 Make a component available in C\#

1. Add a class with the same name to `Components.cs`, derived from `Component`.
2. Add `RegisterComponent<MyComponent>(coreImage, componentTypes);` to `ScriptGlue::RegisterComponents`.
3. Add internal calls for its data.

### 13.5 Use a C# object from C++

Open a scope of the scene first. The inspector does it like this:

```cpp
auto scriptInstance = scene->GetScripts()->GetInstance(entity);
if (scriptInstance)
{
	ScriptScope scope(scene);
	for (auto& [name, field] : scriptInstance->GetFields())
	{
		...
	}
}
```

Without a scene, use the tool domain. Keep the `shared_ptr` as long as you use anything from it:

```cpp
auto toolDomain = ScriptRuntime::Get().GetToolDomain();
ScriptScope scope(toolDomain.get());

if (auto scriptClass = toolDomain->FindClass("Stimpi", "ClassCompiler"))
{
	auto scriptInstance = ScriptInstance(scriptClass);
	scriptInstance.InvokeMethod("TestBuild");
}
```

Do:

- keep `MonoObject*` pointers only for a short time, and use a `GCHandle` or `ScriptObject` if anything else is called in between
- get classes from the `ScriptDomain` each time

Don't:

- store Mono pointers in static variables or across a reload
- pass C# objects from one scene to another

## 14. Testing and debugging

The `Testing` project runs scripts in a real scene. Test scripts are in `Test-Scripts/`.

| File | Tests |
|---|---|
| `Testing/src/Scripting/ScriptLifecycleTest.cpp` | Loading, play and stop, creating and destroying entities, fields, reload, domains |
| `Testing/src/Scripting/CSharpTests.cpp` | Runs the methods marked `[Test]` in `Test-Scripts` |
| `Testing/src/Scripting/ScriptInternalCallsTest.*` | Internal calls |

From `Stimpi/Testing/`:

```powershell
..\bin\Debug-x64-x86_64\Testing\Testing.exe --gtest_filter=ScriptLifecycleTest.*
```

Reload tests are skipped in `x64-NoDomain`.

**Finding leaks.** Compare `GCHandle::GetCount()` and `AppDomain::GetCount()` before and after an operation. The stats window of the editor shows the handles and the size of the C# heap.

**Common problems:**

| Symptom | Likely cause |
|---|---|
| "C# object used without a ScriptScope of its scene" | C++ code uses an object without a scope, or with a scope of another scene |
| `MissingMethodException` for an internal call | It isn't registered, or the names differ |
| "invalid class name" when an instance is created | The class was renamed or moved to another namespace, or its DLL failed to load or isn't in `assets/scripts/` |
| `ID` is 0 in a script | It is used in the constructor instead of `OnCreate` |
| A value from `OnUpdate` disappears after Stop | Expected: Stop restores the scene from before Play |
| The DLL was rebuilt, but the old code runs | A scene is still playing, or no file event arrived. Look for `[ScriptRuntime] Script file event` in the log |

## 15. Known limitations

- **Only entity and component references are saved.** Numbers, strings and structs in script fields are not. The attribute `[SerializeField]` exists, but has no effect on saving or on the inspector.
- **`OnCreate` runs before physics bodies exist** when Play is pressed. Physics functions should be called from `OnUpdate`. Entities created during play are not affected.
- **There is no `OnDestroy`** callback in C#.
- **Data can't be passed to the next scene** through static variables. C# also has no function to load a scene yet.
- **Internal call signatures are not checked** against their C# declarations.
- **Asset DLLs can't use each other's types.**
- **Any playing scene delays the reload** of all scenes.

## 16. Reference

### 16.1 Which class do I need?

| I want to... | Use |
|---|---|
| get the script of an entity | `scene->GetScripts()->GetInstance(entity)` |
| read or write a field | `ScriptInstance::GetFieldByName`, in a `ScriptScope` |
| call a method of a script | `ScriptInstance::InvokeMethod`, in a `ScriptScope` |
| know the scene in an internal call | `ScriptScope::GetScene()` |
| create a C# string | `ScriptScope::GetDomain().CreateString(text)` |
| list all script classes | `ScriptRuntime::Get().GetCatalog().GetClassNames()` |
| check whether a class exists | `ScriptRuntime::Get().GetCatalog().HasClass(name)` |
| reload all scripts | `ScriptRuntime::Get().ReloadAssembly()` |

### 16.2 Constants

| Constant | Value | File |
|---|---|---|
| `s_CoreAssemblyName` | `Stimpi-ScriptCore.dll` | `ScriptRuntime.cpp` |
| `s_FileChangeDelay` | 200 ms | `ScriptRuntime.cpp` |
| `s_MaxFailedReloads` | 5 | `ScriptRuntime.cpp` |
| `MONO_LIB_PATH` | `../mono/lib/mono/4.5` | `ScriptRuntime.cpp` |
| `s_NoScriptOrder` | `UINT32_MAX` | `ScriptClass.h` |
| `ST_SCRIPT_HOT_RELOAD` | 0 or 1 | `Core/Core.h` |
