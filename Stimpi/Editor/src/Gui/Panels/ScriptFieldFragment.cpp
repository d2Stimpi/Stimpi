#include "stpch.h"
#include "Gui/Panels/ScriptFieldFragment.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scene/Scene.h"
#include "Stimpi/Scripting/ScriptGlueTypes.h"
#include "Stimpi/Asset/Prefab.h"

#include "Gui/Components/Input.h"
#include "Gui/Components/UIPayload.h"
#include "Gui/Panels/SceneHierarchyWindow.h"

#define ST_ADD_FIELD_TYPE_UNPACK(FieldName, ReadFunc)				s_ScriptFieldUnpackFunctions[FieldName] = ReadFunc;
#define ST_ADD_FIELD_TYPE_PACK(FieldName, WriteFunc)				s_ScriptFieldPackFunctions[FieldName] = WriteFunc;

#define ST_REGISTER_FIELD_FRAGMENT_TYPE(FieldTypeName, Func)		s_ScriptFieldTypeFragmentFunctions[FieldTypeName] = Func;
#define ST_REGISTER_FIELD_PAYLOAD_TYPE(FieldTypeName, Func)			s_ScriptFieldTypePayloadFunctions[FieldTypeName] = Func;

namespace Stimpi
{
	// TODO: use these
	static std::unordered_map<std::string, std::function<void(void)>> s_ScriptFieldUnpackFunctions;
	static std::unordered_map<std::string, std::function<void(void)>> s_ScriptFieldPackFunctions;

	// returns a "tagStr" that can be shown in InputText box
	static std::unordered_map<std::string, std::function<std::string(ScriptObject*, ScriptField*)>> s_ScriptFieldTypeFragmentFunctions;
	static std::unordered_map<std::string, std::function<void(ScriptObject*, ScriptField*)>> s_ScriptFieldTypePayloadFunctions;

	// Looks in the scene of the inspected entity, which is not the active scene when a prefab is edited.
	// Returns an empty Entity if the referenced one no longer exists
	static Entity GetReferencedEntity(uint32_t handle)
	{
		Scene* scene = SceneHierarchyWindow::GetSelectedEntity().GetScene();
		if (scene == nullptr)
			return {};

		Entity entity = scene->GetEntityByHandle((entt::entity)handle);
		return scene->IsEntityValid(entity) ? entity : Entity();
	}

	// Entity field type

	static std::string EntityFieldTypeFragment(ScriptObject* ownerObj, ScriptField* field)
	{
		uint32_t fieldData = INVALID_ENTITY_HANDLE;
		AssetHandle prefabHandle = INVALID_ASSET_HANDLE;
		auto entityObj = ownerObj->GetFieldAsObject(field->GetName(), false);
		if (entityObj)
		{
			entityObj->GetFieldValue("ID", &fieldData);
			entityObj->GetFieldValue("PrefabHandle", &prefabHandle);
		}

		Entity entity = GetReferencedEntity(fieldData);
		std::string tagStr = "None";
		if (entity)
		{
			TagComponent tag = entity.GetComponent<TagComponent>();
			tagStr = tag.m_Tag;
		}
		else if (prefabHandle)
		{
			auto prefabAsset = AssetManager::GetAsset<Prefab>(prefabHandle);
			if (prefabAsset->GetType() == Prefab::GetTypeStatic())
			{
				tagStr = prefabAsset->GetName();
			}
		}

		return tagStr;
	}

	static void EntityFieldTypePayload(ScriptObject* ownerObj, ScriptField* field)
	{
		UIPayload::BeginTarget(PAYLOAD_DATA_TYPE_ENTITY, [&ownerObj, &field](void* data, uint32_t size)
			{
				AssetHandle handle = INVALID_ASSET_HANDLE;
				auto entityObj = ownerObj->GetFieldAsObject(field->GetName(), true);
				entityObj->SetFieldValue("ID", data);
				entityObj->SetFieldValue("PrefabHandle", &handle);
			});

		UIPayload::BeginTarget(PAYLOAD_PREFAB, [&ownerObj, &field](void* data, uint32_t size)
			{
				uint32_t handle = INVALID_ENTITY_HANDLE;
				auto entityObj = ownerObj->GetFieldAsObject(field->GetName(), true);
				entityObj->SetFieldValue("ID", &handle);
				entityObj->SetFieldValue("PrefabHandle", data);
			});
	}

	// Component field type

	static std::string ComponentFieldTypeFragment(ScriptObject* ownerObj, ScriptField* field)
	{
		uint32_t fieldData = INVALID_ENTITY_HANDLE;
		AssetHandle prefabHandle = INVALID_ASSET_HANDLE;
		std::shared_ptr<ScriptObject> compObj = ownerObj->GetFieldAsObject(field->GetName(), true);
		std::shared_ptr<ScriptClass> parent = compObj->GetParentClass();
		std::shared_ptr<ScriptProperty> property = parent->GetPropertyByName("Entity");
		std::shared_ptr<ScriptObject> entityObj = property->GetData(compObj.get());
		if (entityObj)
		{
			entityObj->GetFieldValue("ID", &fieldData);
			entityObj->GetFieldValue("PrefabHandle", &prefabHandle);
		}

		Entity entity = GetReferencedEntity(fieldData);
		std::string tagStr = "None";
		if (entity)
		{
			TagComponent tag = entity.GetComponent<TagComponent>();
			tagStr = tag.m_Tag;
		}
		else if (prefabHandle)
		{
			auto prefabAsset = AssetManager::GetAsset<Prefab>(prefabHandle);
			if (prefabAsset->GetType() == Prefab::GetTypeStatic())
			{
				tagStr = prefabAsset->GetName();
			}
		}

		return tagStr;
	}


#define HAS_COMPONENT_BY_TYPENAME_IFELSE(Entity, ComponentName, Variable)	\
		if (Variable == #ComponentName)						\
		{												\
			Entity.AddComponent<ComponentName>(ComponentName(Node[#ComponentName]));	\
		}

	static void ComponentFieldTypePayload(ScriptObject* ownerObj, ScriptField* field)
	{
		UIPayload::BeginTarget(PAYLOAD_DATA_TYPE_ENTITY, [&ownerObj, &field](void* data, uint32_t size)
			{
				AssetHandle handle = INVALID_ASSET_HANDLE;
				Entity entity = *(Entity*)data;
				std::string fieldTypeName = field->GetFieldTypeName();

				std::string name = s_ComponentTypeBaseStr;
				name.append(field->GetFieldTypeShortName());
				bool hasComponent = entity.HasComponent(name);
				if (hasComponent)
				{
					// Get field that was inspected for having required Component type
					auto compObj = ownerObj->GetFieldAsObject(field->GetName(), true);

					// Get parent from the Component type field
					std::shared_ptr<ScriptClass> parent = compObj->GetParentClass();

					// Get the Entity data, defined as C# Property type
					std::shared_ptr<ScriptProperty> property = parent->GetPropertyByName("Entity");

					// Get Entity data from Component object
					std::shared_ptr<ScriptObject> entityObj = property->GetData(compObj.get());
					if (entityObj == nullptr)
					{
						entityObj = std::make_shared<ScriptObject>("Stimpi.Entity");
					}
					entityObj->SetFieldValue("ID", data);
					entityObj->SetFieldValue("PrefabHandle", &handle);
					property->SetData(compObj.get(), entityObj.get());
				}
			});

		UIPayload::BeginTarget(PAYLOAD_PREFAB, [&ownerObj, &field](void* data, uint32_t size)
			{
				uint32_t handle = INVALID_ENTITY_HANDLE;
				std::string fieldTypeName = field->GetFieldTypeName();
				AssetHandle prefabHandle = *(AssetHandle*)data;
				auto prefabAsset = AssetManager::GetAsset<Prefab>(prefabHandle);

				if (prefabAsset->GetType() == Prefab::GetTypeStatic())
				{
					if (fieldTypeName == s_QuadComponentType)
					{
						if (!prefabAsset->HasComponent<QuadComponent>())
							return;
					}
				}

				auto compObj = ownerObj->GetFieldAsObject(field->GetName(), true);
				std::shared_ptr<ScriptClass> parent = compObj->GetParentClass();
				std::shared_ptr<ScriptProperty> property = parent->GetPropertyByName("Entity");
				std::shared_ptr<ScriptObject> entityObj = property->GetData(compObj.get());

				if (entityObj == nullptr)
				{
					entityObj = std::make_shared<ScriptObject>("Stimpi.Entity");
				}
				entityObj->SetFieldValue("ID", &handle);
				entityObj->SetFieldValue("PrefabHandle", data);
				property->SetData(compObj.get(), entityObj.get());

				AssetHandle assetH = INVALID_ASSET_HANDLE;
				entityObj->GetFieldValue("PrefabHandle", &assetH);
				assetH;

			});
	}

	/* ======== ScriptFieldFragment generic functions ======== */

	void ScriptFieldFragment::RegisterScriptFieldFunctions()
	{
		// Entity
		ST_REGISTER_FIELD_FRAGMENT_TYPE(s_EntityType, EntityFieldTypeFragment);
		ST_REGISTER_FIELD_PAYLOAD_TYPE(s_EntityType, EntityFieldTypePayload);
		// QuadComponent
		ST_REGISTER_FIELD_FRAGMENT_TYPE(s_QuadComponentType, ComponentFieldTypeFragment);
		ST_REGISTER_FIELD_PAYLOAD_TYPE(s_QuadComponentType, ComponentFieldTypePayload);
		// Generic Component type
		ST_REGISTER_FIELD_FRAGMENT_TYPE(s_ComponentType, ComponentFieldTypeFragment);
		ST_REGISTER_FIELD_PAYLOAD_TYPE(s_ComponentType, ComponentFieldTypePayload);		
	}

	bool ScriptFieldFragment::IsFieldTypeSupported(ScriptObject* ownerObj, ScriptField* field)
	{
		if (ownerObj && field)
		{
			std::string fieldTypeName = field->GetFieldTypeName();
			std::shared_ptr<ScriptObject> entityObj = ownerObj->GetFieldAsObject(field->GetName(), true);
			if (entityObj)
			{
				std::shared_ptr<ScriptClass> parentClass = entityObj->GetParentClass();
				if (parentClass->GetFullName() == "Stimpi.Component")
					fieldTypeName = parentClass->GetFullName();
			}
			
			return s_ScriptFieldTypeFragmentFunctions.find(fieldTypeName) != s_ScriptFieldTypeFragmentFunctions.end();
		}

		return false;
	}

	void ScriptFieldFragment::ScriptFieldInput(ScriptObject* ownerObj, ScriptField* field)
	{
		if (ownerObj == nullptr || field == nullptr)
			ST_CORE_ASSERT("ScriptFieldFragment - invalid params");

		auto selectedEntity = SceneHierarchyWindow::GetSelectedEntity();
		std::string fieldTypeShortName = field->GetFieldTypeShortName();

		std::string tagStr = CallFragmentFunction(ownerObj, field);

		// Unique field label
		std::string label = fmt::format("{}##ScriptClassField_{}_{}", field->GetName(), field->GetName(), (uint32_t)selectedEntity);
		std::string text = fmt::format("{} ({})", tagStr, fieldTypeShortName);
		UI::Input::InputText(label.c_str(), text.data(), text.length(), ImGuiInputTextFlags_ReadOnly);

		HandlePayloadType(ownerObj, field);
	}

	std::string ScriptFieldFragment::CallFragmentFunction(ScriptObject* ownerObj, ScriptField* field)
	{
		std::string fieldTypeName = field->GetFieldTypeName();
		std::shared_ptr<ScriptObject> entityObj = ownerObj->GetFieldAsObject(field->GetName(), true);
		if (entityObj)
		{
			std::shared_ptr<ScriptClass> parentClass = entityObj->GetParentClass();
			if (parentClass->GetFullName() == s_ComponentType)
				fieldTypeName = parentClass->GetFullName();
		}

		if (s_ScriptFieldTypeFragmentFunctions.find(fieldTypeName) != s_ScriptFieldTypeFragmentFunctions.end())
		{
			return s_ScriptFieldTypeFragmentFunctions.at(fieldTypeName)(ownerObj, field);
		}

		return "Unknown";
	}

	void ScriptFieldFragment::HandlePayloadType(ScriptObject* ownerObj, ScriptField* field)
	{
		std::string fieldTypeName = field->GetFieldTypeName();
		std::shared_ptr<ScriptObject> entityObj = ownerObj->GetFieldAsObject(field->GetName(), true);
		if (entityObj)
		{
			std::shared_ptr<ScriptClass> parentClass = entityObj->GetParentClass();
			if (parentClass->GetFullName() == s_ComponentType)
				fieldTypeName = parentClass->GetFullName();
		}

		if (s_ScriptFieldTypePayloadFunctions.find(fieldTypeName) != s_ScriptFieldTypePayloadFunctions.end())
		{
			return s_ScriptFieldTypePayloadFunctions.at(fieldTypeName)(ownerObj, field);
		}

	}

}