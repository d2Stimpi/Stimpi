#include "stpch.h"
#include "RuntimeApplication.h"
#include "RuntimeConfig.h"
#include "RuntimeLayer.h"
#include "RuntimeUtils.h"

#include "Stimpi/Core/ProjectManager.h"
#include "Stimpi/Core/Window.h"

#include <stdexcept>

namespace Stimpi
{
	Application* CreateApplication()
	{
		auto gameDir = GetGameDir();
		Window::SetWindowConfiguration(ReadWindowConfiguration(gameDir / "config.ini"));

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
