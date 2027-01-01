#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Core/Project.h"
#include "Stimpi/Export/ExportManifest.h"

#include <filesystem>
#include <memory>

namespace Stimpi
{
	enum class ExportBuildConfig { Debug, Release, Dist };

	// Chosen for each export and not saved in the project, because it depends on the PC
	struct ExportOptions
	{
		std::filesystem::path m_OutputDir;
		ExportBuildConfig m_BuildConfig = ExportBuildConfig::Release;	// selects the folder in bin/
		std::filesystem::path m_MonoDir;								// empty: the one that the Editor uses
	};

	/**
	 * Creates a folder with a game that runs without the Editor.
	 *
	 * Reads the files on disk, so unsaved changes are not exported. See Docs/Ideas/ProjectExporter.md
	 */
	class ST_API ProjectExporter
	{
	public:
		ProjectExporter(std::shared_ptr<Project> project, const ExportOptions& options);

		// Only reads files. Look at m_Errors before using it
		ExportManifest BuildManifest() const;

	private:
		void AddAssets(ExportManifest& manifest) const;
		// Adds an error if the game can't start with it. Returns false if it can't be read
		bool CheckStartingScene(ExportManifest& manifest) const;
		void AddEngineResources(ExportManifest& manifest) const;
		void AddMono(ExportManifest& manifest) const;
		void AddBinaries(ExportManifest& manifest) const;

	private:
		std::shared_ptr<Project> m_Project;		// only read
		ExportOptions m_Options;
	};
}
