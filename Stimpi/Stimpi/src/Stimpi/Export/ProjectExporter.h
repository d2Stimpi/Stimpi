#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Core/Project.h"
#include "Stimpi/Export/ExportFolder.h"
#include "Stimpi/Export/ExportManifest.h"

#include <filesystem>
#include <memory>

namespace Stimpi
{
	enum class ExportBuildConfig { Debug, Release, Dist };

	// Chosen for each export and not saved in the project, because it depends on the PC
	struct ExportOptions
	{
		std::filesystem::path m_OutputDir;								// new, empty, or with an earlier export
		ExportBuildConfig m_BuildConfig = ExportBuildConfig::Release;	// selects the folder in bin/
		std::filesystem::path m_MonoDir;								// empty: the one that the Editor uses
	};

	/**
	 * Creates a folder with a game that runs without the Editor.
	 *
	 * Reads the scenes and other assets on disk, so unsaved changes to them are not exported. The settings are those
	 * of the open project, also if they are not saved. See Docs/Ideas/ProjectExporter.md
	 */
	class ST_API ProjectExporter
	{
	public:
		static std::string BuildConfigToString(ExportBuildConfig config);

		ProjectExporter(std::shared_ptr<Project> project, const ExportOptions& options);

		// Only reads files. Look at m_Errors before using it
		ExportManifest BuildManifest() const;

		// Writes the game to the output folder, and replaces the last export in it. Fails if the manifest has errors, or a changed file without an action.
		// Returns false on failure, GetError tells why. The next export cleans up after it
		bool Export(const ExportManifest& manifest);
		const std::string& GetError() const { return m_Error; }

	private:
		void AddAssets(ExportManifest& manifest) const;
		// Adds an error if the game can't start with it. Returns false if it can't be read
		bool CheckStartingScene(ExportManifest& manifest) const;
		void AddEngineResources(ExportManifest& manifest) const;
		void AddMono(ExportManifest& manifest) const;
		void AddBinaries(ExportManifest& manifest) const;
		void CheckGameConfig(ExportManifest& manifest) const;
		void CheckOutputDir(ExportManifest& manifest) const;

		// Throw a std::exception on failure
		ExportFolder OpenOutputDir() const;
		void WriteGame(const ExportManifest& manifest) const;
		static void CheckSources(const ExportManifest& manifest, const std::filesystem::path& outputDir);
		ConfigFile CreateGameConfig() const;

	private:
		std::shared_ptr<Project> m_Project;		// only read
		ExportOptions m_Options;
		std::string m_Error;
	};
}
