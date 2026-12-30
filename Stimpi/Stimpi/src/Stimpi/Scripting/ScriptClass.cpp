#include "stpch.h"
#include "Stimpi/Scripting/ScriptClass.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/ScriptDomain.h"
#include "Stimpi/Scripting/ScriptInstance.h"
#include "Stimpi/Scripting/ScriptScope.h"
#include "Stimpi/Scripting/ScriptGlueTypes.h"

#include "mono/metadata/appdomain.h"
#include "mono/metadata/class.h"
#include "mono/metadata/object.h"
#include "mono/metadata/reflection.h"

namespace Stimpi
{
	ScriptClass::ScriptClass(const std::string& namespaceName, const std::string& className, MonoAssembly* monoAssembly)
		: m_Namespace(namespaceName), m_Name(className)
	{
		m_Class = MonoUtils::FindClass(monoAssembly, namespaceName, className);
		ST_CORE_ASSERT(!m_Class);

		LoadFields();
	}

	ScriptClass::ScriptClass(MonoClass* monoClass)
		: m_Class(monoClass)
	{
		ST_CORE_ASSERT(!m_Class);
		m_Namespace = mono_class_get_namespace(m_Class);
		m_Name = mono_class_get_name(m_Class);

		LoadFields();
	}

	MonoObject* ScriptClass::Instantiate()
	{
		ST_CORE_ASSERT(!m_Class);
		return MonoUtils::CreateObject(m_Class);
	}

	MonoMethod* ScriptClass::GetMethod(const std::string& methodName, int parameterCount)
	{
		MonoMethod* monoMethod = mono_class_get_method_from_name(m_Class, methodName.c_str(), parameterCount);
		if (monoMethod == nullptr)
		{
			if (SCRIPTENGINE_DBG) ST_CORE_WARN("[ScriptClass: {}] Error finding method {}", m_Name,  methodName);
		}

		return monoMethod;
	}

	void ScriptClass::InvokeMethod(MonoObject* instance, MonoMethod* method, void** params)
	{
		MonoUtils::InvokeChecked(method, instance, params);
	}

	bool ScriptClass::InvokeMethodWithResult(MonoObject* instance, MonoMethod* method, void** params, void* outValue, size_t outSize)
	{
		MonoObject* returnObj = nullptr;
		if (!MonoUtils::InvokeChecked(method, instance, params, &returnObj))
			return false;

		if (returnObj == nullptr)
			return false;

		// Unboxing anything but a value type aborts the Mono runtime
		MonoClass* returnClass = mono_object_get_class(returnObj);
		if (!mono_class_is_valuetype(returnClass) || mono_class_value_size(returnClass, nullptr) != (int32_t)outSize)
		{
			ST_CORE_ERROR("[ScriptClass: {}] Method {} returns {}, which doesn't match the requested type",
				m_Name, mono_method_get_name(method), mono_class_get_name(returnClass));
			return false;
		}

		// Copy the value right away: nothing keeps returnObj alive, so the GC can free it on the next allocation
		memcpy(outValue, mono_object_unbox(returnObj), outSize);
		return true;
	}

	bool ScriptClass::InvokeMethod(MonoObject* instance, MonoMethod* method, void** params, std::string& outValue)
	{
		MonoObject* returnObj = nullptr;
		if (!MonoUtils::InvokeChecked(method, instance, params, &returnObj))
			return false;

		if (returnObj == nullptr || mono_object_get_class(returnObj) != mono_get_string_class())
			return false;

		outValue = MonoUtils::MonoStringToUTF8((MonoString*)returnObj);
		return true;
	}

	MonoClassField* ScriptClass::GetMonoField(const std::string& fieldName)
	{
		return mono_class_get_field_from_name(m_Class, fieldName.c_str());
	}

	std::shared_ptr<ScriptProperty> ScriptClass::GetPropertyByName(const std::string& propName)
	{
		std::shared_ptr<ScriptProperty> retProperty = nullptr;
		MonoProperty* prop = mono_class_get_property_from_name(m_Class, propName.c_str());
		if (prop)
		{
			retProperty = std::make_shared<ScriptProperty>(prop);
		}
		return retProperty;
	}

	void ScriptClass::LoadFields()
	{
		m_Fields.clear();
		if (SCRIPTENGINE_DBG) ST_CORE_INFO("Class: {}", mono_class_get_name(m_Class));

		void* iter = nullptr;
		MonoClassField* field;
		while (field = mono_class_get_fields(m_Class, &iter))
		{
			MonoType* type = mono_field_get_type(field);
			// Check if accessibility is public
			uint8_t vis = MonoUtils::GetFieldAccessibility(field);
			if (vis & (uint8_t)Accessibility::PUBLIC)
			{
				m_Fields.push_back(field);
				auto ttype = mono_type_get_type(type);
				if (SCRIPTENGINE_DBG) ST_CORE_INFO("Field:  {}", mono_field_get_name(field));
				if (SCRIPTENGINE_DBG) ST_CORE_INFO("Field: type {}, accessability {}", ttype, MonoUtils::GetFieldAccessibility(field));
			}
		}
	}

	void ScriptClass::LoadProperties()
	{

	}

	uint32_t ScriptClass::GetScriptOrder()
	{
		if (m_ScriptOrder)
			return *m_ScriptOrder;

		m_ScriptOrder = s_NoScriptOrder;
		if (auto attributeLookup = ScriptScope::GetDomain().GetAttributeLookup())
		{
			bool hasOrder = false;
			uint32_t order = 0;
			void* params[2] = { ScriptScope::GetDomain().GetReflectionType(mono_class_get_type(m_Class)), &order };
			if (attributeLookup->InvokeMethod(s_GetScriptOrderAttributeValue, 2, params, hasOrder) && hasOrder)
				m_ScriptOrder = order;
		}

		return *m_ScriptOrder;
	}
}
