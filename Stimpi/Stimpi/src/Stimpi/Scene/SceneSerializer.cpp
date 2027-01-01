#include "stpch.h"
#include "Stimpi/Scene/SceneSerializer.h"

#include "Stimpi/Scene/Component.h"
#include "Stimpi/Scene/Entity.h"
#include "Stimpi/Utils/SystemUtils.h"

namespace Stimpi
{

	SceneSerializer::SceneSerializer(Scene* scene)
		: m_Scene(scene)
	{
	}

	bool SceneSerializer::Serialize(const std::string& filePath)
	{
		return FileSystem::WriteToFile(filePath, SerializeToString());
	}

	std::string SceneSerializer::SerializeToString()
	{
		YAML::Emitter out;

		out << YAML::Block;
		out << YAML::BeginMap;
		out << YAML::Key << "Scene" << YAML::Value;

		out << YAML::BeginMap;
		for (auto& entity : m_Scene->m_Entities)
		{
			out << YAML::Key << "Entity" << YAML::Value;
			entity.Serialize(out);
		}
		out << YAML::EndMap;

		out << YAML::EndMap;

		return out.c_str();
	}

	bool SceneSerializer::Deseriealize(const std::string& filePath)
	{
		try
		{
			YAML::Node loadData = YAML::LoadFile(filePath);
			YAML::Node scene = loadData["Scene"];
			if (!scene)
			{
				ST_CORE_ERROR("{} is not a scene file", filePath);
				return false;
			}

			// Script fields can reference entities that appear later in the file
			DeferredEntityReferencesScope deferredReferences;

			for (YAML::const_iterator it = scene.begin(); it != scene.end(); it++)
			{
				YAML::Node entityNode = it->second;
				Entity entity;	// TODO: move Entity deserialization code to Entity class
				if (entityNode["TagComponent"])	// TODO: Some other validate method? Use UUID?
				{
					UUID uuid;
					std::string tag = entityNode["TagComponent"]["Tag"].as<std::string>();
					// Temp for compatibility
					if (entityNode["UUIDComponent"])
					{
						uuid = entityNode["UUIDComponent"]["UUID"].as<uint64_t>();
					}

					entity = m_Scene->CreateEntity(tag, uuid);

					if (entityNode["HierarchyComponent"])
					{
						entity.AddComponent<HierarchyComponent>(entityNode["HierarchyComponent"]);
					}
					if (entityNode["QuadComponent"])
					{
						entity.AddComponent<QuadComponent>(entityNode["QuadComponent"]);
					}
					if (entityNode["CircleComponent"])
					{
						entity.AddComponent<CircleComponent>(entityNode["CircleComponent"]);
					}
					if (entityNode["SpriteComponent"])
					{
						entity.AddComponent<SpriteComponent>(entityNode["SpriteComponent"]);
					}
					if (entityNode["SortingGroupComponent"])
					{
						entity.AddComponent<SortingGroupComponent>(entityNode["SortingGroupComponent"]);
					}
					if (entityNode["AnimatedSpriteComponent"])
					{
						entity.AddComponent<AnimatedSpriteComponent>(entityNode["AnimatedSpriteComponent"]);
					}
					if (entityNode["ScriptComponent"])
					{
						entity.AddComponent<ScriptComponent>(entityNode["ScriptComponent"]);
					}
					if (entityNode["CameraComponent"])
					{
						entity.AddComponent<CameraComponent>(entityNode["CameraComponent"]);
					}
					if (entityNode["RigidBody2DComponent"])
					{
						entity.AddComponent<RigidBody2DComponent>(entityNode["RigidBody2DComponent"]);
					}
					if (entityNode["BoxCollider2DComponent"])
					{
						entity.AddComponent<BoxCollider2DComponent>(entityNode["BoxCollider2DComponent"]);
					}
					if (entityNode["PrefabComponent"])
					{
						entity.AddComponent<PrefabComponent>(entityNode["PrefabComponent"]);
					}
				}
			}
		}
		catch (const std::exception& e)
		{
			// The file is missing, or its content is invalid
			ST_CORE_ERROR("Failed to read scene {}: {}", filePath, e.what());
			return false;
		}

		return true;
	}

}