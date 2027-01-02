#include "stpch.h"
#include "RuntimeConfig.h"

#include "Stimpi/Log.h"
#include "Stimpi/Utils/ConfigFile.h"

namespace Stimpi
{
	WindowConfiguration ReadWindowConfiguration(const std::filesystem::path& configFilePath)
	{
		ConfigFile configFile;
		if (!configFile.Load(configFilePath))
			ST_INFO("No {}, using the default settings", configFilePath.u8string());

		WindowConfiguration window;
		window.m_Title = configFile.GetString("Game", "Name", window.m_Title);
		window.m_Fullscreen = configFile.GetBool("Window", "Fullscreen", window.m_Fullscreen);
		window.m_VSync = configFile.GetBool("Window", "VSync", window.m_VSync);

		int width = configFile.GetInt("Window", "Width", window.m_WindowWidth);
		int height = configFile.GetInt("Window", "Height", window.m_WindowHeight);
		if (width > 0 && height > 0)
		{
			window.m_WindowWidth = width;
			window.m_WindowHeight = height;
		}
		else
		{
			ST_WARN("Invalid window size {}x{}, using the default", width, height);
		}

		return window;
	}
}
