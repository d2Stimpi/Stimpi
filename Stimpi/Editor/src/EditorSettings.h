#pragma once

#include "Stimpi/Core/Project.h"
#include "Stimpi/Utils/ConfigFile.h"

#include <filesystem>

namespace Stimpi
{
	// Settings of the Editor on this PC. They are saved in editor.ini in the working directory, which is not committed to git
	class EditorSettings
	{
	public:
		static void Load();

		// Empty if there is none
		static std::filesystem::path GetLastProject();
		static bool SetLastProject(const std::filesystem::path& projectFilePath);

		// Settings of one project that depend on this PC
		static std::string GetProjectValue(const Project& project, const std::string& key, const std::string& defaultValue);
		static bool SetProjectValue(const Project& project, const std::string& key, const std::string& value);

	private:
		static ConfigFile s_ConfigFile;
	};
}
