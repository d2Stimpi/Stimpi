#include "stpch.h"
#include "EditorSettings.h"

namespace Stimpi
{
	static constexpr const char* s_FileName = "editor.ini";

	ConfigFile EditorSettings::s_ConfigFile;

	static std::string GetProjectSection(const Project& project)
	{
		return "Project " + project.GetFilePath().u8string();
	}

	void EditorSettings::Load()
	{
		s_ConfigFile.Load(s_FileName);	// There is none on the first start
	}

	std::filesystem::path EditorSettings::GetLastProject()
	{
		return std::filesystem::u8path(s_ConfigFile.GetString("Editor", "LastProject", ""));
	}

	bool EditorSettings::SetLastProject(const std::filesystem::path& projectFilePath)
	{
		s_ConfigFile.Set("Editor", "LastProject", std::filesystem::absolute(projectFilePath).lexically_normal().u8string());
		return s_ConfigFile.Save(s_FileName);
	}

	std::string EditorSettings::GetProjectValue(const Project& project, const std::string& key, const std::string& defaultValue)
	{
		return s_ConfigFile.GetString(GetProjectSection(project), key, defaultValue);
	}

	bool EditorSettings::SetProjectValue(const Project& project, const std::string& key, const std::string& value)
	{
		s_ConfigFile.Set(GetProjectSection(project), key, value);
		return s_ConfigFile.Save(s_FileName);
	}
}
