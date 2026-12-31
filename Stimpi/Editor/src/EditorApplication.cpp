#include "Stimpi.h"
#include "Stimpi/Core/EntryPoint.h"

#include "Stimpi/Core/ProjectManager.h"
#include "Gui/EditorLayer.h"

#include <stdexcept>

class EditorApp : public Stimpi::Application
{
public:
	EditorApp()
	{
		PushOverlay(new Stimpi::EditorLayer(m_Window.get(), &m_Context.GetContext()));
	}

	~EditorApp()
	{
		ST_INFO("~EditorApp()");
	}

private:
};

Stimpi::Application* Stimpi::CreateApplication()
{
	SET_EDITOR_RUNTIME_MODE

	// Load project data
	if (!Stimpi::ProjectManager::OpenProject("../Sandbox.d2sproj"))
		throw std::runtime_error("Failed to open the project");

	return new EditorApp();
}