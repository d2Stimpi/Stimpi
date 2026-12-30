#include "stpch.h"
#include "Stimpi/Scripting/Glue/Glue.h"
#include "Stimpi/Scripting/ScriptGlue.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scene/Component.h"
#include "Stimpi/Scene/SceneManager.h"
#include "Stimpi/Scripting/GCHandle.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/SceneScripts.h"
#include "Stimpi/Scripting/ScriptEngine.h"
#include "Stimpi/Utils/TypeName.h"

namespace Stimpi
{
	/* ======== Component ======== */

	static std::unordered_map<MonoType*, std::function<bool(Entity)>> s_EntityHasComponentFucntions;
	static std::unordered_map<MonoType*, std::function<void(Entity)>> s_EntityAddComponentFucntions;
	static std::unordered_map<MonoType*, std::function<void(Entity)>> s_EntityRemoveComponentFucntions;

	/* Components */
	template <typename TComponent>
	static void RegisterComponent()
	{
		std::string_view componentName = GetShortTypeName<TComponent>();
		std::string managedName = fmt::format("Stimpi.{}", componentName);

		MonoType* monoType = mono_reflection_type_from_name(managedName.data(), ScriptEngine::GetCoreAssemblyImage());
		if (monoType != nullptr)
		{
			s_EntityHasComponentFucntions[monoType] = [](Entity entity) { return entity.HasComponent<TComponent>(); };
			s_EntityAddComponentFucntions[monoType] = [](Entity entity) { entity.AddComponent<TComponent>(); };
			s_EntityRemoveComponentFucntions[monoType] = [](Entity entity) { entity.RemoveComponent<TComponent>(); };
		}
		else
		{
			ST_CORE_TRACE("{} not registerd - not found in C#", managedName);
		}

	}

	static bool Entity_HasComponent(uint32_t entityID, MonoReflectionType* componentType)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		MonoType* managedType = mono_reflection_type_get_type(componentType);
		ST_CORE_ASSERT_MSG(s_EntityHasComponentFucntions.find(managedType) == s_EntityHasComponentFucntions.end(), "Component not registerd");
		return s_EntityHasComponentFucntions.at(managedType)(entity);
	}

	static bool Entity_AddComponent(uint32_t entityID, MonoReflectionType* componentType)
	{

		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		MonoType* managedType = mono_reflection_type_get_type(componentType);
		ST_CORE_ASSERT_MSG(s_EntityHasComponentFucntions.find(managedType) == s_EntityHasComponentFucntions.end(), "Component not registerd");
		s_EntityAddComponentFucntions.at(managedType)(entity);
		return s_EntityHasComponentFucntions.at(managedType)(entity);
	}

	static bool Entity_RemoveComponent(uint32_t entityID, MonoReflectionType* componentType)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		MonoType* managedType = mono_reflection_type_get_type(componentType);
		ST_CORE_ASSERT_MSG(s_EntityHasComponentFucntions.find(managedType) == s_EntityHasComponentFucntions.end(), "Component not registerd");
		s_EntityRemoveComponentFucntions.at(managedType)(entity);
		return !s_EntityHasComponentFucntions.at(managedType)(entity);
	}

	MonoArray* CreateEntityArray(const std::vector<Entity>& entities)
	{
		MonoType* monoType = mono_reflection_type_from_name("Stimpi.Entity", ScriptEngine::GetCoreAssemblyImage());
		if (!monoType)
			return nullptr;

		MonoClass* klass = mono_class_from_mono_type(monoType); // C# - Entity class
		// Find constructor method to initialize Entity ID
		MonoMethod* constructor = mono_class_get_method_from_name(klass, ".ctor", 1);
		MonoArray* monoArray = mono_array_new(ScriptEngine::GetAppDomain(), klass, entities.size());
		GCHandle arrayHandle((MonoObject*)monoArray);
		uint32_t i = 0;
		for (auto& entity : entities)
		{
			MonoObject* object = MonoUtils::CreateObject(klass);
			GCHandle objectHandle(object);

			uint32_t entityID = entity;
			void* param = &entityID;
			MonoUtils::InvokeChecked(constructor, object, &param);
			mono_array_setref(monoArray, i++, object);
		}
		return monoArray;
	}

	static uint32_t Entity_FindEntityByName(MonoString* name)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		
		char* nameCStr = mono_string_to_utf8(name);
		Entity entity = scene->FindentityByName(nameCStr);
		mono_free(nameCStr);

		if (!entity)
			return 0;

		return entity;
	}

	static MonoArray* Entity_FindAllEntitiesByName(MonoString* name)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);

		char* nameCStr = mono_string_to_utf8(name);
		auto entites = scene->FindAllEntitiesByName(nameCStr);
		mono_free(nameCStr);

		return CreateEntityArray(entites);
	}

	static bool Entity_Remove(uint32_t entityID)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		if (!entity || !scene->IsEntityValid(entity))
			return false;

		scene->GetScripts()->RemoveEntityAfterUpdate(entityID);
		return true;
	}

	static bool Entity_IsValidEntityID(uint32_t entityID)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		return scene->IsEntityValid(entity);
	}

	static void Instantiate_SetComponentsData(Entity entity, glm::vec2* position, float rotation)
	{
		if (entity.HasComponent<QuadComponent>())
		{
			QuadComponent& quad = entity.GetComponent<QuadComponent>();
			quad.m_Position = { position->x, position->y, 0.0f };
			quad.m_Rotation = rotation;
		}

		// Updates RB2D if available
		RigidBody2DComponent_SetTransform(entity, position, rotation);
	}

	static uint32_t Entity_Instantiate(uint32_t entityID, glm::vec2* position, float* rotation)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);

		auto entity = scene->CopyEntity(Entity((entt::entity)entityID, scene));
		Instantiate_SetComponentsData(entity, position, *rotation);

		return entity;
	}

	static uint32_t Entity_InstantiatePrefab(AssetHandle prefabHandle, glm::vec2* position, float* rotation)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);

		auto entity = scene->CreateEntity(prefabHandle);
		Instantiate_SetComponentsData(entity, position, *rotation);

		return entity;
	}

	static MonoObject* GetScriptInstace(uint32_t entityID)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);

		auto instance = scene->GetScripts()->GetInstance(entityID);
		return instance ? instance->GetMonoInstance() : nullptr;
	}

	static MonoObject* CreateScriptInstance(MonoString* name)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);

		char* nameCStr = mono_string_to_utf8(name);
		Entity entity = scene->CreateEntity(nameCStr);
		entity.AddComponent<ScriptComponent>(nameCStr);
		mono_free(nameCStr);

		auto classInstance = scene->GetScripts()->GetInstance(entity);
		if (classInstance)
			return classInstance->GetMonoInstance();

		return nullptr;
	}

	/* ======== TagComponent ======== */

	static void TagComponent_GetString(uint32_t entityID, MonoString** outTag)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);
		bool hasTag = entity.HasComponent<TagComponent>();
		ST_CORE_ASSERT(!hasTag);

		std::string tagName = entity.GetComponent<TagComponent>().m_Tag;
		*outTag = mono_string_new(ScriptEngine::GetAppDomain(), tagName.c_str());
	}

	void RegisterEntityGlue()
	{
		ST_ADD_INTERNAL_CALL(Entity_HasComponent);
		ST_ADD_INTERNAL_CALL(Entity_AddComponent);
		ST_ADD_INTERNAL_CALL(Entity_RemoveComponent);
		ST_ADD_INTERNAL_CALL(Entity_FindEntityByName);
		ST_ADD_INTERNAL_CALL(Entity_FindAllEntitiesByName);
		ST_ADD_INTERNAL_CALL(Entity_Remove);
		ST_ADD_INTERNAL_CALL(Entity_IsValidEntityID);
		ST_ADD_INTERNAL_CALL(Entity_Instantiate);
		ST_ADD_INTERNAL_CALL(Entity_InstantiatePrefab);
		ST_ADD_INTERNAL_CALL(GetScriptInstace);
		ST_ADD_INTERNAL_CALL(CreateScriptInstance);

		ST_ADD_INTERNAL_CALL(TagComponent_GetString);
	}

	void ScriptGlue::RegisterComponents()
	{
		RegisterComponent<TagComponent>();
		RegisterComponent<QuadComponent>();
		RegisterComponent<CircleComponent>();
		RegisterComponent<SpriteComponent>();
		RegisterComponent<SortingGroupComponent>();
		RegisterComponent<CameraComponent>();
		RegisterComponent<RigidBody2DComponent>();
		RegisterComponent<BoxCollider2DComponent>();
		RegisterComponent<AnimatedSpriteComponent>();
	}
}
