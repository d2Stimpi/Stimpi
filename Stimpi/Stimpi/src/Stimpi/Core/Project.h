#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Core/Paths.h"
#include "Stimpi/Core/Runtime.h"
#include "Stimpi/Graphics/Graphics.h"
#include "Stimpi/Physics/Physics.h"
#include "Stimpi/Asset/AssetManagerBase.h"
#include "Stimpi/Asset/AssetManagerEditor.h"
#include "Stimpi/Asset/AssetManagerRuntime.h"
#include "Stimpi/Utils/ConfigFile.h"

#include <filesystem>
#include <optional>

namespace Stimpi
{
	// Saved in the project file, the exported game doesn't have it
	struct ST_API ExportConfig
	{
		std::string m_GameName = "Game";
		std::vector<FilePath> m_AlwaysInclude;	// assets and scenes that nothing references, relative to the assets folder
		ConfigFile m_GameConfig;				// written to config.ini
	};

	struct ST_API ProjectConfig
	{
		std::string m_Name = "Unnamed";

		std::string m_StartingScene = "Unnamed.d2s";

		std::filesystem::path m_AssetsSubDir;

		// Graphics config
		GraphicsConfig m_GraphicsConfig;
		// Physics config
		PhysicsConfig m_PhysicsConfig;

		// Sorting Layers - Rendering
		uint32_t m_DefaultLayerIndex = 0;
		std::vector<std::shared_ptr<SortingLayer>> m_SortingLayers;

		ExportConfig m_ExportConfig;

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
		enum class Subdir { Icons, Misc };

	public:
		Project(const Project&) = delete;
		Project& operator=(const Project&) = delete;

		// Only reads files, the active project is not affected. Returns nullptr on failure
		static std::shared_ptr<Project> Load(const std::filesystem::path& projectFilePath);
		// Loads the project of an exported game
		static std::shared_ptr<Project> LoadGame(const std::filesystem::path& gameDir);
		// Saves to the file it was loaded from
		bool Save();
		// Compares the settings with the project file, not the asset registry
		bool HasUnsavedSettings() const;

		const ProjectConfig& GetConfig() const { return m_Config; }

		const std::filesystem::path& GetFilePath() const { return m_FilePath; }
		// The folder of the project file, so a project can be moved
		std::filesystem::path GetProjectDir() const { return m_FilePath.parent_path(); }
		const ProjectPaths& GetPaths() const { return m_Paths; }
		std::filesystem::path GetAssetsDir() const { return m_Paths.m_AssetsDir; }
		// For editor internal data, an exported game doesn't have it
		std::filesystem::path GetResourcesDir() const { return GetProjectDir() / "resources"; }
		std::filesystem::path GetResourcesSubdir(const Subdir& subdir) const;

		std::filesystem::path GetStartingScenePath() const { return GetAssetsDir() / "scenes" / m_Config.m_StartingScene; }

		GraphicsConfig& GetGraphicsConfig() { return m_Config.m_GraphicsConfig; }
		void SetGraphicsConfig(const GraphicsConfig& config) { m_Config.m_GraphicsConfig = config; }

		std::vector<std::shared_ptr<SortingLayer>>& GetSortingLayers() { return m_Config.m_SortingLayers; }
		static std::string GetDefaultSortingLayerName() { return "Default"; }
		uint32_t GetDefaultSortingLayerIndex() const { return m_Config.m_DefaultLayerIndex; }
		void UpdateDefaultSortingLayerIndex();

		PhysicsConfig& GetPhysicsConfig() { return m_Config.m_PhysicsConfig; }

		ExportConfig& GetExportConfig() { return m_Config.m_ExportConfig; }

		std::shared_ptr<AssetManagerBase> GetAssetManager() const { return m_AssetManager; }
		std::shared_ptr<AssetManagerEditor> GetEditorAssetManager() const { return std::static_pointer_cast<AssetManagerEditor>(m_AssetManager); }
		std::filesystem::path GetAssetRegistryPath() const { return m_Paths.m_RegistryFile; }
		std::string GetGraphsRegistryPath() const;

	private:
		Project();

		// Uses the folder layout of the Editor if there are no paths
		static std::shared_ptr<Project> Load(const std::filesystem::path& projectFilePath, const std::optional<ProjectPaths>& paths);

	private:
		std::filesystem::path m_FilePath;	// absolute
		ProjectConfig m_Config;
		ProjectPaths m_Paths;

		std::shared_ptr<AssetManagerBase> m_AssetManager;
	};
}
