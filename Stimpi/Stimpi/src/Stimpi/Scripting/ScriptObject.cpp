#include "stpch.h"
#include "Stimpi/Scripting/ScriptObject.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scripting/MonoUtils.h"
#include "Stimpi/Scripting/ScriptEngine.h"
#include "Stimpi/Scripting/ScriptGlueTypes.h"

#include "mono/metadata/appdomain.h"
#include "mono/metadata/class.h"
#include "mono/metadata/object.h"
#include "mono/metadata/reflection.h"
#include "mono/utils/mono-publib.h"

namespace Stimpi
{
	/* ======== ScriptObject ======== */

	ScriptObject::ScriptObject(MonoObject* obj)
		: m_MonoObject(obj), m_GCHandle(0)
	{
		MonoClass* klass = mono_object_get_class(m_MonoObject);
		m_MonoType = mono_class_get_type(klass);
		m_GCHandle = MonoUtils::NewGCHandle(m_MonoObject, true);

		PopulateFieldsData();
	}


	ScriptObject::ScriptObject(std::string typeName)
		: m_MonoObject(nullptr), m_GCHandle(0)
	{
		MonoType* monoType = mono_reflection_type_from_name((char*)typeName.c_str(), ScriptEngine::GetCoreAssemblyImage());
		if (monoType)
		{
			m_MonoObject = mono_object_new(ScriptEngine::GetAppDomain(), mono_class_from_mono_type(monoType));
			m_GCHandle = MonoUtils::NewGCHandle(m_MonoObject, true);
			mono_runtime_object_init(m_MonoObject);
			PopulateFieldsData();
		}
	}

	ScriptObject::~ScriptObject()
	{
		if (m_GCHandle != 0)
			MonoUtils::FreeGCHandle(m_GCHandle);
	}

	void ScriptObject::GetFieldValue(const std::string& fieldName, void* data)
	{
		if (m_Fields.find(fieldName) != m_Fields.end())
		{
			m_Fields.at(fieldName)->GetValue(data);
		}
	}

	void ScriptObject::SetFieldValue(const std::string& fieldName, void* data)
	{
		if (m_Fields.find(fieldName) != m_Fields.end())
		{
			m_Fields.at(fieldName)->SetValue(data);
		}
	}

	std::shared_ptr<ScriptObject> ScriptObject::GetFieldAsObject(const std::string& fieldName, bool createNew)
	{
		std::shared_ptr<ScriptObject> retObject = nullptr;

		if (m_Fields.find(fieldName) != m_Fields.end())
		{
			auto& field = m_Fields.at(fieldName);
			// Make sure that field is of expected type.
			// Check for FieldType::FIELD_TYPE_STRUCT disabled - it causes an assert that zero argument constructor
			// was found when trying to create an object. Note that struct is a System.ValueType, not a class object.
			if (field->GetType() != FieldType::FIELD_TYPE_CLASS/* && field->GetType() != FieldType::FIELD_TYPE_STRUCT*/)
				return nullptr;

			void* fieldData = nullptr;
			GetFieldValue(fieldName, &fieldData);
			if (fieldData)
			{
				retObject = std::make_shared<ScriptObject>((MonoObject*)fieldData);
			}
			else if (createNew)
			{
				retObject = std::make_shared<ScriptObject>(field->GetFieldTypeName());
				SetFieldValue(fieldName, retObject->GetMonoObject());
			}
		}

		return retObject;
	}

	std::shared_ptr<ScriptObject> ScriptObject::GetParent()
	{
		std::shared_ptr<ScriptObject> parentObj = nullptr;

		MonoClass* klass = mono_object_get_class(m_MonoObject);
		MonoClass* parentClass = mono_class_get_parent(klass);
		if (parentClass)
		{
			MonoObject* castObj = mono_object_castclass_mbyref(m_MonoObject, parentClass);
			parentObj = std::make_shared<ScriptObject>(castObj);
		}

		return parentObj;
	}

	std::shared_ptr<ScriptClass> ScriptObject::GetParentClass()
	{
		std::shared_ptr<ScriptClass> retClass = nullptr;

		MonoClass* klass = mono_object_get_class(m_MonoObject);
		MonoClass* parentClass = mono_class_get_parent(klass);
		if (parentClass)
		{
			retClass = std::make_shared<ScriptClass>(parentClass);
		}

		return retClass;
	}

	std::unordered_map<std::string, std::shared_ptr<ScriptField>>& ScriptObject::GetFields()
	{
		return m_Fields;
	}


	std::shared_ptr<Stimpi::ScriptField> ScriptObject::GetFieldByName(const std::string& fieldName)
	{
		if (m_Fields.find(fieldName) != m_Fields.end())
		{
			return m_Fields.at(fieldName);
		}

		return nullptr;
	}

	void ScriptObject::PopulateFieldsData()
	{
		MonoClass* klass;
		MonoClassField* field;
		MonoType* fieldType;
		void* iter = nullptr;

		klass = mono_object_get_class(m_MonoObject);
		while ((field = mono_class_get_fields(klass, &iter)) != nullptr)
		{
			fieldType = mono_field_get_type(field);

			uint8_t vis = MonoUtils::GetFieldAccessibility(field);
			if (vis & (uint8_t)Accessibility::PUBLIC)
			{
				std::string fieldName = mono_field_get_name(field);
				m_Fields[fieldName] = std::make_shared<ScriptField>(this, field);
			}
		}

		// TODO: make a wrapper type for script properties
		/*MonoProperty* prop;
		iter = nullptr;
		while ((prop = mono_class_get_properties(klass, &iter)) != nullptr)
		{
			std::string propName = mono_property_get_name(prop);
			ST_INFO("--- property name: {}", propName);
		}*/

		/*MonoClass* nested;
		iter = nullptr;
		while ((nested = mono_class_get_nested_types(klass, &iter)) != nullptr)
		{
			std::string nestedName = mono_class_get_name(nested);
			ST_INFO("--- nested name: {}", nestedName);
		}*/

		/*MonoClass* iface;
		iter = nullptr;
		while ((iface = mono_class_get_interfaces(klass, &iter)) != nullptr)
		{
			std::string ifeceName = mono_class_get_name(iface);
			ST_INFO("--- iface name: {}", ifeceName);
		}*/
	}

	/* ======== ScriptField ======== */

	ScriptField::ScriptField(ScriptObject* parent, MonoClassField* monoField)
		: m_ParentObject(parent), m_MonoField(monoField)
	{
		MonoType* monoType = mono_field_get_type(monoField);
		uint32_t dataType = mono_type_get_type(monoType);
		m_Type = MonoUtils::GetFieldTypeFromMonoType(dataType);
		m_Name = mono_field_get_name(monoField);
		char* tmpCStr = mono_type_get_name(monoType);
		m_FieldTypeName = std::string(tmpCStr);
		mono_free(tmpCStr);

		size_t pos = m_FieldTypeName.find_last_of('.');
		m_FieldTypeShortName = m_FieldTypeName.substr(pos + 1);
	}

	void ScriptField::GetValue(void* data)
	{
		mono_field_get_value(m_ParentObject->GetMonoObject(), m_MonoField, data);
	}


	void ScriptField::SetValue(void* data)
	{
		mono_field_set_value(m_ParentObject->GetMonoObject(), m_MonoField, data);
	}

	bool ScriptField::IsSerializable()
	{
		bool result = false;
		if (auto attributeLookup = ScriptEngine::GetAttributeLookup())
		{
			void* attrParam[2];
			attrParam[0] = ScriptEngine::GetMonoReflectionType(m_ParentObject->GetMonoType());
			attrParam[1] = ScriptEngine::CreateMonoString(m_Name);
			attributeLookup->InvokeMethod(s_HasSerializeFieldAttribute, 2, attrParam, result);
		}

		return result;
	}

	/* ======== ScriptProperty ======== */

	ScriptProperty::ScriptProperty(MonoProperty* monoProp)
		: m_MonoProperty(monoProp)
	{
		m_Name = mono_property_get_name(m_MonoProperty);

		m_GetMethod = mono_property_get_get_method(m_MonoProperty);
		m_SetMethod = mono_property_get_set_method(m_MonoProperty);
	}

	// TODO: move this to ScriptObject - GetProperty(ScriptProperty*)
	std::shared_ptr<ScriptObject> ScriptProperty::GetData(ScriptObject* ownerObject)
	{
		std::shared_ptr<ScriptObject> retObject = nullptr;

		if (m_GetMethod && ownerObject)
		{
			MonoObject* result;
			result = mono_runtime_invoke(m_GetMethod, ownerObject->GetMonoObject(), nullptr, nullptr);
			if (result)
				retObject = std::make_shared<ScriptObject>(result);
		}

		return retObject;
	}

	// TODO: move this to ScriptObject - SetProperty(ScriptProperty*, ScriptObject*)
	void ScriptProperty::SetData(ScriptObject* ownerObject, ScriptObject* dataObject)
	{
		if (m_SetMethod && ownerObject)
		{
			void* param = (void*)dataObject->GetMonoObject();
			mono_runtime_invoke(m_SetMethod, ownerObject->GetMonoObject(), &param, nullptr);
		}
	}
}
