#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Core/Timestep.h"
#include "Stimpi/Scene/Entity.h"

namespace Stimpi
{
	class Scene;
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

		// Replaces the instance the entity already has. Returns nullptr if there is no such class
		std::shared_ptr<ScriptInstance> CreateInstance(const std::string& className, Entity entity);
		void RemoveInstance(uint32_t entityID);
		std::shared_ptr<ScriptInstance> GetInstance(uint32_t entityID) const;

		// Scene state updates
		void OnPlay();
		void OnUpdate(Timestep ts);
		void OnStop();

		// Destroys the entity after the scripts are updated, safe to call from a script
		void RemoveEntityAfterUpdate(uint32_t entityID);

		// Used when script assemblies are reloaded: field values are saved, and set on the new instances
		void SaveFields();
		void RecreateInstances();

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

		std::unordered_map<uint32_t, std::shared_ptr<ScriptInstance>> m_Instances;	// by entity ID
		std::vector<UpdateEntry> m_UpdateList;	// Sorted by ScriptOrder, then by creation
		std::vector<UpdateEntry> m_NewEntries;	// Not in m_UpdateList yet
		bool m_UpdateListChanged = false;

		std::vector<uint32_t> m_EntitiesToRemove;
	};
}
