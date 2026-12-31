#include "stpch.h"
#include "Stimpi/Scripting/ScriptSerializer.h"

#include "Stimpi/Scripting/ScriptGlueTypes.h"
#include "Stimpi/Scene/Component.h"
#include "Stimpi/Scene/Scene.h"

#define ST_REGISTER_FIELD_TYPE_SERIALIZE(FieldTypeName, Func)		s_SerializeByTypeFunctions[FieldTypeName] = Func;
#define ST_REGISTER_FIELD_TYPE_DESERIALIZE(FieldTypeName, Func)		s_DeserializeByTypeFunctions[FieldTypeName] = Func;

namespace Stimpi
{

	std::unordered_map<std::string, std::function<void(YAML::Emitter&, Scene*, ScriptObject*, ScriptField*)>> s_SerializeByTypeFunctions;
	std::unordered_map<std::string, std::function<void(const YAML::Node&, Scene*, ScriptObject*, ScriptField*)>> s_DeserializeByTypeFunctions;

	/* ======== Entity references ======== */

	// A reference waiting for its target entity to be created (see BeginDeferredEntityReferences)
	struct PendingEntityReference
	{
		Scene* m_Scene = nullptr;
		std::shared_ptr<ScriptObject> m_EntityObject;	// the C# Stimpi.Entity object whose ID is set on resolve
		UUIDType m_TargetUUID = INVALID_UUID;
	};

	static bool s_DeferEntityReferences = false;
	static std::vector<PendingEntityReference> s_PendingEntityReferences;

	// Returns the UUID of the entity with the given handle, or INVALID_UUID if there is none
	static UUIDType EntityHandleToUUID(Scene* scene, uint32_t handle)
	{
		if (scene == nullptr || handle == INVALID_ENTITY_HANDLE)
			return INVALID_UUID;

		Entity entity = scene->GetEntityByHandle((entt::entity)handle);
		if (!scene->IsEntityValid(entity) || !entity.HasComponent<UUIDComponent>())
			return INVALID_UUID;

		return (UUIDType)entity.GetComponent<UUIDComponent>().m_UUID;
	}

	// Returns the handle of the entity with the given UUID, or INVALID_ENTITY_HANDLE if there is none
	static uint32_t EntityUUIDToHandle(Scene* scene, UUIDType uuid)
	{
		if (scene == nullptr || uuid == INVALID_UUID)
			return INVALID_ENTITY_HANDLE;

		Entity entity = scene->GetEntityByUUID(UUID(uuid));
		if (!entity || !scene->IsEntityValid(entity))
			return INVALID_ENTITY_HANDLE;

		return (uint32_t)entity;
	}

	static void SerializeEntityReference(YAML::Emitter& out, Scene* scene, ScriptObject* entityObj)
	{
		uint32_t handle = INVALID_ENTITY_HANDLE;
		AssetHandle prefabHandle = INVALID_ASSET_HANDLE;
		entityObj->GetFieldValue("ID", &handle);
		entityObj->GetFieldValue("PrefabHandle", &prefabHandle);

		out << YAML::Key << "UUID" << EntityHandleToUUID(scene, handle);
		out << YAML::Key << "PrefabHandle" << prefabHandle;
	}

	// Sets entityObj.ID from a FieldData node. Reads "UUID", or the raw handle "ID" written by older versions.
	// Leaves ID untouched if the node has neither key.
	static void DeserializeEntityReference(const YAML::Node& fieldData, Scene* scene, std::shared_ptr<ScriptObject> entityObj)
	{
		uint32_t handle = INVALID_ENTITY_HANDLE;

		if (fieldData["UUID"])
		{
			UUIDType uuid = fieldData["UUID"].as<UUIDType>();
			handle = EntityUUIDToHandle(scene, uuid);

			if (handle == INVALID_ENTITY_HANDLE && uuid != INVALID_UUID)
			{
				if (s_DeferEntityReferences)
					s_PendingEntityReferences.push_back({ scene, entityObj, uuid });
				else
					ST_CORE_WARN("Script field references entity {} that is not in the scene; the reference is cleared", uuid);
			}
		}
		else if (fieldData["ID"])
		{
			// Legacy format: a raw EnTT handle, only correct if the scene recreated every entity with the same handle
			handle = fieldData["ID"].as<uint32_t>();
		}
		else
		{
			return;
		}

		entityObj->SetFieldValue("ID", &handle);
	}

	void ScriptSerializer::BeginDeferredEntityReferences()
	{
		s_PendingEntityReferences.clear();
		s_DeferEntityReferences = true;
	}

	void ScriptSerializer::ResolveDeferredEntityReferences()
	{
		for (auto& pending : s_PendingEntityReferences)
		{
			uint32_t handle = EntityUUIDToHandle(pending.m_Scene, pending.m_TargetUUID);
			if (handle == INVALID_ENTITY_HANDLE)
				ST_CORE_WARN("Script field references entity {} that is not in the scene; the reference is cleared", pending.m_TargetUUID);

			pending.m_EntityObject->SetFieldValue("ID", &handle);
		}

		s_PendingEntityReferences.clear();
		s_DeferEntityReferences = false;
	}

	/* ======== Serialize functions by field type ======== */

	static void EntitySerialize(YAML::Emitter& out, Scene* scene, ScriptObject* ownerObj, ScriptField* field)
	{
		auto entityObj = ownerObj->GetFieldAsObject(field->GetName(), false);
		if (entityObj)
		{
			out << YAML::Key << "Field";
			out << YAML::BeginMap;
			{
				out << YAML::Key << "Type" << ScriptSerializer::FieldTypeToString(field->GetType());
				out << YAML::Key << "FieldTypeName" << field->GetFieldTypeName();
				out << YAML::Key << "Name" << field->GetName();
				out << YAML::Key << "FieldData";
				out << YAML::BeginMap;
				{
					SerializeEntityReference(out, scene, entityObj.get());
				}
				out << YAML::EndMap;
			}
			out << YAML::EndMap;
		}
	}

	static void EntityDeserialize(const YAML::Node& node, Scene* scene, ScriptObject* ownerObj, ScriptField* field)
	{
		YAML::Node fieldData = node["FieldData"];
		if (!fieldData["UUID"] && !fieldData["ID"] && !fieldData["PrefabHandle"])
			return;

		auto entityObj = ownerObj->GetFieldAsObject(field->GetName(), true);

		DeserializeEntityReference(fieldData, scene, entityObj);

		if (fieldData["PrefabHandle"])
		{
			AssetHandle prefabHandle = fieldData["PrefabHandle"].as<UUIDType>();
			entityObj->SetFieldValue("PrefabHandle", &prefabHandle);
		}
	}

	static void ComponentSerialize(YAML::Emitter& out, Scene* scene, ScriptObject* ownerObj, ScriptField* field)
	{
		auto compObj = ownerObj->GetFieldAsObject(field->GetName(), true);
		std::shared_ptr<ScriptClass> parent = compObj->GetParentClass();
		std::shared_ptr<ScriptProperty> property = parent->GetPropertyByName("Entity");
		std::shared_ptr<ScriptObject> entityObj = property->GetData(compObj.get());

		if (entityObj)
		{
			out << YAML::Key << "Field";
			out << YAML::BeginMap;
			{
				out << YAML::Key << "Type" << ScriptSerializer::FieldTypeToString(field->GetType());
				out << YAML::Key << "FieldTypeName" << field->GetFieldTypeName();
				out << YAML::Key << "Name" << field->GetName();
				out << YAML::Key << "FieldData";
				out << YAML::BeginMap;
				{
					SerializeEntityReference(out, scene, entityObj.get());
				}
				out << YAML::EndMap;
			}
			out << YAML::EndMap;
		}
	}

	static void ComponentDeserialize(const YAML::Node& node, Scene* scene, ScriptObject* ownerObj, ScriptField* field)
	{

		auto compObj = ownerObj->GetFieldAsObject(field->GetName(), true);
		std::shared_ptr<ScriptClass> parent = compObj->GetParentClass();
		std::shared_ptr<ScriptProperty> property = parent->GetPropertyByName("Entity");
		std::shared_ptr<ScriptObject> entityObj = property->GetData(compObj.get());

		if (entityObj == nullptr)
		{
			entityObj = std::make_shared<ScriptObject>("Stimpi.Entity");
		}

		// Start from "no entity", so a missing key or an unresolved reference never keeps a stale handle
		uint32_t handle = INVALID_ENTITY_HANDLE;
		entityObj->SetFieldValue("ID", &handle);
		DeserializeEntityReference(node["FieldData"], scene, entityObj);

		AssetHandle prefabHandle = INVALID_ASSET_HANDLE;
		if (node["FieldData"]["PrefabHandle"])
			prefabHandle = node["FieldData"]["PrefabHandle"].as<UUIDType>();
		entityObj->SetFieldValue("PrefabHandle", &prefabHandle);

		// Finally set the loaded Entity data. Entity is a reference type, so a deferred reference that
		// sets entityObj.ID later still updates the object the component holds.
		property->SetData(compObj.get(), entityObj.get());
	}

	/* ======== ScriptSerializer generic functions ======== */

	static void CallSerializeByTypeFunction(YAML::Emitter& out, Scene* scene, ScriptObject* ownerObj, ScriptField* field)
	{
		std::string fieldTypeName = field->GetFieldTypeName();
		std::shared_ptr<ScriptObject> entityObj = ownerObj->GetFieldAsObject(field->GetName(), false);
		if (entityObj)
		{
			std::shared_ptr<ScriptClass> parentClass = entityObj->GetParentClass();
			if (parentClass->GetFullName() == s_ComponentType)
				fieldTypeName = parentClass->GetFullName();
		}

		if (s_SerializeByTypeFunctions.find(fieldTypeName) != s_SerializeByTypeFunctions.end())
		{
			s_SerializeByTypeFunctions.at(fieldTypeName)(out, scene, ownerObj, field);
		}
	}

	static void CallDeserializeByTypeFunction(const YAML::Node& node, Scene* scene, ScriptObject* ownerObj, ScriptField* field)
	{
		std::string fieldTypeName = field->GetFieldTypeName();
		std::shared_ptr<ScriptObject> entityObj = ownerObj->GetFieldAsObject(field->GetName(), true);
		if (entityObj)
		{
			std::shared_ptr<ScriptClass> parentClass = entityObj->GetParentClass();
			if (parentClass->GetFullName() == s_ComponentType)
				fieldTypeName = parentClass->GetFullName();
		}

		if (s_DeserializeByTypeFunctions.find(fieldTypeName) != s_DeserializeByTypeFunctions.end())
		{
			s_DeserializeByTypeFunctions.at(fieldTypeName)(node, scene, ownerObj, field);
		}
	}

	void ScriptSerializer::RegisterSerializableTypes()
	{
		ST_REGISTER_FIELD_TYPE_SERIALIZE(s_EntityType, EntitySerialize);
		ST_REGISTER_FIELD_TYPE_SERIALIZE(s_ComponentType, ComponentSerialize);
		ST_REGISTER_FIELD_TYPE_DESERIALIZE(s_EntityType, EntityDeserialize);
		ST_REGISTER_FIELD_TYPE_DESERIALIZE(s_ComponentType, ComponentDeserialize);
	}

	void ScriptSerializer::SerializeScriptField(YAML::Emitter& out, Scene* scene, ScriptObject* ownerObj, ScriptField* field)
	{
		CallSerializeByTypeFunction(out, scene, ownerObj, field);
	}

	void ScriptSerializer::DeserializeScriptField(const YAML::Node& node, Scene* scene, ScriptObject* ownerObj, ScriptField* field)
	{
		CallDeserializeByTypeFunction(node, scene, ownerObj, field);
	}

	std::shared_ptr<const YAML::Node> ScriptSerializer::SerializeFields(ScriptInstance& instance)
	{
		Scene* scene = instance.GetEntity().GetScene();

		YAML::Emitter out;
		out << YAML::BeginMap;
		for (auto& [name, field] : instance.GetFields())
			SerializeScriptField(out, scene, instance.GetInstance().get(), field.get());
		out << YAML::EndMap;

		return std::make_shared<const YAML::Node>(YAML::Load(out.c_str()));
	}

	void ScriptSerializer::DeserializeFields(const YAML::Node& fields, ScriptInstance& instance)
	{
		Scene* scene = instance.GetEntity().GetScene();

		for (const auto& item : fields)
		{
			const YAML::Node& fieldNode = item.second;
			if (!fieldNode["Name"] || !fieldNode["Type"] || !fieldNode["FieldData"])
				continue;

			// TODO: handle other types
			FieldType fieldType = StringToFieldType(fieldNode["Type"].as<std::string>());
			if (fieldType != FieldType::FIELD_TYPE_CLASS && fieldType != FieldType::FIELD_TYPE_STRUCT)
				continue;

			if (auto field = instance.GetFieldByName(fieldNode["Name"].as<std::string>()))
				DeserializeScriptField(fieldNode, scene, instance.GetInstance().get(), field.get());
		}
	}

	std::string ScriptSerializer::FieldTypeToString(FieldType type)
	{
		switch (type)
		{
		case FieldType::UNKNOWN:			return "UNKNOWN";
		case FieldType::FIELD_TYPE_FLOAT:	return "FIELD_TYPE_FLOAT";
		case FieldType::FIELD_TYPE_INT:		return "FIELD_TYPE_INT";
		case FieldType::FIELD_TYPE_UINT:	return "FIELD_TYPE_UINT";
		case FieldType::FIELD_TYPE_CLASS:	return "FIELD_TYPE_CLASS";
		case FieldType::FIELD_TYPE_STRUCT:	return "FIELD_TYPE_STRUCT";
		}

		return "UNKNOWN";
	}

	Stimpi::FieldType ScriptSerializer::StringToFieldType(std::string type)
	{
		if (type == "FIELD_TYPE_FLOAT")		return FieldType::FIELD_TYPE_FLOAT;
		if (type == "FIELD_TYPE_INT")		return FieldType::FIELD_TYPE_INT;
		if (type == "FIELD_TYPE_UINT")		return FieldType::FIELD_TYPE_UINT;
		if (type == "FIELD_TYPE_CLASS")		return FieldType::FIELD_TYPE_CLASS;
		if (type == "FIELD_TYPE_STRUCT")	return FieldType::FIELD_TYPE_STRUCT;
		
		return FieldType::UNKNOWN;
	}

}