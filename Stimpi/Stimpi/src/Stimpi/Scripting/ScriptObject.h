#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scripting/GCHandle.h"
#include "Stimpi/Scripting/MonoTypes.h"

namespace Stimpi
{
	class ScriptClass;
	class ScriptField;

	enum class FieldType 
	{ 
		UNKNOWN = 0, 
		
		FIELD_TYPE_FLOAT,
		FIELD_TYPE_INT,
		FIELD_TYPE_UINT,

		FIELD_TYPE_CLASS,
		FIELD_TYPE_STRUCT,
	};

	class ST_API ScriptObject
	{
	public:
		ScriptObject(MonoObject* obj);
		ScriptObject(std::string typeName);

		MonoObject* GetMonoObject() { return m_MonoObject; }
		MonoType* GetMonoType() { return m_MonoType; }
		void GetFieldValue(const std::string& fieldName, void* data);
		void SetFieldValue(const std::string& fieldName, void* data);
		std::shared_ptr<ScriptObject> GetFieldAsObject(const std::string& fieldName, bool createNew);

		std::shared_ptr<ScriptObject> GetParent();
		std::shared_ptr<ScriptClass> GetParentClass();

		std::unordered_map<std::string, std::shared_ptr<ScriptField>>& GetFields();
		std::shared_ptr<ScriptField> GetFieldByName(const std::string& fieldName);

	private:
		void PopulateFieldsData();

		MonoObject* m_MonoObject = nullptr;
		GCHandle m_GCHandle;
		MonoType* m_MonoType = nullptr;
		std::unordered_map<std::string, std::shared_ptr<ScriptField>> m_Fields;
	};

	class ST_API ScriptField
	{
	public:
		ScriptField(ScriptObject* parent, MonoClassField* monoField);

		void GetValue(void* data);
		void SetValue(void* data);

		std::string& GetName() { return m_Name; }
		std::string& GetFieldTypeName() { return m_FieldTypeName; }
		std::string& GetFieldTypeShortName() { return m_FieldTypeShortName; }
		FieldType GetType() { return m_Type; }

		bool IsSerializable();

	private:
		ScriptObject* m_ParentObject;
		MonoClassField* m_MonoField;
		std::string m_Name;
		std::string m_FieldTypeName;
		std::string m_FieldTypeShortName;
		FieldType m_Type;
	};

	// Unlike Filed, we can't actually give it a parent monoObject at the point of its creation
	// Once we get to read the value of a property it is then when we pass an monoObject ref to read from
	class ST_API ScriptProperty
	{
	public:
		ScriptProperty(MonoProperty* monoProp);

		std::shared_ptr<ScriptObject> GetData(ScriptObject* ownerObject);
		void SetData(ScriptObject* ownerObject, ScriptObject* dataObject);
	private:
		MonoProperty* m_MonoProperty;
		std::string m_Name;
		MonoMethod* m_GetMethod;
		MonoMethod* m_SetMethod;
	};
}
