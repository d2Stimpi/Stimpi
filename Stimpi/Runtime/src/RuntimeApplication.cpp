#include "stpch.h"
#include "RuntimeApplication.h"
#include "RuntimeLayer.h"

#include "Stimpi/Core/ProjectManager.h"

#include <stdexcept>

namespace Stimpi
{
	Application* CreateApplication()
	{
		//SET_EDITOR_RUNTIME_MODE

		// Load project data
		if (!Stimpi::ProjectManager::OpenProject("../Sandbox.d2sproj"))
			throw std::runtime_error("Failed to open the project");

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