#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Core/Runtime.h"
#include "Stimpi/Graphics/Graphics.h"
#include "Stimpi/Physics/Physics.h"
#include "Stimpi/Asset/AssetManagerBase.h"
#include "Stimpi/Asset/AssetManagerEditor.h"
#include "Stimpi/Asset/AssetManagerRuntime.h"

#include <filesystem>

namespace Stimpi
{
	struct ST_API ProjectConfig
	{
		std::string m_Name = "Unnamed";

		std::string m_StartingScene = "Unnamed.d2s";

		std::filesystem::path m_AssetsSubDir;
		std::filesystem::path m_ScriptsSubDir;

		// Graphics config
		GraphicsConfig m_GraphicsConfig;
		// Physics config
		PhysicsConfig m_PhysicsConfig;

		// Sorting Layers - Rendering
		uint32_t m_DefaultLayerIndex = 0;
		std::vector<std::shared_ptr<SortingLayer>> m_SortingLayers;

		ProjectConfig() = default;
	};

	/**
	 * One project: its settings, folders and assets. ProjectManager has the active one.
	 *
	 * Importing an asset uses the folders of the active project, so assets can only be loaded from that one.
	 */
	class ST_API Project
	{
	public:
		enum class Subdir { VisualScripting, Icons, Misc, Shaders };

	public:
		Project(const Project&) = delete;
		Project& operator=(const Project&) = delete;

		// Only reads files, the active project is not affected. Returns nullptr on failure
		static std::shared_ptr<Project> Load(const std::filesystem::path& projectFilePath);
		// Saves to the file it was loaded from
		bool Save();

		const ProjectConfig& GetConfig() const { return m_Config; }

		// The folder of the project file, so a project can be moved
		std::filesystem::path GetProjectDir() const { return m_FilePath.parent_path(); }
		std::filesystem::path GetAssetsDir() const { return GetProjectDir() / m_Config.m_AssetsSubDir; }
		std::filesystem::path GetScriptsDir() const { return GetProjectDir() / m_Config.m_ScriptsSubDir; }
		std::filesystem::path GetResourcesDir() const { return GetProjectDir() / "resources"; }
		// For editor internal data
		std::filesystem::path GetResourcesSubdir(const Subdir& subdir) const;

		std::filesystem::path GetStartingScenePath() const { return GetAssetsDir() / "scenes" / m_Config.m_StartingScene; }

		GraphicsConfig& GetGraphicsConfig() { return m_Config.m_GraphicsConfig; }
		void SetGraphicsConfig(const GraphicsConfig& config) { m_Config.m_GraphicsConfig = config; }

		std::vector<std::shared_ptr<SortingLayer>>& GetSortingLayers() { return m_Config.m_SortingLayers; }
		static std::string GetDefaultSortingLayerName() { return "Default"; }
		uint32_t GetDefaultSortingLayerIndex() const { return m_Config.m_DefaultLayerIndex; }
		void UpdateDefaultSortingLayerIndex();

		PhysicsConfig& GetPhysicsConfig() { return m_Config.m_PhysicsConfig; }

		std::shared_ptr<AssetManagerBase> GetAssetManager() const { return m_AssetManager; }
		std::shared_ptr<AssetManagerEditor> GetEditorAssetManager() const { return std::static_pointer_cast<AssetManagerEditor>(m_AssetManager); }
		std::filesystem::path GetAssetRegistryPath() const;
		std::string GetGraphsRegistryPath() const;

	private:
		Project();

	private:
		std::filesystem::path m_FilePath;	// absolute
		ProjectConfig m_Config;

		std::shared_ptr<AssetManagerBase> m_AssetManager;
	};
}
