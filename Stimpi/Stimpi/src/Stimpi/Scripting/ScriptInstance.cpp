#include "stpch.h"
#include "Stimpi/Scripting/ScriptInstance.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/ScriptEngine.h"
#include "Stimpi/Scripting/ScriptGlueTypes.h"

#include "mono/metadata/object.h"
#include "mono/metadata/reflection.h"

namespace Stimpi
{
	ScriptInstance::ScriptInstance(std::shared_ptr<ScriptClass> scriptClass, Entity entity)
		: m_ScriptClass(scriptClass), m_Entity(entity)
	{
		m_Instance = std::make_shared<ScriptObject>(m_ScriptClass->Instantiate());
		m_Constructor = ScriptEngine::GetEntityBaseClass().GetMethod(".ctor", 1);
		m_OnCreateMethod = m_ScriptClass->GetMethod("OnCreate", 0);
		m_OnUpdateMethod = m_ScriptClass->GetMethod("OnUpdate", 1);

		/* Physics methods */
		m_OnCollisionBegin = m_ScriptClass->GetMethod("OnCollisionBegin", 1);
		m_OnCollisionEnd = m_ScriptClass->GetMethod("OnCollisionEnd", 1);
		m_OnCollisionPreSolve = m_ScriptClass->GetMethod("OnCollisionPreSolve", 1);
		m_OnCollisionPostSolve = m_ScriptClass->GetMethod("OnCollisionPostSolve", 1);

		void* param = &entity;
		m_ScriptClass->InvokeMethod(m_Instance->GetMonoObject(), m_Constructor, &param);
	}

	ScriptInstance::ScriptInstance(std::shared_ptr<ScriptClass> scriptClass)
		: m_ScriptClass(scriptClass), m_Entity({})
	{
		m_Instance = std::make_shared<ScriptObject>(m_ScriptClass->Instantiate());
		m_Constructor = m_ScriptClass->GetMethod(".ctor", 0);

		m_ScriptClass->InvokeMethod(m_Instance->GetMonoObject(), m_Constructor, nullptr);
	}

	ScriptInstance::~ScriptInstance()
	{
		if (SCRIPTENGINE_DBG) ST_CORE_TRACE("Destroy ScriptInstance");
	}

	void ScriptInstance::InvokeOnCreate()
	{
		if (m_OnCreateMethod)
			m_ScriptClass->InvokeMethod(m_Instance->GetMonoObject(), m_OnCreateMethod, nullptr);
	}

	void ScriptInstance::InvokeOnUpdate(float ts)
	{
		void* param = &ts;
		if (m_OnUpdateMethod)
			m_ScriptClass->InvokeMethod(m_Instance->GetMonoObject(), m_OnUpdateMethod, &param);
	}

	void ScriptInstance::InvokeOnCollisionBegin(Collision collision)
	{
		void* param = &collision;
		if (m_OnCollisionBegin)
			m_ScriptClass->InvokeMethod(m_Instance->GetMonoObject(), m_OnCollisionBegin, &param);
	}

	void ScriptInstance::InvokeOnCollisionEnd(Collision collision)
	{
		void* param = &collision;
		if (m_OnCollisionEnd)
			m_ScriptClass->InvokeMethod(m_Instance->GetMonoObject(), m_OnCollisionEnd, &param);
	}

	bool ScriptInstance::InvokeOnCollisionPreSolve(Collision collision)
	{
		bool result = true;
		void* param = &collision;
		if (m_OnCollisionPreSolve)
			m_ScriptClass->InvokeMethod(m_Instance->GetMonoObject(), m_OnCollisionPreSolve, &param, result);

		return result;
	}

	void ScriptInstance::InvokeOnCollisionPostSolve(Collision collision)
	{
		void* param = &collision;
		if (m_OnCollisionPostSolve)
			m_ScriptClass->InvokeMethod(m_Instance->GetMonoObject(), m_OnCollisionPostSolve, &param);
	}

	MonoObject* ScriptInstance::GetMonoInstance()
	{
		return m_Instance->GetMonoObject();
	}

	std::shared_ptr<Stimpi::ScriptObject>& ScriptInstance::GetInstance()
	{
		return m_Instance;
	}


	std::shared_ptr<Stimpi::ScriptClass>& ScriptInstance::GetScriptClass()
	{
		return m_ScriptClass;
	}

	std::unordered_map<std::string, std::shared_ptr<Stimpi::ScriptField>>& ScriptInstance::GetFields()
	{
		return m_Instance->GetFields();
	}


	std::shared_ptr<Stimpi::ScriptField> ScriptInstance::GetFieldByName(const std::string& fieldName)
	{
		return m_Instance->GetFieldByName(fieldName);
	}


	bool ScriptInstance::HasScriptOrderAttribute()
	{
		bool result = false;
		if (auto attributeLookup = ScriptEngine::GetAttributeLookup())
		{
			void* param;
			param = ScriptEngine::GetMonoReflectionType(m_Instance->GetMonoType());
			attributeLookup->InvokeMethod(s_HasScriptOrderAttribute, 1, &param, result);
		}

		return result;
	}

	/**
	 * Reading [out]value of 0 means no ScriptOrder attribute defined. Returns false as well.
	 */
	bool ScriptInstance::GetScriptOrderAttributeValue(uint32_t* value)
	{
		bool result = false;
		*value = 0;
		if (auto attributeLookup = ScriptEngine::GetAttributeLookup())
		{
			void* params[2];
			params[0] = ScriptEngine::GetMonoReflectionType(m_Instance->GetMonoType());
			params[1] = value;
			attributeLookup->InvokeMethod(s_GetScriptOrderAttributeValue, 2, params, result);
		}

		return result;
	}

	// This causes a small leak, looking up method all the time. Use only for testing stuff
	void ScriptInstance::InvokeMethod(std::string methodName, int parameterCount, void** params)
	{
		MonoMethod* method = m_ScriptClass->GetMethod(methodName, parameterCount);
		if (method)
		{
			m_ScriptClass->InvokeMethod(m_Instance->GetMonoObject(), method, params);
		}
	}
}
