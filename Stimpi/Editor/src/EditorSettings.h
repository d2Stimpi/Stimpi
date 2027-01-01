#pragma once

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

	private:
		static ConfigFile s_ConfigFile;
	};
}
