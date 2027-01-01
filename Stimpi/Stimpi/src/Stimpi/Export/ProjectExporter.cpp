#include "stpch.h"
#include "Stimpi/Export/ProjectExporter.h"

#include "Stimpi/Log.h"
#include "Stimpi/Core/ProjectSerializer.h"
#include "Stimpi/Core/Window.h"
#include "Stimpi/Export/AssetDependencyCollector.h"

#include <yaml-cpp/yaml.h>

namespace Stimpi
{
	// What Stimpi-ScriptCore and the scripts use of .NET
	static const std::vector<std::string> s_MonoAssemblies = {
		"mscorlib.dll", "System.dll", "System.Core.dll", "System.Xml.dll", "System.Configuration.dll",
		"System.Security.dll", "System.Numerics.dll", "Mono.Security.dll"
	};

	static const std::vector<std::string> s_RuntimeLibraries = { "Stimpi.dll", "SDL2.dll", "yaml-cpp.dll" };
	// The VC++ runtime, which is not a part of Windows. The debug version may not be distributed
	static const std::vector<std::string> s_VCRuntimeLibraries = { "msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll" };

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

	// In UTF-8
	static std::string GetMessage(const std::exception& exception)
	{
		auto systemError = dynamic_cast<const std::system_error*>(&exception);
		if (!systemError)
			return exception.what();

		// Windows uses its code page and language for these
		std::string message;
		try
		{
			message = std::filesystem::path(systemError->code().message()).u8string();
		}
		catch (const std::exception&)
		{
			message = fmt::format("Error {}", systemError->code().value());
		}

		auto fileError = dynamic_cast<const std::filesystem::filesystem_error*>(&exception);
		return fileError && !fileError->path1().empty() ? fmt::format("{}: {}", fileError->path1().u8string(), message) : message;
	}

	std::string ProjectExporter::BuildConfigToString(ExportBuildConfig config)
	{
		switch (config)
		{
		case ExportBuildConfig::Debug:		return "Debug";
		case ExportBuildConfig::Release:	return "Release";
		case ExportBuildConfig::Dist:		return "Dist";
		}
		return "Release";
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
			CheckGameConfig(manifest);
			CheckOutputDir(manifest);
		}
		catch (const std::exception& e)
		{
			// Ex: no access to a folder
			manifest.AddError(GetMessage(e));
		}
		return manifest;
	}

	bool ProjectExporter::Export(const ExportManifest& manifest)
	{
		m_Error.clear();
		try
		{
			if (!manifest.m_Errors.empty())
				throw std::runtime_error(manifest.m_Errors.front());

			WriteGame(manifest);
			ST_CORE_INFO("Exported {} files to {}", manifest.m_Files.size(), m_Options.m_OutputDir.u8string());
			return true;
		}
		catch (const std::exception& e)
		{
			m_Error = GetMessage(e);
			ST_CORE_ERROR("Export failed: {}", m_Error);
			return false;
		}
	}

	void ProjectExporter::CheckOutputDir(ExportManifest& manifest) const
	{
		// It can be chosen after looking at the files
		if (m_Options.m_OutputDir.empty())
			return;

		try
		{
			for (auto& file : OpenOutputDir().GetChangedFiles())
				manifest.m_ChangedFiles.push_back({ file });
		}
		catch (const std::exception& e)
		{
			manifest.AddError(GetMessage(e));
		}
	}

	ExportFolder ProjectExporter::OpenOutputDir() const
	{
		ExportFolder folder(m_Options.m_OutputDir);

		try
		{
			(void)folder.GetDir().string();
		}
		catch (const std::exception&)
		{
			// TODO: many places in the engine use path::string()
			throw std::runtime_error(fmt::format("The game can't start from this folder, because of the characters in its name: {}", folder.GetDir().u8string()));
		}

		// The game would become a part of the project
		auto outputDir = std::filesystem::weakly_canonical(folder.GetDir());
		for (auto& dir : { m_Project->GetAssetsDir(), m_Project->GetResourcesDir() })
		{
			auto relativePath = outputDir.lexically_relative(std::filesystem::weakly_canonical(dir));
			if (!relativePath.empty() && *relativePath.begin() != "..")
				throw std::runtime_error(fmt::format("The output folder can't be in {}", dir.u8string()));
		}
		return folder;
	}

	void ProjectExporter::WriteGame(const ExportManifest& manifest) const
	{
		ExportFolder folder = OpenOutputDir();
		const auto& gameDir = folder.GetDir();

		auto projectFile = ProjectPaths::GetGameProjectFile({});
		auto registryFile = ProjectPaths::ForGame({}).m_RegistryFile;
		std::filesystem::path configFile = "config.ini";

		std::vector<std::filesystem::path> files = { projectFile, registryFile, configFile };
		for (auto& file : manifest.m_Files)
			files.push_back(file.m_Destination);
		// Everything that can be wrong, before the last export is deleted
		CheckSources(manifest, gameDir);
		for (auto& file : manifest.m_ChangedFiles)
		{
			if (file.m_Action == ChangedFileAction::Keep)
				folder.KeepFile(file.m_Path);
			else if (file.m_Action == ChangedFileAction::Replace)
				folder.ReplaceFile(file.m_Path);
		}

		folder.Prepare(files);
		try
		{
			for (auto& file : manifest.m_Files)
			{
				if (folder.IsKept(file.m_Destination))
					continue;

				auto target = folder.AddFile(file.m_Destination);
				std::filesystem::copy_file(file.m_Source, target);
				// A read-only file couldn't be replaced by the next export
				std::filesystem::permissions(target, std::filesystem::perms::owner_write, std::filesystem::perm_options::add);
			}

			if (!folder.IsKept(projectFile) && !ProjectSerializer::SerializeGame(folder.AddFile(projectFile), m_Project->GetConfig()))
				throw std::runtime_error(fmt::format("Failed to write {}", projectFile.u8string()));
			if (!folder.IsKept(registryFile) && !AssetManagerEditor::SerializeAssetRegistry(manifest.m_Registry, folder.AddFile(registryFile)))
				throw std::runtime_error(fmt::format("Failed to write {}", registryFile.u8string()));
			if (!folder.IsKept(configFile) && !CreateGameConfig().Save(folder.AddFile(configFile)))
				throw std::runtime_error(fmt::format("Failed to write {}", configFile.u8string()));
		}
		catch (const std::exception&)
		{
			try
			{
				folder.Finish();
			}
			catch (const std::exception& e)
			{
				// The first error is the one to show. The next export can still clean up
				ST_CORE_ERROR("Failed to list the exported files: {}", GetMessage(e));
			}
			throw;
		}
		folder.Finish();
	}

	void ProjectExporter::CheckSources(const ExportManifest& manifest, const std::filesystem::path& outputDir)
	{
		if (manifest.m_Files.empty() || manifest.m_Registry.empty())
			throw std::runtime_error("There is nothing to export");

		auto canonicalOutputDir = std::filesystem::weakly_canonical(outputDir);
		for (auto& file : manifest.m_Files)
		{
			if (!std::filesystem::is_regular_file(file.m_Source))
				throw std::runtime_error(fmt::format("File not found: {}", file.m_Source.u8string()));

			auto relativePath = std::filesystem::weakly_canonical(file.m_Source).lexically_relative(canonicalOutputDir);
			if (!relativePath.empty() && *relativePath.begin() != "..")
				throw std::runtime_error(fmt::format("The game needs a file that is in the output folder: {}", file.m_Source.u8string()));
		}
	}

	void ProjectExporter::CheckGameConfig(ExportManifest& manifest) const
	{
		// An .ini file has no way to write these
		auto isValid = [](const std::string& text)
		{
			return text.find_first_of("\r\n") == std::string::npos && (text.empty() || (!std::isspace((unsigned char)text.front()) && !std::isspace((unsigned char)text.back())));
		};

		ConfigFile config = CreateGameConfig();
		for (auto& [section, values] : config.GetSections())
		{
			for (auto& [key, value] : values)
			{
				bool isValidKey = !key.empty() && isValid(key) && key.find('=') == std::string::npos && std::string("#;[").find(key.front()) == std::string::npos;
				if (!isValid(section) || !isValidKey || !isValid(value))
					manifest.AddError(fmt::format("This setting can't be written to config.ini: [{}] {}={}", section, key, value));
			}
		}
	}

	ConfigFile ProjectExporter::CreateGameConfig() const
	{
		const ExportConfig& exportConfig = m_Project->GetConfig().m_ExportConfig;
		ConfigFile config = exportConfig.m_GameConfig;

		// All settings are in the file, so a player can find them
		WindowConfiguration window;
		auto setDefault = [&](const std::string& section, const std::string& key, const std::string& value) { config.Set(section, key, config.GetString(section, key, value)); };
		setDefault("Game", "Name", exportConfig.m_GameName);
		setDefault("Window", "Width", std::to_string(window.m_WindowWidth));
		setDefault("Window", "Height", std::to_string(window.m_WindowHeight));
		setDefault("Window", "Fullscreen", window.m_Fullscreen ? "true" : "false");
		setDefault("Window", "VSync", window.m_VSync ? "true" : "false");
		return config;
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

		if (m_Options.m_BuildConfig == ExportBuildConfig::Debug)
		{
			manifest.AddWarning("The game only runs on PCs with Visual Studio, it uses debug DLLs");
			return;
		}

		for (auto& library : s_VCRuntimeLibraries)
			AddRequiredFile(manifest, ExportFileType::Binary, runtimeDir / library, library);
	}
}
