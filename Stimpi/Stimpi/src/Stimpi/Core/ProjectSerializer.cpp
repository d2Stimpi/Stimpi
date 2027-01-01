#include "stpch.h"
#include "Stimpi/Core/ProjectSerializer.h"

#include "Stimpi/Log.h"
#include "Stimpi/Utils/SystemUtils.h"

#include <yaml-cpp/yaml.h>

namespace Stimpi
{

	// A mistake in here doesn't keep the project from opening, it can still be edited
	static void DeserializeExportConfig(const YAML::Node& node, ExportConfig& exportConfig)
	{
		try
		{
			if (node["GameName"])
				exportConfig.m_GameName = node["GameName"].as<std::string>();

			YAML::Node alwaysInclude = node["AlwaysInclude"];
			if (alwaysInclude && !alwaysInclude.IsSequence())
				ST_CORE_ERROR("Export settings: AlwaysInclude has to be a list");
			for (auto asset : alwaysInclude)
				exportConfig.m_AlwaysInclude.emplace_back(std::filesystem::u8path(asset.as<std::string>()));

			for (auto section : node["GameConfig"])
			{
				for (auto value : section.second)
				{
					std::string text = value.second.IsNull() ? "" : value.second.as<std::string>();
					exportConfig.m_GameConfig.Set(section.first.as<std::string>(), value.first.as<std::string>(), text);
				}
			}
		}
		catch (const std::exception& e)
		{
			ST_CORE_ERROR("The export settings of the project can't be read completely: {}", e.what());
		}
	}

	static std::string SerializeConfig(const ProjectConfig& projectConfig, bool isGame)
	{
		YAML::Emitter out;

		out << YAML::Block;
		out << YAML::BeginMap;
		{
			out << YAML::Key << "Project" << YAML::Value;
			out << YAML::BeginMap;
			{
				out << YAML::Key << "Name" << YAML::Value << projectConfig.m_Name;
				out << YAML::Key << "StartingScene" << YAML::Value << projectConfig.m_StartingScene;
				if (!isGame)	// it has a fixed folder layout
					out << YAML::Key << "AssetsSubDir" << YAML::Value << projectConfig.m_AssetsSubDir.string();

				// Graphic config
				out << YAML::Key << "Graphics" << YAML::Value;
				out << YAML::BeginMap;
				{
					out << YAML::Key << "RenderingOrderAxis" << YAML::Value << RenderingOrderAxisToString(projectConfig.m_GraphicsConfig.m_RenderingOrderAxis);
				}
				out << YAML::EndMap;

				// Physics config
				out << YAML::Key << "Physics" << YAML::Value;
				out << YAML::BeginMap;
				{
					out << YAML::Key << "GravityFoce" << YAML::Value;
					out << YAML::BeginSeq;
					{
						out << projectConfig.m_PhysicsConfig.m_GravityForce.x << projectConfig.m_PhysicsConfig.m_GravityForce.y;
					}
					out << YAML::EndSeq;
				}
				out << YAML::EndMap;

				// SortingLayers config
				out << YAML::Key << "SortingLayers" << YAML::Value;
				out << YAML::BeginMap;
				{
					for (auto& layer : projectConfig.m_SortingLayers)
					{
						out << YAML::Key << "Layer" << YAML::Value;
						out << YAML::BeginMap;
						{
							out << YAML::Key << "Name" << YAML::Value << layer->m_Name;
						}
						out << YAML::EndMap;
					}
				}
				out << YAML::EndMap;

				// Export config
				if (!isGame)
				{
					out << YAML::Key << "Export" << YAML::Value;
					out << YAML::BeginMap;
					{
						const ExportConfig& exportConfig = projectConfig.m_ExportConfig;
						out << YAML::Key << "GameName" << YAML::Value << exportConfig.m_GameName;

						out << YAML::Key << "AlwaysInclude" << YAML::Value;
						out << YAML::BeginSeq;
						for (auto& asset : exportConfig.m_AlwaysInclude)
							out << asset.GetPath().generic_u8string();
						out << YAML::EndSeq;

						out << YAML::Key << "GameConfig" << YAML::Value;
						out << YAML::BeginMap;
						for (auto& [section, values] : exportConfig.m_GameConfig.GetSections())
						{
							out << YAML::Key << section << YAML::Value;
							out << YAML::BeginMap;
							for (auto& [key, value] : values)
								out << YAML::Key << key << YAML::Value << value;
							out << YAML::EndMap;
						}
						out << YAML::EndMap;
					}
					out << YAML::EndMap;
				}
			}
			out << YAML::EndMap;
		}
		out << YAML::EndMap;

		return out.c_str();
	}

	std::string ProjectSerializer::SerializeToString(const ProjectConfig& projectConfig)
	{
		return SerializeConfig(projectConfig, false);
	}

	bool ProjectSerializer::Serialize(const std::filesystem::path& projectFilePath, const ProjectConfig& projectConfig)
	{
		return FileSystem::WriteToFile(projectFilePath, SerializeConfig(projectConfig, false));
	}

	bool ProjectSerializer::SerializeGame(const std::filesystem::path& projectFilePath, const ProjectConfig& projectConfig)
	{
		return FileSystem::WriteToFile(projectFilePath, SerializeConfig(projectConfig, true));
	}

	bool ProjectSerializer::Deserialize(const std::filesystem::path& projectFilePath, ProjectConfig& projectConfig)
	{
		try
		{
			YAML::Node loadData = YAML::LoadFile(projectFilePath.string());
			YAML::Node node = loadData["Project"];
			if (!node)
			{
				ST_CORE_ERROR("{} is not a project file", projectFilePath.string());
				return false;
			}

			if (node["Name"])
			{
				projectConfig.m_Name = node["Name"].as<std::string>();
			}
			if (node["StartingScene"])
			{
				projectConfig.m_StartingScene = node["StartingScene"].as<std::string>();
			}
			if (node["AssetsSubDir"])
			{
				projectConfig.m_AssetsSubDir = node["AssetsSubDir"].as<std::string>();
			}

			// Graphics config
			if (node["Graphics"])
			{
				YAML::Node graphics = node["Graphics"];
				if (graphics["RenderingOrderAxis"])
				{
					projectConfig.m_GraphicsConfig.m_RenderingOrderAxis = StringToRenderingOrderAxis(graphics["RenderingOrderAxis"].as<std::string>());
				}
				else
				{
					projectConfig.m_GraphicsConfig.m_RenderingOrderAxis = RenderingOrderAxis::None;
				}
			}

			// Physics config
			if (node["Physics"])
			{
				YAML::Node physics = node["Physics"];
				if (physics["GravityFoce"])
				{
					YAML::Node gravity = physics["GravityFoce"];
					projectConfig.m_PhysicsConfig.m_GravityForce = glm::vec2(gravity[0].as<float>(), gravity[1].as<float>());
				}
			}

			// SortingLayers config
			if (node["SortingLayers"])
			{
				uint32_t layerIndex = 0;
				YAML::Node sortingLayers = node["SortingLayers"];
				for (YAML::const_iterator it = sortingLayers.begin(); it != sortingLayers.end(); it++)
				{
					YAML::Node layerNode = it->second;
					std::shared_ptr<SortingLayer> newLayer;
				
					if (layerNode["Name"])
					{
						newLayer = std::make_shared<SortingLayer>(layerNode["Name"].as<std::string>(), layerIndex);
						// Cache the "Default" layer value
						if (newLayer->m_Name == Project::GetDefaultSortingLayerName())
							projectConfig.m_DefaultLayerIndex = layerIndex;

						layerIndex++;
					}

					if (newLayer)
						projectConfig.m_SortingLayers.emplace_back(newLayer);
				}
			}

			// Export config
			if (node["Export"])
				DeserializeExportConfig(node["Export"], projectConfig.m_ExportConfig);
		}
		catch (const YAML::Exception& e)
		{
			ST_CORE_ERROR("Failed to read project file {}: {}", projectFilePath.string(), e.what());
			return false;
		}

		return true;
	}

}
