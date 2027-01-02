#pragma once

#include "Stimpi/Core/Core.h"

#include "Stimpi/Core/Event.h"
#include "Stimpi/Core/Timestep.h"
#include "Stimpi/Core/UUID.h"
#include "Stimpi/Asset/Asset.h"

#include "Stimpi/Graphics/Shader.h"
#include "Stimpi/Graphics/SubTexture.h"

#include "Stimpi/Scene/Camera.h"
#include "Stimpi/Scene/CameraController.h"
#include "Stimpi/Scene/Entity.h"
#include "Stimpi/Core/Containers/SpacialHashGrid.h"

#include <entt/entt.hpp>
#include <yaml-cpp/yaml.h>

class b2World;

namespace Stimpi
{
	class ContactListener;
	class ComponentObserver;
	class SceneScripts;

	enum class RuntimeState { STOPPED = 0, RUNNING, PAUSED };

	class ST_API Scene : public Asset
	{
	public:
		Scene();
		~Scene();

		void OnUpdate(Timestep ts);
		void OnSceneStep();
		void OnEvent(Event* event);

		Entity CreateEntity(const std::string& name = "", const uint64_t& uuid = 0);
		Entity CreateEntity(const AssetHandle& prefabHandle);

		Entity GetEntityByHandle(entt::entity handle);
		Entity GetEntityByUUID(const UUID& uuid);
		Entity FindentityByName(std::string_view name);
		std::vector<Entity> FindAllEntitiesByName(std::string_view name);
		bool RemoveEntity(Entity entity);
		bool RemoveEntity(entt::entity handle);
		bool RemoveEntity(const UUID& uuid);
		void RemoveAllEntites();
		bool IsEntityValid(Entity entity);

		Entity CopyEntity(Entity entity);

		void SetCamera(Camera* camera);
		Camera* GetCamera() { return m_SceneCamera; }
		Camera* GetRenderCamera() { return m_RenderCamera; } // Use this for picking so it can work in runtime

		RuntimeState GetRuntimeState() { return m_RuntimeState; }

		std::string GetName() { return m_Name; }
		void SetName(std::string name) { m_Name = name; }

		void OnScenePlay();
		void OnScenePause();
		void OnSceneResume();
		void OnSceneStop();

		// Camera
		void UpdateMainCamera();
		// Called before the camera is destroyed, the scene must not render with it anymore
		void OnCameraRemoved(Camera* camera);

		// Component change events
		void OnSortingLayerRemove(const std::string layerName);

		// Scripting
		SceneScripts* GetScripts() { return m_Scripts.get(); }
		void SetScriptingEnabled(bool enable = true) { m_EnableScripting = enable; };

		// TODO: move physics related stuff to Physics class (Wrapper around Box2D)
		// Physics
		void CreatePhysicsBody(Entity entity);
		void DestroyPhysicsBody(Entity entity);
		void SetPhysicsEntityState(Entity entity, bool enabled);
		bool IsPhysicsWorldLocked();

		// Debugging
		static void EnableDebugMode(bool enable);

		// Mouse Picking
		Entity MousePickEntity(float x, float y);

		// Asset
		static AssetType GetTypeStatic() { return AssetType::SCENE; }
		AssetType GetType() override { return GetTypeStatic(); }

		// Access the SpacialHashGrid
		SpacialHashGrid* GetSpacialHashGrid() { return m_SpacialHashGrid.get(); }
	private:
		// Update components based on interactions
		void UpdateComponentDependacies(Timestep ts);
		void UpdateComponents(Timestep ts);

		// Entity culling before rendering
		std::vector<Entity> RenderEntityCulling();

		// Rendering and sorting
		void SortForRendering(std::vector<Entity>& entities);
		void SubmitForRendering(std::vector<Entity>& entities);

		// Scripting
		void InitializeScripts();
		void UpdateScripts(Timestep ts);
		void DeinitializeScripts();

		// Physics
		void InitializePhysics();
		void UpdatePhysicsSimulation(Timestep ts);
		void DeinitializePhysics();
		bool ProcessPhysicsEvent(PhysicsEvent* event);
		void UpdatePyhsicsEntityState();

		// Debug
		void OnDebugUpdate(Timestep ts);
		void RenderDebugData();

	private:
		entt::registry m_Registry;
		std::vector<Entity> m_Entities; // used by friend class, lice Serializer
		std::vector<Entity> m_VisibleEntities; // entities rendered in the last frame, in rendering order
		std::unordered_map<UUID, Entity> m_EntityUUIDMap;
		RuntimeState m_RuntimeState;

		std::string m_Name = "Scene";

		Camera* m_SceneCamera = nullptr; // Created outside of scene (Editor)
		Camera* m_RenderCamera = nullptr; // Scene will use Camera Component in Runtime state
		// Temp shader
		std::shared_ptr<Shader> m_DefaultShader;
		std::shared_ptr<Shader> m_DefaultSolidColorShader;

		// Physics
		b2World* m_PhysicsWorld = nullptr;
		std::shared_ptr<ContactListener> m_ContactListener;
		std::unordered_map<uint32_t, bool> m_PhysicsStateToBeChanged;

		std::shared_ptr<ComponentObserver> m_ComponentObserver;
		std::unique_ptr<SceneScripts> m_Scripts;	// Declared after m_Registry, to be destroyed before the entities

		// Scene behavior options
		bool m_EnableScripting = true;

		// For spacial entity queries - TODO: dimensions and bound configurable
		std::unique_ptr<SpacialHashGrid> m_SpacialHashGrid;

		friend class Entity;
		friend class EntityManager;
		friend class EditorEntityManager;
		friend class EntityHierarchy;
		friend class PrefabManager;
		friend class SceneSerializer;
		friend class SceneHierarchyWindow;
		friend class SceneViewWindow;
		friend class SceneScripts;
	};
}