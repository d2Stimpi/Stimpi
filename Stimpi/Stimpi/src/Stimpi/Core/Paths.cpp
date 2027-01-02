#include "stpch.h"
#include "Stimpi/Core/Paths.h"

#include "Stimpi/Core/Project.h"

namespace Stimpi
{
	static constexpr const char* s_CoreScriptName = "Stimpi-ScriptCore.dll";

	static EnginePaths s_EnginePaths = EnginePaths::ForEditor();

	EnginePaths EnginePaths::ForEditor()
	{
		EnginePaths paths;
		paths.m_ShadersDir = "../resources/shaders";
		paths.m_CoreScript = std::filesystem::path("../resources/scripts") / s_CoreScriptName;
		paths.m_MonoDir = "../mono/lib/mono/4.5";
		paths.m_BinDir = "../bin";
		return paths;
	}

	EnginePaths EnginePaths::ForGame(const std::filesystem::path& gameDir)
	{
		auto engineDir = gameDir / "data" / "engine";

		EnginePaths paths;
		paths.m_ShadersDir = engineDir / "shaders";
		paths.m_CoreScript = engineDir / "scripts" / s_CoreScriptName;
		paths.m_MonoDir = engineDir / "mono";
		return paths;
	}

	const EnginePaths& EnginePaths::Get()
	{
		return s_EnginePaths;
	}

	void EnginePaths::Set(const EnginePaths& paths)
	{
		s_EnginePaths = paths;
	}

	ProjectPaths ProjectPaths::ForEditor(const std::filesystem::path& projectFilePath, const ProjectConfig& config)
	{
		auto projectDir = projectFilePath.parent_path();

		ProjectPaths paths;
		paths.m_AssetsDir = projectDir / config.m_AssetsSubDir;
		paths.m_ScriptsDir = paths.m_AssetsDir / "scripts";
		paths.m_RegistryFile = projectDir / "resources" / (config.m_Name + "_Registry.d2ar");
		paths.m_GraphsDir = projectDir / "resources" / "vs";
		return paths;
	}

	ProjectPaths ProjectPaths::ForGame(const std::filesystem::path& gameDir)
	{
		auto dataDir = gameDir / "data";

		ProjectPaths paths;
		paths.m_AssetsDir = dataDir / "assets";
		paths.m_ScriptsDir = paths.m_AssetsDir / "scripts";
		paths.m_RegistryFile = dataDir / "registry.d2ar";
		paths.m_GraphsDir = dataDir / "graphs";
		return paths;
	}

	std::filesystem::path ProjectPaths::GetGameProjectFile(const std::filesystem::path& gameDir)
	{
		return gameDir / "data" / "project.d2sproj";
	}
}
