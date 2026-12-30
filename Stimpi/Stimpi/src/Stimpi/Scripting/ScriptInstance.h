#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Physics/Physics.h"
#include "Stimpi/Scene/Entity.h"
#include "Stimpi/Scripting/ScriptClass.h"
#include "Stimpi/Scripting/ScriptObject.h"

namespace Stimpi
{
	class ST_API ScriptInstance
	{
	public:
		ScriptInstance() = default;
		ScriptInstance(std::shared_ptr<ScriptClass> scriptClass);	// Create "empty" Instance
		ScriptInstance(std::shared_ptr<ScriptClass> scriptClass, Entity entity);
		~ScriptInstance();

		void InvokeOnCreate();
		void InvokeOnUpdate(float ts);

		/* Physics methods */
		void InvokeOnCollisionBegin(Collision collision);
		void InvokeOnCollisionEnd(Collision collision);
		bool InvokeOnCollisionPreSolve(Collision collision);
		void InvokeOnCollisionPostSolve(Collision collision);

		MonoObject* GetMonoInstance();

		std::shared_ptr<ScriptObject>& GetInstance();
		std::shared_ptr<ScriptClass>& GetScriptClass();
		Entity GetEntity() const { return m_Entity; }

		std::unordered_map<std::string, std::shared_ptr<ScriptField>>& GetFields();
		std::shared_ptr<ScriptField> GetFieldByName(const std::string& fieldName);

		// Attributes
		bool HasScriptOrderAttribute();
		bool GetScriptOrderAttributeValue(uint32_t* value);

		// Custom method invocation - for non-Entity scripts
		void InvokeMethod(std::string methodName, int parameterCount = 0, void** params = nullptr);

		// Same as above, see ScriptClass::InvokeMethod for outValue. Also returns false if the method doesn't exist
		template <typename T>
		bool InvokeMethod(const std::string& methodName, int parameterCount, void** params, T& outValue)
		{
			MonoMethod* method = m_ScriptClass->GetMethod(methodName, parameterCount);
			return method && m_ScriptClass->InvokeMethod(GetMonoInstance(), method, params, outValue);
		}

	private:
		std::shared_ptr<ScriptClass> m_ScriptClass;
		Entity m_Entity;

		std::shared_ptr<ScriptObject> m_Instance;
		MonoMethod* m_Constructor = nullptr;
		MonoMethod* m_OnCreateMethod = nullptr;
		MonoMethod* m_OnUpdateMethod = nullptr;

		/* Physics methods */
		MonoMethod* m_OnCollisionBegin = nullptr;
		MonoMethod* m_OnCollisionEnd = nullptr;
		MonoMethod* m_OnCollisionPreSolve = nullptr;
		MonoMethod* m_OnCollisionPostSolve = nullptr;
	};
}
