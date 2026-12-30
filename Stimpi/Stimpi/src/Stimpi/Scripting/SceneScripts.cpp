#include "stpch.h"
#include "Stimpi/Scripting/SceneScripts.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/Time.h"
#include "Stimpi/Debug/Statistics.h"
#include "Stimpi/Scene/Component.h"
#include "Stimpi/Scene/Scene.h"
#include "Stimpi/Scripting/ScriptEngine.h"
#include "Stimpi/Scripting/ScriptInstance.h"

namespace Stimpi
{
	SceneScripts::SceneScripts(Scene* scene)
		: m_Scene(scene)
	{
	}

	SceneScripts::~SceneScripts() = default;

	std::shared_ptr<ScriptInstance> SceneScripts::CreateInstance(const std::string& className, Entity entity)
	{
		RemoveInstance(entity);

		auto scriptClass = ScriptEngine::GetScriptClassByName(className);
		if (scriptClass == nullptr)
		{
			ST_CORE_ERROR("[SceneScripts] Failed to create a script instance, invalid class name: {}", className);
			return nullptr;
		}

		auto instance = std::make_shared<ScriptInstance>(scriptClass, entity);
		m_Instances[entity] = instance;
		m_NewEntries.push_back({ scriptClass->GetScriptOrder(), instance });
		m_UpdateListChanged = true;

		if (m_Playing)
			instance->InvokeOnCreate();

		return instance;
	}

	void SceneScripts::RemoveInstance(uint32_t entityID)
	{
		if (m_Instances.erase(entityID) > 0)
			m_UpdateListChanged = true;
	}

	std::shared_ptr<ScriptInstance> SceneScripts::GetInstance(uint32_t entityID) const
	{
		auto it = m_Instances.find(entityID);
		return it != m_Instances.end() ? it->second : nullptr;
	}

	void SceneScripts::OnPlay()
	{
		RefreshUpdateList();

		// From here on, new instances get OnCreate when they are created
		m_Playing = true;
		for (auto& entry : m_UpdateList)
		{
			if (auto instance = entry.m_Instance.lock())
				instance->InvokeOnCreate();
		}

		RemoveEntities();
	}

	void SceneScripts::OnUpdate(Timestep ts)
	{
		if (!m_Playing)
			return;

		Clock::Begin();

		RefreshUpdateList();
		for (auto& entry : m_UpdateList)
		{
			if (auto instance = entry.m_Instance.lock())
				instance->InvokeOnUpdate(ts);
		}

		RemoveEntities();

		Statistics::SetScriptingTime(Clock::Stop());
	}

	void SceneScripts::OnStop()
	{
		m_Playing = false;
		m_EntitiesToRemove.clear();
	}

	void SceneScripts::RemoveEntityAfterUpdate(uint32_t entityID)
	{
		m_EntitiesToRemove.push_back(entityID);
	}

	void SceneScripts::SaveFields()
	{
		for (Entity entity : m_Scene->m_Entities)
		{
			if (entity.HasComponent<ScriptComponent>())
				entity.GetComponent<ScriptComponent>().MakeFieldDataSnapshot();
		}
	}

	void SceneScripts::RecreateInstances()
	{
		for (Entity entity : m_Scene->m_Entities)
		{
			if (entity.HasComponent<ScriptComponent>())
			{
				auto& component = entity.GetComponent<ScriptComponent>();
				component.m_ScriptInstance = CreateInstance(component.m_ScriptName, entity);
				component.RestoreFiledData();
			}
		}
	}

	void SceneScripts::RefreshUpdateList()
	{
		if (!m_UpdateListChanged)
			return;

		m_UpdateList.insert(m_UpdateList.end(), m_NewEntries.begin(), m_NewEntries.end());
		m_NewEntries.clear();

		m_UpdateList.erase(std::remove_if(m_UpdateList.begin(), m_UpdateList.end(),
			[](const UpdateEntry& entry) { return entry.m_Instance.expired(); }), m_UpdateList.end());

		std::stable_sort(m_UpdateList.begin(), m_UpdateList.end(),
			[](const UpdateEntry& lhs, const UpdateEntry& rhs) { return lhs.m_ScriptOrder < rhs.m_ScriptOrder; });

		m_UpdateListChanged = false;
	}

	void SceneScripts::RemoveEntities()
	{
		auto entities = std::move(m_EntitiesToRemove);
		m_EntitiesToRemove.clear();

		// A script can destroy the same entity twice, RemoveEntity ignores entities that are already gone
		for (uint32_t entityID : entities)
			m_Scene->RemoveEntity((entt::entity)entityID);
	}
}
