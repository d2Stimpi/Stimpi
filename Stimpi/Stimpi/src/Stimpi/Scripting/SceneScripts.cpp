#include "stpch.h"
#include "Stimpi/Scripting/SceneScripts.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/Time.h"
#include "Stimpi/Debug/Statistics.h"
#include "Stimpi/Scene/Component.h"
#include "Stimpi/Scene/Scene.h"
#include "Stimpi/Scripting/ScriptDomain.h"
#include "Stimpi/Scripting/ScriptRuntime.h"
#include "Stimpi/Scripting/ScriptInstance.h"
#include "Stimpi/Scripting/ScriptScope.h"
#include "Stimpi/Scripting/ScriptSerializer.h"

namespace Stimpi
{
	SceneScripts::SceneScripts(Scene* scene)
		: m_Scene(scene)
	{
		if (ScriptRuntime::Exists())
			ScriptRuntime::Get().AddSceneScripts(this);
	}

	SceneScripts::~SceneScripts()
	{
		if (ScriptRuntime::Exists())
			ScriptRuntime::Get().RemoveSceneScripts(this);
	}

	std::shared_ptr<ScriptInstance> SceneScripts::CreateInstance(Entity entity)
	{
		RemoveInstance(entity);

		CreateDomain();
		ScriptScope scope(m_Scene);

		// Copy, scripts can add and remove components
		const ScriptComponent component = entity.GetComponent<ScriptComponent>();
		auto scriptClass = m_Domain ? m_Domain->FindEntityClass(component.m_ScriptName) : nullptr;
		if (scriptClass == nullptr)
		{
			ST_CORE_ERROR("[SceneScripts] Failed to create a script instance, invalid class name: {}", component.m_ScriptName);
			return nullptr;
		}

		auto instance = std::make_shared<ScriptInstance>(scriptClass, entity);
		m_Instances[entity] = instance;
		m_NewEntries.push_back({ scriptClass->GetScriptOrder(), instance });
		m_UpdateListChanged = true;

		if (component.m_SavedFields)
			ScriptSerializer::DeserializeFields(*component.m_SavedFields, *instance);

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

	void SceneScripts::CreateDomain()
	{
		if (m_Domain == nullptr && ScriptRuntime::Exists())
		{
			ScriptRuntime::Get().AddSceneScripts(this);	// The scene could be older than the runtime
			m_Domain = ScriptRuntime::Get().CreateDomain();
		}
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

	void SceneScripts::SaveFields(Entity entity)
	{
		ScriptScope scope(m_Scene);
		if (auto instance = GetInstance(entity))
			entity.GetComponent<ScriptComponent>().m_SavedFields = ScriptSerializer::SerializeFields(*instance);
	}

	void SceneScripts::Reload()
	{
		Unload();
		CreateMissingInstances();
	}

	void SceneScripts::Unload()
	{
		for (auto& item : m_Instances)
			SaveFields(item.second->GetEntity());

		m_Instances.clear();
		m_Domain.reset();
		m_UpdateListChanged = true;
	}

	void SceneScripts::CreateMissingInstances()
	{
		// Copy, OnCreate can create entities
		auto entities = m_Scene->m_Entities;
		for (Entity entity : entities)
		{
			if (!m_Scene->IsEntityValid(entity) || GetInstance(entity))
				continue;

			if (entity.HasComponent<ScriptComponent>() && !entity.GetComponent<ScriptComponent>().m_ScriptName.empty())
				CreateInstance(entity);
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
