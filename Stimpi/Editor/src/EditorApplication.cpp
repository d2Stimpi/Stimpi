#include "Stimpi.h"
#include "Stimpi/Core/EntryPoint.h"

#include "Stimpi/Core/ProjectManager.h"
#include "EditorSettings.h"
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

	WindowConfiguration window;
	window.m_Title = "Stimpi Editor v1.0";
	Window::SetWindowConfiguration(window);

	// Open the last used project, or the default one
	EditorSettings::Load();
	auto lastProject = EditorSettings::GetLastProject();
	bool opened = !lastProject.empty() && ProjectManager::OpenProject(lastProject);
	if (!opened && !ProjectManager::OpenProject("../Sandbox.d2sproj"))
		throw std::runtime_error("Failed to open the project");

	return new EditorApp();
}