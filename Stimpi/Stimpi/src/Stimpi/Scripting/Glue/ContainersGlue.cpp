#include "stpch.h"
#include "Stimpi/Scripting/Glue/Glue.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scene/Component.h"
#include "Stimpi/Scene/SceneManager.h"

namespace Stimpi
{
	/* All methods use the grid of the active scene */

	static bool SpacialHashGrid_Insert(uint32_t entityID)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		if (!scene->IsEntityValid(entity))
			return false;

		scene->GetSpacialHashGrid()->Insert(entity);
		// Entities without a shape are not stored in the grid
		return entity.HasComponent<QuadComponent>() || entity.HasComponent<CircleComponent>();
	}

	static bool SpacialHashGrid_Update(uint32_t entityID)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		if (!scene->IsEntityValid(entity))
			return false;

		scene->GetSpacialHashGrid()->Update(entity);
		// Entities without a shape are not stored in the grid
		return entity.HasComponent<QuadComponent>() || entity.HasComponent<CircleComponent>();
	}

	static bool SpacialHashGrid_Remove(uint32_t entityID)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);

		return scene->GetSpacialHashGrid()->Remove(scene->GetEntityByHandle((entt::entity)entityID));
	}

	static void SpacialHashGrid_Clear()
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);

		scene->GetSpacialHashGrid()->Clear();
	}

	static MonoArray* SpacialHashGrid_FindNearby(glm::vec2* location, glm::vec2* bounds)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);

		return CreateEntityArray(scene->GetSpacialHashGrid()->FindNearby(*location, bounds));
	}

	static uint32_t SpacialHashGrid_FindClosest(glm::vec2* location, uint32_t excludeID)
	{
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);

		return scene->GetSpacialHashGrid()->FindClosest(*location, scene->GetEntityByHandle((entt::entity)excludeID));
	}

	void RegisterContainersGlue()
	{
		ST_ADD_INTERNAL_CALL(SpacialHashGrid_Insert);
		ST_ADD_INTERNAL_CALL(SpacialHashGrid_Update);
		ST_ADD_INTERNAL_CALL(SpacialHashGrid_Remove);
		ST_ADD_INTERNAL_CALL(SpacialHashGrid_Clear);
		ST_ADD_INTERNAL_CALL(SpacialHashGrid_FindNearby);
		ST_ADD_INTERNAL_CALL(SpacialHashGrid_FindClosest);
	}
}
