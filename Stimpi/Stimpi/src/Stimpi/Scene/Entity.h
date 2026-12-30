#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Core/UUID.h"
#include "Stimpi/Log.h"

#include <entt/entt.hpp>
#include <yaml-cpp/yaml.h>

#define INVALID_ENTITY_HANDLE	0

namespace Stimpi
{
	class Scene;

	class ST_API Entity
	{
	public:
		Entity() = default;
		Entity(Scene* scene) : m_Scene(scene) {}
		Entity(entt::entity handle, Scene* scene);
		Entity(const Entity& other) = default;
		
		Entity(Entity&& other)  noexcept : m_Handle(other.m_Handle), m_Scene(other.m_Scene) { other.m_Scene = nullptr; }
		Entity operator=(const Entity& other) { m_Handle = other.m_Handle; m_Scene = other.m_Scene; return *this; }

		void Serialize(YAML::Emitter& out);

		template<typename T, typename... Args>
		T& AddComponent(Args&&... args)
		{
			ST_CORE_ASSERT_MSG(HasComponent<T>(), "Entity already has component");
			return GetRegistry().emplace<T>(m_Handle, std::forward<Args>(args)...);
		}

		template<typename T>
		T& GetComponent()
		{
			ST_CORE_ASSERT_MSG(!HasComponent<T>(), "Entity does not have component");
			return GetRegistry().get<T>(m_Handle);
		}

		template<typename T>
		void RemoveComponent()
		{
			ST_CORE_ASSERT_MSG(!HasComponent<T>(), "Entity does not have component");
			GetRegistry().remove<T>(m_Handle);
		}

		template<typename T>
		bool HasComponent()
		{
			return GetRegistry().all_of<T>(m_Handle);
		}

		bool HasComponent(const std::string& componentName)
		{
			entt::id_type type = entt::hashed_string::value(componentName.c_str());
			auto* storage = GetRegistry().storage(type);
			return storage && storage->contains(m_Handle);
		}

		entt::entity GetHandle() const { return m_Handle; }
		Scene* GetScene() { return m_Scene; }

		operator bool() const { return (uint32_t)m_Handle != 0; }
		bool operator== (const Entity& rhs) { return m_Handle == rhs.m_Handle; }

		// TODO: remove when GUID is implemented
		operator uint32_t() const { return (uint32_t)m_Handle; }
	private:
		// Implemented in cpp, so that this header does not depend on Scene.h
		entt::registry& GetRegistry() const;

	private:
		entt::entity m_Handle{ INVALID_ENTITY_HANDLE };
		Scene* m_Scene{ nullptr };
	};
}