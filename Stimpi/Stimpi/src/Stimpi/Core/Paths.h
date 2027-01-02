#pragma once

#include "Stimpi/Core/Core.h"

#include <filesystem>

namespace Stimpi
{
	struct ProjectConfig;

	/**
	 * Files of the engine, the same for every project.
	 *
	 * ForEditor is the folder layout of the repo, ForGame the one of an exported game.
	 */
	struct ST_API EnginePaths
	{
		std::filesystem::path m_ShadersDir;
		std::filesystem::path m_CoreScript;		// Stimpi-ScriptCore.dll
		std::filesystem::path m_MonoDir;		// .NET assemblies
		std::filesystem::path m_BinDir;			// what was built, to export a game. An exported game doesn't have it

		// Relative to the working directory, which has to be a folder next to resources, such as Editor
		static EnginePaths ForEditor();
		static EnginePaths ForGame(const std::filesystem::path& gameDir);

		// buildConfig: Debug, Release or Dist
		std::filesystem::path GetRuntimeDir(const std::string& buildConfig) const { return m_BinDir / (buildConfig + "-x64-x86_64") / "Runtime"; }

		// The ones in use, ForEditor until ProjectManager::OpenGame is called
		static const EnginePaths& Get();
		static void Set(const EnginePaths& paths);
	};

	// Files of a project
	struct ST_API ProjectPaths
	{
		std::filesystem::path m_AssetsDir;
		std::filesystem::path m_ScriptsDir;		// the project's own script DLLs
		std::filesystem::path m_RegistryFile;
		std::filesystem::path m_GraphsDir;		// shader graphs, <shader handle>.egh

		static ProjectPaths ForEditor(const std::filesystem::path& projectFilePath, const ProjectConfig& config);
		static ProjectPaths ForGame(const std::filesystem::path& gameDir);

		static std::filesystem::path GetGameProjectFile(const std::filesystem::path& gameDir);
	};
}
