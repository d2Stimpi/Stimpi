#include "stpch.h"
#include "Stimpi/Scripting/Glue/Glue.h"

#include "Stimpi/Log.h"
#include "Stimpi/Asset/AssetManager.h"
#include "Stimpi/Core/Project.h"
#include "Stimpi/Scene/Component.h"
#include "Stimpi/Scene/EntityManager.h"
#include "Stimpi/Scene/SceneManager.h"
#include "Stimpi/Scene/Utils/SceneUtils.h"
#include "Stimpi/Scripting/ScriptEngine.h"

namespace Stimpi
{
	/* ======== QuadComponent ======== */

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
	
	// TODO: handle Z axis
	static bool QuadComponent_SetPosition(uint32_t entityID, glm::vec2* position)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		if (entity.HasComponent<QuadComponent>())
		{
			auto& quad = entity.GetComponent<QuadComponent>();
			quad.m_Position.x = (*position).x;
			quad.m_Position.y = (*position).y;
			hasComponent = true;
		}

		return hasComponent;
	}

	static bool QuadComponent_GetSize(uint32_t entityID, glm::vec2* outSize)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		if (entity.HasComponent<QuadComponent>())
		{
			*outSize = entity.GetComponent<QuadComponent>().m_Size;
			hasComponent = true;
		}

		return hasComponent;
	}

	static bool QuadComponent_SetSize(uint32_t entityID, glm::vec2* size)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		if (entity.HasComponent<QuadComponent>())
		{
			auto& quad = entity.GetComponent<QuadComponent>();
			quad.m_Size = *size;
			hasComponent = true;
		}

		return hasComponent;
	}

	static bool QuadComponent_GetRotation(uint32_t entityID, float* outRotation)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		if (entity.HasComponent<QuadComponent>())
		{
			*outRotation = entity.GetComponent<QuadComponent>().m_Rotation;
			hasComponent = true;
		}

		return hasComponent;
	}

	static bool QuadComponent_SetRotation(uint32_t entityID, float* rotation)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		if (entity.HasComponent<QuadComponent>())
		{
			auto& quad = entity.GetComponent<QuadComponent>();
			quad.m_Rotation = *rotation;
			hasComponent = true;
		}

		return hasComponent;
	}

	/* ======== SpriteComponent ======== */

	static bool SpriteComponent_GetColor(uint32_t entityID, glm::vec4* outColor)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		if (entity.HasComponent<SpriteComponent>())
		{
			*outColor = entity.GetComponent<SpriteComponent>().m_Color;
			hasComponent = true;
		}

		return hasComponent;
	}

	static bool SpriteComponent_SetColor(uint32_t entityID, glm::vec4* color)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		if (entity.HasComponent<SpriteComponent>())
		{
			auto& sprite = entity.GetComponent<SpriteComponent>();
			sprite.m_Color = *color;
			hasComponent = true;
		}

		return hasComponent;
	}

	static bool SpriteComponent_SetDisable(uint32_t entityID, bool disable)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		if (entity.HasComponent<SpriteComponent>())
		{
			auto& sprite = entity.GetComponent<SpriteComponent>();
			sprite.m_Disabled = disable;
			hasComponent = true;
		}

		return hasComponent;
	}

	/* ======== SortingGroupComponent ======== */

	static bool SortingGroupComponent_GetSortingLayerName(uint32_t entityID, MonoString** outLayerName)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<SortingGroupComponent>();
		if (hasComponent)
		{
			auto& sortingGroup = entity.GetComponent<SortingGroupComponent>();
			*outLayerName = mono_string_new(ScriptEngine::GetAppDomain(), sortingGroup.m_SortingLayerName.c_str());
		}

		return hasComponent;
	}

	static bool SortingGroupComponent_SetSortingLayerName(uint32_t entityID, MonoString* layerName)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<SortingGroupComponent>();
		if (hasComponent)
		{
			auto& sortingGroup = entity.GetComponent<SortingGroupComponent>();
			char* nameCStr = mono_string_to_utf8(layerName);
			sortingGroup.m_SortingLayerName = nameCStr;
			mono_free(nameCStr);
			sortingGroup.UpdateLayerIndex();

			EntityManager::UpdateEntitySortingLayerIndex(entity);
			
			// Trigger sorting update
			//scene->UpdateLayerSorting({ (entt::entity)entityID, scene });
		}

		return hasComponent;
	}

	/* ======== AnimatedSpriteComponent ======== */

	static bool AnimatedSpriteComponent_IsAnimationSet(uint32_t entityID, bool* isSet)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			*isSet = anim.IsAnimationSet();
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_AnimStart(uint32_t entityID)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			if (anim.IsAnimationSet())
			{
				anim.Start();
			}
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_AnimPause(uint32_t entityID)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			if (anim.IsAnimationSet())
			{
				anim.Pause();
			}
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_AnimStop(uint32_t entityID)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			if (anim.IsAnimationSet())
			{
				anim.Stop();
			}
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_GetAnimState(uint32_t entityID, int* outState)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			if (anim.IsAnimationSet())
			{
				*outState = (int)anim.m_AnimSprite->GetAnimationState();
			}
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_Play(uint32_t entityID, MonoString* animationName)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			char* nameCStr = mono_string_to_utf8(animationName);
			anim.SetAnimation(nameCStr);
			anim.Start();
			mono_free(nameCStr);
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_PlayIndex(uint32_t entityID, int index)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			anim.SetAnimation(index);
			anim.Start();
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_Stop(uint32_t entityID)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			anim.Stop();
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_Pause(uint32_t entityID)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			anim.Pause();
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_AddAnimation(uint32_t entityID, MonoString* assetName)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			char* nameCStr = mono_string_to_utf8(assetName);

			AssetHandle animHandle = AssetManager::GetAssetHandle({ AssetType::ANIMATION, nameCStr });
			// TODO: log error if no asset with assetName was found

			anim.AddAnimation(animHandle);
			mono_free(nameCStr);
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_GetLooping(uint32_t entityID, bool* looping)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			*looping = anim.GetLooping();
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_SetLooping(uint32_t entityID, bool looping)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			anim.SetLooping(looping);
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_IsPlaying(uint32_t entityID, MonoString* animationName, bool* isPlaying)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			char* nameCStr = mono_string_to_utf8(animationName);

			*isPlaying = false;
			std::string activeAnimName = anim.GetActiveAnimationName();
			if (activeAnimName == nameCStr)
			{
				*isPlaying = anim.IsPlaying();
			}
			mono_free(nameCStr);
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_GetWrapMode(uint32_t entityID, int* outWrapeMode)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			if (anim.IsAnimationSet())
				*outWrapeMode = (int)anim.m_AnimSprite->GetWrapMode();
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_SetWrapMode(uint32_t entityID, int wrapeMode)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			if (anim.IsAnimationSet())
				anim.m_AnimSprite->SetWrapMode((AnimationWrapMode)wrapeMode);
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_GetPlaybackSpeed(uint32_t entityID, float* playbackSpeed)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		// Default 'failed' value
		*playbackSpeed = -1.0f;

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			if (anim.IsAnimationSet())
				*playbackSpeed = anim.GetPlaybackSpeed();
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_SetPlaybackSpeed(uint32_t entityID, float playbackSpeed)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			if (anim.IsAnimationSet())
				anim.SetPlaybackSpeed(playbackSpeed);
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_SetMaterial(uint32_t entityID, MonoString* materialName)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			AnimatedSpriteComponent& anim = entity.GetComponent<AnimatedSpriteComponent>();
			char* nameCStr = mono_string_to_utf8(materialName);
			anim.SetMaterial(nameCStr);
			mono_free(nameCStr);
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_GetUseCustomMaterial(uint32_t entityID, bool* useCustomMaterial)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			*useCustomMaterial = anim.m_UseCustomShader;
		}

		return hasComponent;
	}

	static bool AnimatedSpriteComponent_SetUseCustomMaterial(uint32_t entityID, bool useCustomMaterial)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<AnimatedSpriteComponent>();
		if (hasComponent)
		{
			auto& anim = entity.GetComponent<AnimatedSpriteComponent>();
			anim.m_UseCustomShader = useCustomMaterial;
		}

		return hasComponent;
	}

	/* ======== Camera ======== */

	static bool CameraComponent_GetIsMain(uint32_t entityID, bool* isMain)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<CameraComponent>();
		if (hasComponent)
		{
			auto& camera = entity.GetComponent<CameraComponent>();
			*isMain = camera.m_IsMain;
		}

		return hasComponent;
	}

	static bool CameraComponent_SetIsMain(uint32_t entityID, bool isMain)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<CameraComponent>();
		if (hasComponent)
		{
			auto& camera = entity.GetComponent<CameraComponent>();
			camera.m_IsMain = isMain;
			// Trigger "Main" camera update
			scene->UpdateMainCamera();
		}

		return hasComponent;
	}

	static bool CameraComponent_GetZoom(uint32_t entityID, float* zoom)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<CameraComponent>();
		if (hasComponent)
		{
			auto& camera = entity.GetComponent<CameraComponent>();
			if (camera.m_Camera)
				*zoom = camera.m_Camera->GetZoomFactor();
		}

		return hasComponent;
	}

	static bool CameraComponent_SetZoom(uint32_t entityID, float zoom)
	{
		bool hasComponent = false;
		auto scene = SceneManager::Instance()->GetActiveScene();
		ST_CORE_ASSERT(!scene);
		auto entity = scene->GetEntityByHandle((entt::entity)entityID);
		ST_CORE_ASSERT(!entity);

		hasComponent = entity.HasComponent<CameraComponent>();
		if (hasComponent)
		{
			auto& camera = entity.GetComponent<CameraComponent>();
			if (camera.m_Camera)
				camera.m_Camera->SetZoomFactor(zoom);
		}

		return hasComponent;
	}

	void RegisterRenderingGlue()
	{
		ST_ADD_INTERNAL_CALL(QuadComponent_GetPosition);
		ST_ADD_INTERNAL_CALL(QuadComponent_SetPosition);
		ST_ADD_INTERNAL_CALL(QuadComponent_GetSize);
		ST_ADD_INTERNAL_CALL(QuadComponent_SetSize);
		ST_ADD_INTERNAL_CALL(QuadComponent_GetRotation);
		ST_ADD_INTERNAL_CALL(QuadComponent_SetRotation);

		ST_ADD_INTERNAL_CALL(SpriteComponent_GetColor);
		ST_ADD_INTERNAL_CALL(SpriteComponent_SetColor);
		ST_ADD_INTERNAL_CALL(SpriteComponent_SetDisable);

		ST_ADD_INTERNAL_CALL(SortingGroupComponent_GetSortingLayerName);
		ST_ADD_INTERNAL_CALL(SortingGroupComponent_SetSortingLayerName);

		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_IsAnimationSet);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_AnimStart);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_AnimPause);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_AnimStop);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_GetAnimState);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_Play);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_PlayIndex);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_Pause);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_Stop);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_AddAnimation);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_GetLooping);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_SetLooping);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_IsPlaying);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_GetWrapMode);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_SetWrapMode);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_GetPlaybackSpeed);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_SetPlaybackSpeed);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_SetMaterial);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_GetUseCustomMaterial);
		ST_ADD_INTERNAL_CALL(AnimatedSpriteComponent_SetUseCustomMaterial);

		ST_ADD_INTERNAL_CALL(CameraComponent_GetIsMain);
		ST_ADD_INTERNAL_CALL(CameraComponent_SetIsMain);
		ST_ADD_INTERNAL_CALL(CameraComponent_GetZoom);
		ST_ADD_INTERNAL_CALL(CameraComponent_SetZoom);
	}
}
