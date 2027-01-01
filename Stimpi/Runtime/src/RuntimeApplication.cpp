#include "stpch.h"
#include "RuntimeApplication.h"
#include "RuntimeLayer.h"

#include "Stimpi/Core/CommandLine.h"
#include "Stimpi/Core/ProjectManager.h"
#include "Stimpi/Utils/ConfigFile.h"

#include <SDL.h>

#include <stdexcept>

namespace Stimpi
{
	// The folder of the exe. The working directory can be any other folder, ex: when started from a shortcut
	static std::filesystem::path GetGameDir()
	{
#ifndef ST_DIST
		// For debugging, because the exe is not in the game's folder then
		std::string gameDir = CommandLine::GetValue("game-dir");
		if (!gameDir.empty())
			return std::filesystem::absolute(std::filesystem::u8path(gameDir)).lexically_normal();	// SDL passes the arguments as UTF-8
#endif

		char* basePath = SDL_GetBasePath();
		if (!basePath)
			throw std::runtime_error("Failed to find the folder of the game");

		auto path = std::filesystem::u8path(basePath);
		SDL_free(basePath);
		return path;
	}

	static void ReadWindowConfiguration(const std::filesystem::path& configFilePath)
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

		Window::SetWindowConfiguration(window);
	}

	Application* CreateApplication()
	{
		auto gameDir = GetGameDir();
		ReadWindowConfiguration(gameDir / "config.ini");

		if (!ProjectManager::OpenGame(gameDir))
			throw std::runtime_error("No game found. Export one in the Editor, Project > Export");

		return new RuntimeApplication();
	}

	RuntimeApplication::RuntimeApplication()
	{
		PushOverlay(new RuntimeLayer());
	}

	RuntimeApplication::~RuntimeApplication()
	{

	}

}
