#include "stpch.h"
#include "Stimpi/Export/ProjectExporter.h"

#include "Stimpi/Export/AssetDependencyCollector.h"

#include <yaml-cpp/yaml.h>

namespace Stimpi
{
	// What Stimpi-ScriptCore and the scripts use of .NET
	static const std::vector<std::string> s_MonoAssemblies = {
		"mscorlib.dll", "System.dll", "System.Core.dll", "System.Xml.dll", "System.Configuration.dll",
		"System.Security.dll", "System.Numerics.dll", "Mono.Security.dll"
	};

	static const std::vector<std::string> s_RuntimeLibraries = { "Stimpi.dll", "SDL2.dll", "yaml-cppd.dll" };

	static std::string BuildConfigToString(ExportBuildConfig config)
	{
		switch (config)
		{
		case ExportBuildConfig::Debug:		return "Debug";
		case ExportBuildConfig::Release:	return "Release";
		case ExportBuildConfig::Dist:		return "Dist";
		}
		return "Release";
	}

	// Sorted, so the manifest is the same each time
	static std::vector<std::filesystem::path> FindFiles(const std::filesystem::path& dir, const std::string& extension)
	{
		std::vector<std::filesystem::path> files;
		if (std::filesystem::is_directory(dir))
		{
			for (auto& entry : std::filesystem::directory_iterator(dir))
			{
				if (entry.is_regular_file() && entry.path().extension() == extension)
					files.push_back(entry.path());
			}
		}
		std::sort(files.begin(), files.end());
		return files;
	}

	static void AddRequiredFile(ExportManifest& manifest, ExportFileType type, const std::filesystem::path& source, const std::filesystem::path& destination)
	{
		auto absoluteSource = std::filesystem::absolute(source).lexically_normal();
		if (std::filesystem::is_regular_file(absoluteSource))
			manifest.AddFile({ type, absoluteSource, destination, "" });
		else
			manifest.AddError(fmt::format("File not found: {}", absoluteSource.u8string()));
	}

	static bool IsValidFileName(const std::string& name)
	{
		bool hasInvalidChars = std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || strchr("<>:\"/\\|?*", c); });
		if (name.empty() || hasInvalidChars || name.back() == '.' || name.back() == ' ' || name.front() == ' ')
			return false;

		// Names of devices on Windows, also with an extension
		std::string device = name.substr(0, name.find('.'));
		std::transform(device.begin(), device.end(), device.begin(), [](unsigned char c) { return (char)std::toupper(c); });
		if (device == "CON" || device == "PRN" || device == "AUX" || device == "NUL")
			return false;
		return !(device.size() == 4 && std::isdigit((unsigned char)device[3]) && (device.rfind("COM", 0) == 0 || device.rfind("LPT", 0) == 0));
	}

	ProjectExporter::ProjectExporter(std::shared_ptr<Project> project, const ExportOptions& options)
		: m_Project(project), m_Options(options)
	{
	}

	ExportManifest ProjectExporter::BuildManifest() const
	{
		ExportManifest manifest;
		try
		{
			AddAssets(manifest);
			AddEngineResources(manifest);
			AddMono(manifest);
			AddBinaries(manifest);
		}
		catch (const std::exception& e)
		{
			// Ex: no access to a folder
			manifest.AddError(e.what());
		}
		return manifest;
	}

	void ProjectExporter::AddAssets(ExportManifest& manifest) const
	{
		AssetDependencyCollector collector(*m_Project);

		if (CheckStartingScene(manifest) && !collector.AddRoot(m_Project->GetStartingScenePath(), "the project, as starting scene"))
			manifest.AddError(fmt::format("The starting scene is not a registered asset: {}", m_Project->GetConfig().m_StartingScene));

		for (auto& asset : m_Project->GetConfig().m_ExportConfig.m_AlwaysInclude)
		{
			if (!collector.AddRoot(asset.GetPath(), "the export settings"))
				manifest.AddWarning(fmt::format("{} is always included, but is not a registered asset", asset.string()));
		}

		// All of them, a script isn't needed to start the game
		for (auto& script : FindFiles(m_Project->GetPaths().m_ScriptsDir, ".dll"))
		{
			manifest.AddFile({ ExportFileType::Script, script, ProjectPaths::ForGame({}).m_ScriptsDir / script.filename(), "" });
			collector.AddScript(script);
		}

		collector.Collect(manifest);
	}

	bool ProjectExporter::CheckStartingScene(ExportManifest& manifest) const
	{
		const std::string& name = m_Project->GetConfig().m_StartingScene;
		auto relativePath = ("scenes" / std::filesystem::path(name)).lexically_normal();
		if (relativePath.has_root_path() || *relativePath.begin() == "..")
		{
			manifest.AddError(fmt::format("The starting scene has to be relative to the scenes folder, and in the assets folder: {}", name));
			return false;
		}

		std::ifstream file(m_Project->GetStartingScenePath());
		if (!file)
		{
			manifest.AddError(fmt::format("The starting scene doesn't exist: {}", name));
			return false;
		}

		try
		{
			YAML::Node entities = YAML::Load(file)["Scene"];
			for (auto it = entities.begin(); it != entities.end(); it++)
			{
				YAML::Node camera = it->second["CameraComponent"];
				if (camera && camera["IsMain"] && camera["IsMain"].as<bool>())
					return true;
			}
			// A script can also set it
			manifest.AddWarning(fmt::format("The starting scene has no main camera: {}", name));
			return true;
		}
		catch (const YAML::Exception& e)
		{
			manifest.AddError(fmt::format("The starting scene can't be read: {}, {}", name, e.what()));
		}
		return false;
	}

	void ProjectExporter::AddEngineResources(ExportManifest& manifest) const
	{
		auto& source = EnginePaths::Get();
		auto destination = EnginePaths::ForGame({});

		auto shaders = FindFiles(source.m_ShadersDir, ".shader");
		if (shaders.empty())
			manifest.AddError(fmt::format("No shaders found in {}", std::filesystem::absolute(source.m_ShadersDir).u8string()));
		for (auto& shader : shaders)
			AddRequiredFile(manifest, ExportFileType::EngineResource, shader, destination.m_ShadersDir / shader.filename());

		AddRequiredFile(manifest, ExportFileType::EngineResource, source.m_CoreScript, destination.m_CoreScript);
	}

	void ProjectExporter::AddMono(ExportManifest& manifest) const
	{
		auto monoDir = m_Options.m_MonoDir.empty() ? EnginePaths::Get().m_MonoDir : m_Options.m_MonoDir;
		for (auto& assembly : s_MonoAssemblies)
			AddRequiredFile(manifest, ExportFileType::Mono, monoDir / assembly, EnginePaths::ForGame({}).m_MonoDir / assembly);
	}

	void ProjectExporter::AddBinaries(ExportManifest& manifest) const
	{
		auto runtimeDir = EnginePaths::Get().GetRuntimeDir(BuildConfigToString(m_Options.m_BuildConfig));

		const std::string& gameName = m_Project->GetConfig().m_ExportConfig.m_GameName;
		if (IsValidFileName(gameName))
			AddRequiredFile(manifest, ExportFileType::Binary, runtimeDir / "Runtime.exe", std::filesystem::u8path(gameName + ".exe"));
		else
			manifest.AddError(fmt::format("The name of the game can't be used as a file name: \"{}\"", gameName));

		for (auto& library : s_RuntimeLibraries)
			AddRequiredFile(manifest, ExportFileType::Binary, runtimeDir / library, library);

		// TODO: only for Debug, once the other configurations use a release build of yaml-cpp (M6)
		manifest.AddWarning("The game only runs on PCs with Visual Studio, it uses debug DLLs");
	}
}
