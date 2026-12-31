#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Core/Timestep.h"
#include "Stimpi/Scene/Entity.h"

namespace Stimpi
{
	class Scene;
	class ScriptDomain;
	class ScriptInstance;

	/**
	 * The C# script instances of one scene. Owned by the Scene, so they are destroyed together with it.
	 * Scripts can create and destroy entities at any time: new instances are updated from the next frame on,
	 * and entities are removed after all scripts are updated.
	 */
	class ST_API SceneScripts
	{
	public:
		explicit SceneScripts(Scene* scene);
		~SceneScripts();

		SceneScripts(const SceneScripts&) = delete;
		SceneScripts& operator=(const SceneScripts&) = delete;

		// Creates the instance for the entity's ScriptComponent and sets its saved fields. Replaces the current
		// instance. OnCreate is called if the scene is playing. Returns nullptr if there is no such class.
		std::shared_ptr<ScriptInstance> CreateInstance(Entity entity);
		void RemoveInstance(uint32_t entityID);
		std::shared_ptr<ScriptInstance> GetInstance(uint32_t entityID) const;

		// The app domain of this scene. It is created with the first instance, nullptr before that
		const std::shared_ptr<ScriptDomain>& GetDomain() const { return m_Domain; }
		void CreateDomain();	// Does nothing if there is one

		// Scene state updates
		void OnPlay();
		void OnUpdate(Timestep ts);
		void OnStop();
		bool IsPlaying() const { return m_Playing; }	// Also true if the scene is paused

		// Destroys the entity after the scripts are updated, safe to call from a script
		void RemoveEntityAfterUpdate(uint32_t entityID);

		// Copies the field values of the instance to the ScriptComponent, does nothing if there is no instance
		void SaveFields(Entity entity);

		// Creates a new domain with the current script assemblies, and the instances again in it
		void Reload();
		// Saves the fields, destroys the instances and unloads the domain
		void Unload();
		void CreateMissingInstances();	// For entities that have a script, but no instance

	private:
		// Weak, so that an instance removed during the update is skipped
		struct UpdateEntry
		{
			uint32_t m_ScriptOrder;
			std::weak_ptr<ScriptInstance> m_Instance;
		};

		void RefreshUpdateList();
		void RemoveEntities();

	private:
		Scene* m_Scene;
		bool m_Playing = false;

		// Declared first, so that they are destroyed before the domain is unloaded
		std::shared_ptr<ScriptDomain> m_Domain;
		std::unordered_map<uint32_t, std::shared_ptr<ScriptInstance>> m_Instances;	// by entity ID
		std::vector<UpdateEntry> m_UpdateList;	// Sorted by ScriptOrder, then by creation
		std::vector<UpdateEntry> m_NewEntries;	// Not in m_UpdateList yet
		bool m_UpdateListChanged = false;

		std::vector<uint32_t> m_EntitiesToRemove;
	};
}
