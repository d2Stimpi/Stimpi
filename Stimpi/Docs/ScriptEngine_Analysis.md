# ScriptEngine: Analysis

- **Scope:** `Stimpi/src/Stimpi/Scripting/` (ScriptEngine, ScriptGlue, ScriptGlueTypes, ScriptSerializer), plus code read for context: `Scene/Component.{h,cpp}` (`ScriptComponent` and its ECS observers), `Utils/FileWatcher.{h,cpp}`, the C# side of the bridge in `Stimpi-ScriptCore/Source/`, and the callers in `Scene/Scene.cpp`, `Physics/ContactListener.cpp`, `Editor/src/Gui/PlayPanel.cpp` and `Editor/src/Gui/Panels/ScriptFieldFragment.cpp`.
- **Date:** 2026-12-21, `main` at `6bf3b5c`. No local changes in scope.
- **Method:** static code reading only. Nothing was built or run. Each finding points at the code it is based on.
- **Companion document:** [ScriptEngine_Architecture.md](ScriptEngine_Architecture.md) (how the code works).

---

## 1. Summary

Since the previous report, `6bf3b5c` has fixed four High findings: removed components now unregister their instance, asset scripts survive a reload, a newly created asset DLL no longer dereferences null, and the double reload per file event is gone. The Mono integration itself (domains, in-memory loading, class discovery) is sound.

The remaining weak spots are where scripts meet the rest of the engine:

- **Instance lifecycle.** The map is changed while it is iterated, `OnCreate` runs too early, and a copied entity loses its field values.
- **The C++↔C# contract.** Nothing checks it, and three calls are already out of step.
- **Serialization.** Entity references are saved as raw EnTT handles, which change when the scene is reloaded.

| Area | State |
|---|---|
| Mono init and assembly loading | Works. A missing or partly written DLL crashes instead of reporting an error |
| Entity script lifecycle | Works for the main flow. Spawning from `OnCreate`, `OnUpdate` or a collision callback has real bugs |
| Internal calls (C# → C++) | Fragile: 3 of 87 calls don't match their C# declaration |
| Hot reload (core/client) | Works when stopped. A reload deferred to Stop runs every `OnCreate` once |
| Hot reload (asset scripts) | Works for create/update. Rename and delete are ignored |
| Field serialization | Only `Entity` and `Component` fields are saved, and the entity references are unstable |
| Script execution order | `[ScriptOrder]` is detected, but its value is never used |
| Shutdown | Incorrect: Mono is cleaned up twice and `s_Data` is leaked |

**Findings:** 6 High, 9 Medium, 8 Low. Section 6 lists the fixes in priority order.

---

## 2. Correctness Findings

Severity: **High** = crash, undefined behavior, data loss or corruption, or a broken feature in a normal workflow. **Medium** = wrong behavior in a reachable but less common path, or an error path that crashes instead of reporting. **Low** = latent, leak at shutdown, dead or misleading code, cosmetic.

### H1. Entity references in script fields are saved as raw EnTT handles, so they point at the wrong entity after a reload

`EntitySerialize` writes the referenced entity's `ID`, which is its `entt::entity` value (ScriptSerializer.cpp:22, 34). `ComponentSerialize` does the same (72, 84). On load, `Scene::CreateEntity` gives every entity a fresh handle in file order, with no hint (Scene.cpp:320). The saved number is therefore only valid if every entity gets the same handle again. That fails as soon as an entity has been deleted, or an id was recycled (recycled handles carry version bits in the upper bits). The rest of the engine avoids this problem by saving `UUIDComponent` values: `HierarchyComponent` and `m_EntityUUIDMap` both use UUIDs.

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptSerializer.cpp:15-23
static void EntitySerialize(YAML::Emitter& out, ScriptObject* ownerObj, ScriptField* field)
{
	uint32_t fieldData = INVALID_ENTITY_HANDLE;
	AssetHandle prefabHandle = INVALID_ASSET_HANDLE;
	auto entityObj = ownerObj->GetFieldAsObject(field->GetName(), false);
	if (entityObj)
	{
		entityObj->GetFieldValue("ID", &fieldData);
		entityObj->GetFieldValue("PrefabHandle", &prefabHandle);
```

```cpp
// Stimpi/src/Stimpi/Scene/Scene.cpp:318-320
Entity Scene::CreateEntity(const std::string& name, const uint64_t& uuid)
{
	Entity entity = { m_Registry.create(), this };
```

**Failure scenario:**

1. A scene holds A, B and C, with handles 1, 2 and 3. A's script has `public Entity Target` set to C.
2. Delete B, then press Play. `PlayPanel` saves `tmp.d2s` with `Target: ID: 3`.
3. Press Stop. The scene is reloaded from that file, so A gets handle 1 and C gets handle 2. No entity has handle 3, or the next entity created later takes it.

`Target` now refers to nothing, or to the wrong entity, and nothing reports it. A normal save and load has the same effect.

**Fix:** save the referenced entity's UUID instead of its handle. Resolve UUIDs to handles in a second pass after all entities are created, because the target can appear later in the file than the script that references it.

```cpp
// Suggested fix (EntitySerialize)
auto scene = SceneManager::Instance()->GetActiveScene();
Entity target = scene->GetEntityByHandle((entt::entity)fieldData);
UUIDType targetUUID = scene->IsEntityValid(target) ? (UUIDType)target.GetComponent<UUIDComponent>().m_UUID : INVALID_UUID;
out << YAML::Key << "UUID" << targetUUID;
```

Keep reading `ID` for files written by older versions.

### H2. Spawning an entity from `OnUpdate` changes the instance map while it is being iterated

`OnSceneUpdate` iterates `m_UnorderedEntityInstances` (ScriptEngine.cpp:887-891). A script's `OnUpdate` that calls `Entity.Instantiate`, `InstantiatePrefab` or `Entity.Create<T>` reaches `CreateScriptInstance` through the `ScriptComponent` construct signal. Because the scene is `RUNNING`, that function **inserts into the same `unordered_map`**. It also calls `OnCreate` synchronously, in the middle of another script's `OnUpdate`:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:887-891
for (auto& element : s_Data->m_UnorderedEntityInstances)
{
	auto& instance = element.second;
	instance->InvokeOnUpdate(ts);
}
```

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:985-991
if (s_Data->m_Scene->GetRuntimeState() != RuntimeState::STOPPED)
{
	if (classInstance)
		s_Data->m_UnorderedEntityInstances[entity] = classInstance;

	classInstance->InvokeOnCreate();
}
```

**Failure scenario:** a spawner script calls `Instantiate(projectile, …)` every few frames. Once an insertion triggers a rehash, the loop's iterator is invalidated. That is undefined behavior: a crash, or entities that are skipped or updated twice. A script that removes its own `ScriptComponent` during `OnUpdate` has the same problem: `OnScriptComponentRemove` then erases the very element the loop is visiting.

**Fix:** put runtime-created instances in a `m_PendingInstances` vector and merge it after the loop, next to `CleanUpRemovedInstances()`. Removals already work this way through `m_EntitiesToRemove`. Call `OnCreate` at merge time.

### H3. `OnCreate` runs before physics bodies exist and while the scene is still `STOPPED`

`Scene::OnScenePlay` initializes scripts first, then physics, and switches the state to `RUNNING` last:

```cpp
// Stimpi/src/Stimpi/Scene/Scene.cpp:482-485
if (m_EnableScripting)
	InitializeScripts();

InitializePhysics();
```

This causes two problems:

1. Six physics internal calls dereference `m_RuntimeBody` without a null check: `Physics_ApplyForce`, `ApplyForceCenter`, `ApplyLinearImpulse`, `ApplyLinearImpulseCenter`, `GetLinearVelocity`, and `RigidBody2DComponent_GetTransform`. During `OnCreate` that pointer is still null.

   ```cpp
   // Stimpi/src/Stimpi/Scripting/ScriptGlue.cpp:1401-1406
   hasComponent = entity.HasComponent<RigidBody2DComponent>();
   if (hasComponent)
   {
   	auto& rb2d = entity.GetComponent<RigidBody2DComponent>();
   	b2Body* body = (b2Body*)rb2d.m_RuntimeBody;
   	body->ApplyForce({ force->x, force->y }, { point->x, point->y }, wake);
   ```

2. An entity instantiated in `OnCreate` sees the `STOPPED` state, so `CreateScriptInstance` adds it to `m_EntityInstances` (ScriptEngine.cpp:977-981). `ScriptEngine::OnScenePlay` is iterating that same map at that moment (871-875), so an insertion that triggers a rehash invalidates the loop's iterator, the same undefined behavior as in H2. The new instance is also never added to the update sets, because `InstanceUpdateOrderSorting` already ran, so it never gets `OnUpdate`.

**Failure scenario:** a player script gives its body an initial push with `Physics.ApplyLinearImpulseCenter(ID, …)` in `OnCreate`. Pressing Play crashes on a null `b2Body*`. A level script that spawns enemies in `OnCreate` produces enemies that never move.

**Fix:** create the physics world and set the state first, then run scripts. Also add the missing `if (body)` checks, as `Physics_SetLinearVelocity` already does (ScriptGlue.cpp:1505).

```cpp
// Suggested fix (Scene::OnScenePlay)
InitializePhysics();
m_RuntimeState = RuntimeState::RUNNING;

if (m_EnableScripting)
	InitializeScripts();
```

With the state set to `RUNNING`, instances spawned in `OnCreate` go to the runtime set. That set is safe from this loop, but not from H2, so fix H2 at the same time.

### H4. Three C# internal-call declarations don't match their C++ registrations

Nothing checks the `InternalCalls.cs` ↔ `ScriptGlue.cpp` contract. Comparing all 87 entries finds one name and two signatures that don't match:

| C# declaration | C++ function | Effect |
|---|---|---|
| `BoxCollider2DComponent_SetDensiry(uint, float)` (InternalCalls.cs:146) | `BoxCollider2DComponent_SetDensity` (registered at ScriptGlue.cpp:1728) | Mono cannot bind the name. Setting `BoxCollider2DComponent.Density` throws `MissingMethodException` and aborts the calling script method |
| `RigidBody2DComponent_SetTransform(uint, ref Vector2, ref float angle)` (InternalCalls.cs:121) | `(uint32_t, glm::vec2*, float angle)` (ScriptGlue.cpp:1014) | C# passes a pointer where C++ expects a float (x64 passes them in different registers), so `angle` is garbage |
| `CameraComponent_SetZoom(uint, ref float zoom)` (InternalCalls.cs:172) | `(uint32_t, float zoom)` (ScriptGlue.cpp:1630) | Same problem: `Camera.Zoom = x` sets an arbitrary zoom |

```csharp
// Stimpi-ScriptCore/Source/InternalCalls.cs:171-172
        [MethodImplAttribute(MethodImplOptions.InternalCall)]
        public extern static bool CameraComponent_SetZoom(uint entityID, ref float zoom);
```

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptGlue.cpp:1630
static bool CameraComponent_SetZoom(uint32_t entityID, float zoom)
```

**Failure scenario:** a camera script calls `GetComponent<CameraComponent>().Zoom = 2.0f`. The zoom becomes whatever value was left in the XMM1 register. A script that sets `rb.SetTransform(pos, 0.5f)` gets a random rotation.

**Fix:** rename the C# declaration to `SetDensity`. Change the C++ side of `SetTransform` and `SetZoom` to take `float*`, which matches every other setter in the file. To prevent this from happening again, see the self-check in section 5.

### H5. Instantiating a physics entity from a collision callback crashes

Collision callbacks run synchronously inside `b2World::Step` (`ContactListener::BeginContact` → `InvokeCollisionEventMethod` → `InvokeOnCollisionBegin`, Physics/ContactListener.cpp:153-156, 49). Box2D's world is locked during the step. When a script instantiates an entity with a `RigidBody2DComponent`, the copy fires `OnRigidBody2DConstruct`. The scene is `RUNNING`, so that creates the body immediately:

```cpp
// Stimpi/src/Stimpi/Scene/Component.cpp:108-113
void ComponentObserver::OnRigidBody2DConstruct(entt::registry& reg, entt::entity ent)
{
	Entity entity = { ent, m_Scene };
	if (m_Scene->GetRuntimeState() != RuntimeState::STOPPED)
		m_Scene->CreatePhysicsBody(entity);
}
```

```cpp
// Stimpi/vendor/Box2D/src/dynamics/b2_world.cpp:117-121
	b2Assert(IsLocked() == false);
	if (IsLocked())
	{
		return nullptr;
	}
```

`Scene::CreatePhysicsBody` uses the result without a check (`body->SetFixedRotation`, Scene.cpp:763-764).

**Failure scenario:** a projectile script spawns an explosion prefab (with a rigid body) in `OnCollisionBegin`. A Debug build aborts on the Box2D assert. A Release build dereferences null. Removing a `RigidBody2DComponent` from a callback reaches `DestroyBody` under the same lock.

**Fix:** if the world is locked, queue the body creation or destruction and run the queue after `Step`. `Scene` already defers physics enable/disable this way (`m_PhysicsStateToBeChanged`).

```cpp
// Suggested fix (DeferCreatePhysicsBody is a new Scene method)
if (m_Scene->GetRuntimeState() != RuntimeState::STOPPED)
{
	if (m_Scene->IsPhysicsWorldLocked())
		m_Scene->DeferCreatePhysicsBody(entity);
	else
		m_Scene->CreatePhysicsBody(entity);
}
```

### H6. Shutdown cleans up Mono twice, the first time with the wrong domain, while script objects are still alive

`6bf3b5c` added two `mono_jit_cleanup` calls:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:742-748
void ScriptEngine::ShutdownMono()
{
	mono_jit_cleanup(s_Data->m_AppDomain);
	mono_jit_cleanup(s_Data->m_RootDomain);
	s_Data->m_AppDomain = nullptr;
	s_Data->m_RootDomain = nullptr;
}
```

`mono_jit_cleanup` shuts down the whole runtime. It takes the domain returned by `mono_jit_init` and can run once per process. Here it runs first on the app domain, which is not that domain, and then a second time. It also runs from `Application::Run` (`Core/Application.cpp:71`) while the active scene still holds `ScriptComponent`s. Their `ScriptObject` destructors later call `mono_gchandle_free` on a runtime that has already shut down (ScriptEngine.cpp:1394-1398).

**Failure scenario:** closing the Editor, Runtime or Testing executable runs this path every time. The behavior is undefined, and the most likely result is a crash or hang on exit. The process is already ending at that point, so no scene data is lost, which is why this comes last among the High fixes.

**Fix:** first release every `ScriptInstance`: clear the instance maps and reset `ScriptComponent::m_ScriptInstance` in the active scene. Then call `mono_jit_cleanup(m_RootDomain)` once. The simpler alternative is to skip the cleanup at process exit entirely, as many embedders do. Also see L1.

### M1. A failed assembly load crashes instead of reporting an error

`LoadMonoAssembly` returns `nullptr` when the image is bad (ScriptEngine.cpp:759-764), and it leaks `fileData` on that path. Every caller passes the result straight to `mono_assembly_get_image` (438, 441, 457, 527). `FileSystem::ReadBytes` can also return `nullptr`, and that goes into `mono_image_open_from_data_full` unchecked.

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:455-457
auto assetAssembly = std::make_shared<AssetAssembly>();
assetAssembly->m_Assembly = LoadMonoAssembly(path.string());
assetAssembly->m_AssemblyImage = mono_assembly_get_image(assetAssembly->m_Assembly);
```

The double reload is fixed, but reloads are still not debounced. A DLL that the compiler writes in several steps can be read half-written (FileWatcher.cpp:61-62 notes this).

**Failure scenario:** a missing `Sandbox-Script.dll`, a hot reload that catches a partly written DLL, or any non-DLL file placed in `assets/scripts/`. `LoadAssetAsseblies` loads every file in that folder. Each of these takes the editor down.

**Fix:** check for null at each call site and skip with `ST_CORE_ERROR`. Only load `*.dll` from `assets/scripts`. Reload about 200 ms after the last file event.

### M2. A copied entity's script fields are restored into the source instance, so the copy loses them

`CreateScriptInstance` calls `RestoreFiledData()` before the caller stores the new instance in the component (Component.cpp:67). `RestoreFiledData` writes into `m_ScriptInstance`, which at that point still holds the **source** entity's instance, because the copy constructor copied the `shared_ptr` (Component.h:865-871).

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:967-972
auto classInstance = std::make_shared<ScriptInstance>(scriptClass, entity);
if (entity.HasComponent<ScriptComponent>())
{
	ScriptComponent& scriptComponent = entity.GetComponent<ScriptComponent>();
	scriptComponent.RestoreFiledData();
}
```

**Failure scenario:** an enemy has `public Entity Target` set in the editor. During play, `Instantiate(enemy, …)` copies it. The snapshot is written back into the original enemy, and the copy's `Target` is `null`. For a fresh component, `m_ScriptInstance` is `nullptr`, and `PopulateScriptInstanceData` would dereference it if the snapshot were ever non-empty (Component.h:951). The reload path (`CreateScriptInstances`, 853-856) works only because it assigns the instance first and restores a second time.

**Fix:** assign the instance before restoring, which also lets `OnCreate` see the restored fields:

```cpp
// Suggested fix
ScriptComponent& scriptComponent = entity.GetComponent<ScriptComponent>();
scriptComponent.m_ScriptInstance = classInstance;
scriptComponent.RestoreFiledData();
```

### M3. `Entity.Destroy` only works for entities that have a script and no `[ScriptOrder]`

`Entity_Remove` queues the removal through `RemoveEntityScriptInstance`, and that function only queues ids found in `m_UnorderedEntityInstances`. It also always returns `false`:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptGlue.cpp:152-165
static bool Entity_Remove(uint32_t entityID)
{
	bool removed = false;
	auto scene = SceneManager::Instance()->GetActiveScene();
	ST_CORE_ASSERT(!scene);
	
	auto entity = scene->GetEntityByHandle((entt::entity)entityID);
	if (scene->IsEntityValid(entity))
	{
		ScriptEngine::RemoveEntityScriptInstance(entityID);
	}

	return removed;
}
```

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:1048-1054
void ScriptEngine::RemoveEntityScriptInstance(uint32_t entityID)
{
	if (s_Data->m_UnorderedEntityInstances.find(entityID) != s_Data->m_UnorderedEntityInstances.end())
	{
		s_Data->m_EntitiesToRemove.push_back(entityID);
	}
}
```

**Failure scenario:** `Entity.Destroy(pickup.ID)` on a pickup with no script does nothing. An entity whose class has `[ScriptOrder]` is neither removed nor stopped, because it lives in `m_PriorityEntityInstances`. The call returns `false` even when it succeeds.

**Fix:** queue every valid entity. In `CleanUpRemovedInstances`, also remove the instance from the priority vector. Return `true` when the entity was queued.

### M4. A hot reload deferred to Stop runs every script's `OnCreate` once

If a script DLL changes during play, `ScriptEngine::OnSceneStop` runs the reload (ScriptEngine.cpp:901-906). `Scene::OnSceneStop` sets `m_RuntimeState = STOPPED` only **after** that (Scene.cpp:534-539). `ReloadAssembly` → `CreateScriptInstances` → `CreateScriptInstance` therefore takes the running branch for every entity: it adds the new instance to the runtime set and calls `OnCreate` (985-991, shown in H2).

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:898-906
void ScriptEngine::OnSceneStop()
{
	s_Data->m_EntityInstances.clear();
	if (s_Data->m_DeferreAsemblyReload)
	{
		// TODO: avoid reloading assembly
		ReloadAssembly();
		s_Data->m_DeferreAsemblyReload = false;
	}
```

**Failure scenario:** edit and rebuild `Sandbox-Script` while the game plays, then press Stop. Every script runs `OnCreate` once against the play-mode scene, with physics still alive. Spawns, logs and any other side effects happen. The editor then throws that scene away and reloads `tmp.d2s`.

**Fix:** run the deferred reload after the scene state is `STOPPED`. For example, keep the flag and act on it on the next stopped update, or after the editor reloads `tmp.d2s`.

### M5. Viewing a script in the inspector fills its null object fields, and a field typed as a client class crashes the editor

Every frame, the inspector calls `ScriptFieldFragment::IsFieldTypeSupported` for each field. That function calls `GetFieldAsObject(name, /*createNew*/ true)`:

```cpp
// Editor/src/Gui/Panels/ScriptFieldFragment.cpp:212-218
std::string fieldTypeName = field->GetFieldTypeName();
std::shared_ptr<ScriptObject> entityObj = ownerObj->GetFieldAsObject(field->GetName(), true);
if (entityObj)
{
	std::shared_ptr<ScriptClass> parentClass = entityObj->GetParentClass();
	if (parentClass->GetFullName() == "Stimpi.Component")
		fieldTypeName = parentClass->GetFullName();
```

For a `null` field, `GetFieldAsObject` creates a new object and stores it in the field (ScriptEngine.cpp:1435-1439). `ScriptObject(std::string)` searches only the **core** image. When the type is not there, the wrapper keeps `m_MonoObject == nullptr` and leaves `m_MonoType` uninitialized:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:1381-1392
ScriptObject::ScriptObject(std::string typeName)
	: m_MonoObject(nullptr), m_GCHandle(0)
{
	MonoType* monoType = mono_reflection_type_from_name((char*)typeName.c_str(), s_Data->m_CoreAssemblyImage);
	if (monoType)
	{
		m_MonoObject = mono_object_new(ScriptEngine::GetAppDomain(), mono_class_from_mono_type(monoType));
		m_GCHandle = GetGCHandle(m_MonoObject, true);
		mono_runtime_object_init(m_MonoObject);
		PopulateFieldsData();
	}
}
```

**Failure scenarios:**

1. A script declares `public Enemy Target;`, where `Enemy` is a class in `Sandbox-Script`. Selecting the entity calls `GetParentClass()` on the empty wrapper. That calls `mono_object_get_class(nullptr)` and crashes the editor.
2. `DemoPlayer.Camera` (`Sandbox-Script/Source/Demo/Player/DemoPlayer.cs:34`) is left unset and the entity is selected. The field silently becomes a new `Entity` with `ID == 0`, and the next save writes `ID: 0`. At play time `Camera != null` is true, and any call on it reaches `ST_CORE_ASSERT(!entity)` for the reserved handle 0, which terminates a Debug build.

**Fix:** pass `createNew = false` in the inspector, and treat a `null` field as "unset". Make `ScriptObject(std::string)` search the client and asset images too, and have it initialize `m_MonoType`. Make `GetFieldAsObject` return `nullptr` when it could not create the object.

### M6. `ScriptField::IsSerializable` always returns false

The method name is passed as a **string literal** of the constant's name, not the constant itself, so the method lookup fails:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:1571
void* res = s_Data->m_AttributeLookup->InvokeMethod("s_HasSerializeFieldAttribute", 2, attrParam);
```

**Failure scenario:** `[SerializeField]` has no effect anywhere. Today only a debug menu calls this function (`Editor/src/Gui/MainMenuBar.cpp:244`).

**Fix:** drop the quotes so the call uses `s_HasSerializeFieldAttribute` from ScriptGlueTypes.h. Note that the C# `HasSerializeFieldAttribute` throws `ArgumentException` when the field is not found (CustomAttribudes.cs:58), so M9 matters here.

### M7. The `Entity` base constructor is chosen by declaration order and called with a C++ object

`ScriptInstance` looks up `".ctor"` with one parameter (ScriptEngine.cpp:1216). `Entity.cs` declares **two** of them, `Entity(uint id)` and `Entity(ulong prefabHandle)` (Entity.cs:19-28), and Mono returns whichever one comes first in metadata. The argument is a pointer to the C++ `Stimpi::Entity`, a `{entt::entity, Scene*}` struct:

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:1226-1227
void* param = &entity;
m_ScriptClass->InvokeMethod(m_Instance->GetMonoObject(), m_Constructor, &param);
```

This works only because the `uint` overload is declared first and the handle is the first 4 bytes of the struct. `Entity_FindAllEntitiesByName` relies on the same thing (ScriptGlue.cpp:139-141). `mono_runtime_object_init` has already run the derived default constructor, so field initializers and user constructors see `ID == 0`.

**Failure scenario:** someone reorders the two constructors in `Entity.cs`, or adds a third. Every script entity then gets `PrefabHandle` = the handle plus the padding bytes, and `ID = 0`.

**Fix:** look the constructor up by signature, with `mono_method_desc_new("Stimpi.Entity:.ctor(uint)", true)` and `mono_method_desc_search_in_class`, and pass `uint32_t id = (uint32_t)entity;`.

### M8. Instances are keyed only by EnTT id, which breaks as soon as two scenes exist

Every instance map is keyed by `uint32_t` (ScriptEngine.cpp:272, 278). `CreateScriptInstance` decides STOPPED vs RUNNING from the single `s_Data->m_Scene`, not from the entity's own scene (974-985). EnTT ids are only unique within one registry.

**Failure scenario:** a second scene that constructs `ScriptComponent`s, such as the prefab inspect scene or the multi-scene work in `MultiScenes.txt`, produces ids that start at the same values. It **overwrites the main scene's instances**, and `GetScriptInstance` returns the wrong script for collision callbacks.

**Fix:** key by `(Scene*, entt::entity)` or by entity UUID, and use `entity.GetScene()` for the state check.

### M9. Managed exceptions are reported inconsistently, and some are not caught at all

- `ScriptClass::InvokeMethod` reports an exception with `mono_print_unhandled_exception`, which writes to stdout instead of the engine log or the editor console, and then carries on (ScriptEngine.cpp:1159-1162). It returns `nullptr`, so `InvokeOnCollisionPreSolve` silently falls back to `true`.
- `ScriptProperty::GetData/SetData` pass `nullptr` as the exception out-parameter (1600, 1614). In embedded Mono, an exception thrown there is treated as unhandled and can abort the process.

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:1600
result = mono_runtime_invoke(m_GetMethod, ownerObject->GetMonoObject(), nullptr, nullptr);
```

**Failure scenario:** a `NullReferenceException` in `OnUpdate` never appears in the editor's console, so the script just appears to stop working. A throwing `Component.Entity` getter during serialization can terminate the editor.

**Fix:** use one `InvokeChecked()` helper that always captures the exception, formats it (`mono_object_to_string` on the exception) into `ST_CORE_ERROR`, and returns a status.

### L1. `Shutdown()` leaks `s_Data` and leaves the SceneManager listeners registered

```cpp
// Stimpi/src/Stimpi/Scripting/ScriptEngine.cpp:427-428
s_Data = nullptr;
delete s_Data;
```

The second line deletes `nullptr`. The two listeners registered in `Init` (337-338) stay registered, so a scene change after `Shutdown` would dereference a null `s_Data`. **Fix:** swap the two lines and unregister the listeners.

### L2. `Utils::GetPropertyAccessibility` has no `return`

The function computes `accessibility` and falls off the end (ScriptEngine.cpp:145-192), which is undefined behavior. It is unused. It also maps `FAM_OR_ASSEM` (C# `protected internal`) to PRIVATE|PROTECTED instead of PROTECTED|INTERNAL, and the field version has the same mistake (129-134). **Fix:** add `return accessibility;`, fix the mapping, or delete the function.

### L3. `ScriptObject::GetParent` returns a wrapper of the same object

`mono_object_castclass_mbyref` returns the same `MonoObject*`, so the "parent" wrapper sees the derived class's fields and takes a second pinned GC handle (ScriptEngine.cpp:1445-1458). Nothing calls it. `GetParentClass()` is correct. **Fix:** delete the function.

### L4. `ComponentSerialize`/`ComponentDeserialize` dereference lookups without null checks

`GetFieldAsObject`, `GetParentClass()` and `GetPropertyByName("Entity")` can each return `nullptr`. The serializer dereferences all three immediately (ScriptSerializer.cpp:65-68, 96-99). This is reachable through M5, for example with a `Component` subclass declared in the client assembly. **Fix:** check each result and skip the field with a warning.

### L5. `FileWatcher::Clear` erases from the vector it is iterating

```cpp
// Stimpi/src/Stimpi/Utils/FileWatcher.cpp:42-45
for (auto& entry : s_Data.m_WatcherEntries)
{
	RemoveWatcher(entry.m_WatchPath);
}
```

`RemoveWatcher` erases from `m_WatcherEntries` inside the loop. Nothing calls `Clear` today. **Fix:** deregister all handles, then `clear()` the vector.

### L6. `Entity_FindAllEntitiesByName` can fall off the end without a `return`, and stores references without a write barrier

If `"Stimpi.Entity"` is not found, the function returns nothing (ScriptGlue.cpp:124-150), which is undefined behavior for a function returning `MonoArray*`. Both array-building calls (here and `Collision_GetContacts`, 1556) store object references with `mono_array_set`. For reference elements, Mono expects `mono_array_setref`, which applies SGen's write barrier. This only matters for large arrays, which are allocated in the old generation. **Fix:** `return nullptr;` at the end, and use `mono_array_setref`.

### L7. One malformed field stops all remaining fields from loading

`PopulateScriptInstanceData` uses `return` instead of `continue` when a field node is incomplete:

```cpp
// Stimpi/src/Stimpi/Scene/Component.h:953-954
if (!fieldNode["Name"] || !fieldNode["Type"] || !fieldNode["FieldData"])
	return;
```

**Fix:** `continue`.

### L8. `ScriptClass::InvokeMethod` unboxes every return value

`mono_object_unbox(returnObj)` (ScriptEngine.cpp:1156-1157) is only valid for value types. Calling the public `ScriptInstance::InvokeMethod` on a method that returns a `string` or a class returns a pointer into an object header. All current internal callers return `bool`, so this is a hazard in the API rather than a live bug. **Fix:** check `mono_class_is_valuetype(mono_object_get_class(returnObj))`, and return the object itself otherwise.

---

## 3. Functional Gaps

| Gap | Where | Effect |
|---|---|---|
| Primitive fields (`float`, `int`, `bool`, `string`, `Vector2`, enums) are not serialized | ScriptSerializer.cpp:156-162 registers only Entity/Component; Component.h:966-969 `// TODO: handle other types` | Values set in the editor are lost on save, play/stop and hot reload |
| Fields typed as an `Entity` subclass are not serialized | `CallSerializeByTypeFunction` maps only `Component` subclasses to a registered name (ScriptSerializer.cpp:128-130) | `public Player player;` is never saved |
| `[ScriptOrder]` value is ignored | `InstanceUpdateOrderSorting` (ScriptEngine.cpp:914-932) only splits by "has attribute" | Priority scripts run in arbitrary order. `OnCreate` ignores the split entirely |
| Update order is nondeterministic | `std::unordered_map` iteration (887) | The same scene can behave differently after a rehash or between runs |
| No `OnDestroy` callback for C# scripts | `Entity.cs` has none, while native scripts call `OnDestroy` (Scene.cpp:678) | Scripts can't release resources or unsubscribe when an entity is destroyed or play stops |
| Inherited public fields are invisible | `mono_class_get_fields` returns only the class's own fields (1190, 1498) | A field declared on a user base class won't appear in the editor or be saved |
| Private `[SerializeField]` fields are ignored | Only `PUBLIC` fields are collected (1195, 1503); see M6 | The attribute exists in C# but has no effect |
| Field type classification is minimal | `GetFieldTypeFromMonoType` (227-239) handles R4/I4/U4/CLASS/VALUETYPE | `bool`, `double`, `string`, enums are `UNKNOWN`. The inspector's fallback edits any `UNKNOWN` field as a `float` (`SceneHierarchyWindow.cpp:631-639`). Reading a `double`, `long` or `string` field copies 8 bytes into a 4-byte stack variable, and writing a `bool` stores one byte of the float's bit pattern |
| `Collision.Contacts` ignores its IDs | `Collision_GetContacts` uses `Physics::GetActiveCollision()`, not the IDs it receives (ScriptGlue.cpp:1536-1537) | Valid only inside a collision callback |
| Asset-script delete and rename are only logged | ScriptEngine.cpp:403-411 | Deleted classes stay registered and selectable |
| Reloading an asset script into the same domain may not replace the code | `ReloadAssetAssembly` (517-530) | **Unverified:** Mono can resolve a second load of an assembly with the same identity to the one already loaded. Existing instances keep the old `ScriptClass` either way |
| Client assembly name is hard-coded | `s_ClientScriptName = "Sandbox-Script.dll"` (304) | A project can't name its own script assembly; `Sandbox.d2sproj` already exists for settings like this |

## 4. Performance Observations

1. **`mono_runtime_invoke` for every callback, every frame.** This is the slowest way to call managed code, because it boxes the arguments and dispatches through reflection. `OnUpdate` runs once per scripted entity per frame, and collision callbacks up to four times per contact per step. Unmanaged thunks (`mono_method_get_unmanaged_thunk`) are typically several times faster, and this is the main per-frame cost in `OnSceneUpdate`.
2. **The inspector creates wrappers every frame.** `IsFieldTypeSupported` (M5) runs per field per frame, and each call builds a `ScriptObject`. That means a pinned GC handle plus a full `PopulateFieldsData` pass, all thrown away right after. The same happens during every serialization.
3. **Every `ScriptObject` is pinned** (1375, 1388). Pinning stops SGen from compacting the heap, and the temporaries from item 2 add many short-lived pins. The cached raw `m_MonoObject` is what forces pinning. Storing a normal handle and resolving it with `mono_gchandle_get_target` when needed would remove the requirement.
4. **Copying a `ScriptComponent` is expensive at runtime.** The copy constructor emits YAML, parses it back, and logs the whole document at INFO level (`ST_CORE_INFO(out.c_str())`, Component.h:900). This runs on every `Entity.Instantiate` call during play, so a spawner logs one YAML document per shot.
5. **Method lookup by name on each attribute query** (`ScriptInstance::InvokeMethod`, 1358-1366; the comment there already notes the cost). This is acceptable during play start, but `IsSerializable` would run it for every field. Cache the three `AttributeLookup` `MonoMethod*` once in `LoadInternalClasses`.
6. **Double lookups** (`find()` then `at()`) in `GetScriptClassByName`, `GetManagedInstance`, `GetScriptInstance`, `OnScriptComponentRemove`. `GetManagedInstance` sits behind `Entity.As<T>()`, which scripts may call every frame.

## 5. Design and Maintainability Notes

- **No check of the internal-call contract.** H4 shows that the C++ and C# lists drift apart unnoticed. A cheap guard: have `ST_ADD_INTERNAL_CALL` also record each name in a `std::set`. After loading the core assembly, walk the methods of `Stimpi.InternalCalls` (`mono_class_get_methods`) and log an error for every `extern` with no registered name. Signature mismatches still need care. A convention of "pointers for every non-trivial parameter" would have prevented both bad setters.
- **Three overlapping instance collections.** `m_EntityInstances` (editor), `m_UnorderedEntityInstances` + `m_PriorityEntityInstances` (runtime), and the `shared_ptr` in each `ScriptComponent` all have to agree. H2, H3, M2, M3 and M4 all come from them disagreeing, or from which one a state check picks. A single registry keyed by entity, with an ordered update list rebuilt only when it changes, would remove a whole class of bugs.
- **Script and physics callbacks run inside the systems they modify.** Scripts run during the instance iteration (H2), during play initialization (H3) and inside `b2World::Step` (H5). One "deferred structural changes" queue (create entity, destroy entity, add/remove component), drained at fixed points in the frame, would address all three at once.
- **Duplicate YAML keys.** Every script field is written under the same key `Field` (ScriptSerializer.cpp:25, 75). yaml-cpp keeps duplicates when iterating, but duplicate keys are invalid YAML, and other tools will reject or merge them. Use the field name as the key.
- **ScriptEngine.cpp is 1,618 lines** holding six classes, plus a helper class named `Utils`, a generic name that can clash. Splitting `ScriptClass/Instance/Object/Field/Property` into `ScriptTypes.cpp`, and the Mono helpers into `MonoUtils.cpp`, would make the engine core easier to follow.
- **The assert macros fire when the condition is *true*** (`Log.h:92-97`). This is the opposite of `assert()`, so an assert written the standard way passes silently. The macros also compile out under `NDEBUG`, so Release builds have no null protection at any of the 152 `ST_CORE_ASSERT(!scene)`/`(!entity)` sites in ScriptGlue.cpp.
- **GC handles after domain unload. Unverified:** the instances that `ReloadAssembly` replaces still hold pinned handles to objects in the unloaded domain. They are freed only afterwards, when `CreateScriptInstances` clears the map. Whether Mono reuses those handle slots after unload, so that a late free could release a live handle, depends on Mono internals that were not checked. Releasing all instances *before* `UnloadAssembly` avoids the question.
- **Typos in the public API** (`RegisterFucntions`, `ScriptSeriaizer`, `RegisterSirializableTypes`, `LoadAssetAsseblies`, `RestoreFiledData`, `m_CoreScirptPath`, `m_DeferreAsemblyReload`, `GetScriptInstace`) make the API hard to search. Fix them in one rename-only commit, and the C# side in the same commit.
- **Dead code:** `GetEntityClasses` (returns the map by value), `GetFieldName`, `LoadProperties` (empty), `GetPropertyAccessibility`, `ScriptObject::GetParent`, `FileWatcher::Clear`, and the commented-out property, nested-type and interface enumeration in `PopulateFieldsData`. `HasScriptClass` is marked "Not used", but `LoadClassesFromAssetAssembly` uses it.

## 6. Recommended Fix Order

1. **H4, M6, L1, L7:** fix the three bad internal-call declarations, the `IsSerializable` quotes, the `Shutdown` delete order, and `return` → `continue`. Each is a one-line change.
2. **H3:** initialize physics and set `RUNNING` before running `OnCreate`, and null-check `m_RuntimeBody` in the physics calls. This removes a crash on Play for any script that touches physics in `OnCreate`.
3. **H2:** move runtime-created instances to a pending list that is merged after the update loop. Do this together with item 2, because H3's fix sends `OnCreate` spawns into the runtime set.
4. **H5:** defer physics body creation and destruction while the Box2D world is locked.
5. **H1:** serialize entity references by UUID and resolve them after load. This needs a compatibility read of the old `ID` key, so it is the largest of the High fixes, but until it's done, saved references can silently break.
6. **M2:** assign the instance before restoring the snapshot, so copies keep their fields.
7. **M5:** stop the inspector from creating objects (`createNew = false`), and make `ScriptObject(std::string)` search every loaded image.
8. **M3:** let `Entity.Destroy` remove any entity, including priority-ordered ones.
9. **M1:** null-check assembly loads, load only `*.dll`, debounce reloads.
10. **H6:** release all script instances before shutdown, and call `mono_jit_cleanup` once, on the root domain (or not at all at exit).
11. **M4:** run a deferred reload only after the scene is `STOPPED`.
12. **M7, M9, L8:** resolve the `Entity` constructor by signature; add one exception-reporting invoke helper.
13. **Gaps:** serialize primitive fields, honor `[SerializeField]`, include inherited fields, sort by `[ScriptOrder]` value, add `OnDestroy`.
14. **M8:** key instances by scene and entity. This is a prerequisite for multi-scene.
15. **Performance and structure:** unmanaged thunks, unpinned handles, one instance registry, a deferred structural-change queue, the internal-call self-check.

Items 1-9 are local changes with no API change for C# scripts. `Testing/src/` already initializes the ScriptEngine against the real engine, so regression tests fit there. For example:

- spawn N entities from `OnUpdate` and from `OnCreate`
- apply an impulse in `OnCreate`
- copy a scripted entity and check that its `Entity` field survives
- save and reload a scene after deleting an entity, and check a reference

## 7. Changes since previous report

The previous report is the earlier `Docs/ScriptEngine_Analysis.md`, which also held the architecture description. It was written against `e06e23b` plus local changes.

| Previous | Status | Notes |
|---|---|---|
| H1 Spawning from a script modifies the map during iteration | Still open as **H2** | Unchanged code |
| H2 Removing a ScriptComponent never unregisters its instance | **Fixed** | `OnScriptDestruct` now tests `if (component.m_ScriptInstance)` (Component.cpp:77) |
| H3 Core/client reload drops asset-script classes | **Fixed** | `UnloadAssembly` clears `m_AssetAssemblies` (ScriptEngine.cpp:483), and `ReloadAssembly` calls `LoadAssetAsseblies()` (505) |
| H4 New asset script DLL dereferences null | **Fixed** | `ReloadAssetAssembly` creates the entry when missing (523-525) |
| H5 Every watched DLL change triggers two reloads | **Fixed** (double call); debounce still open in **M1** | `ProcessShellEvent` now uses `else if` (FileWatcher.cpp:57) |
| M1 Failed assembly load crashes | Still open as **M1** | Now also covers the missing debounce |
| M2 Field data restored into the wrong instance | Still open as **M2** | |
| M3 Destroying a `[ScriptOrder]` entity does nothing | Still open as **M3** | Widened: entities without a script can't be destroyed either, and the call always returns `false` |
| M4 `IsSerializable` always false | Still open as **M6** | |
| M5 Entity constructor chosen by declaration order | Still open as **M7** | |
| M6 Instances keyed only by entt id | Still open as **M8** | |
| M7 Managed exceptions handled inconsistently | Still open as **M9** | |
| M8 `InvokeMethod` unboxes every return value | Still open as **L8** | Downgraded: no current caller is affected, so under the rubric it is latent |
| L1 `Shutdown` leaks `s_Data`, never cleans up Mono | Partly changed: **H6** + **L1** | Mono cleanup was added, but it is called twice and with the wrong domain (H6). The leak and the listeners remain (L1) |
| L2 `GetPropertyAccessibility` has no `return` | Still open as **L2** | |
| L3 `GetParent` returns the same object | Still open as **L3** | |
| L4 Serializer dereferences lookups without null checks | Still open as **L4** | The "core image only" part moved to **M5**, where it causes an editor crash |

**New in this report:** H1 (entity references saved as EnTT handles), H3 (`OnCreate` before physics and `RUNNING`), H4 (internal-call mismatches), H5 (physics entity spawned in a collision callback), H6 (double `mono_jit_cleanup`), M4 (deferred reload runs `OnCreate`), M5 (inspector fills null fields / client-type crash), L5 (`FileWatcher::Clear`), L6 (`FindAllEntitiesByName` return and write barrier), L7 (malformed field stops loading). New gaps: `Entity`-subclass fields not serialized, no `OnDestroy`, `Collision.Contacts` ignores IDs, and the inspector's float fallback for unknown field types.
