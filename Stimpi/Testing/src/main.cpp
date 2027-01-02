#include <gtest/gtest.h>

#include "Stimpi/Log.h"

#include "Stimpi/Graphics/OpenGL.h"
#include "Stimpi/Core/WindowManager.h"
#include "Stimpi/Core/ProjectManager.h"
#include "Stimpi/Scene/SceneManager.h"
#include "Stimpi/Scripting/ScriptRuntime.h"

#include "Scripting/CSharpTests.h"

#include <stdexcept>

std::unique_ptr<Stimpi::Window> g_Window;
Stimpi::GLContext g_Context;

int main(int argc, char** argv)
{
	Stimpi::Log::Init();
	Stimpi::Log::Disable();

	// Create "dummy" window and initialize SDL and OpenGL
	g_Window.reset(Stimpi::Window::CreateAppWindow());
	g_Context.CreateContext(g_Window.get());

	if (!Stimpi::ProjectManager::OpenProject("../Sandbox.d2sproj"))
		throw std::runtime_error("Failed to open the project");

	// Scripts are only reloaded in the Editor, which is tested too
	Stimpi::Runtime::SetRuntimeMode(Stimpi::RuntimeMode::EDITOR);
	auto scriptRuntime = std::make_unique<Stimpi::ScriptRuntime>();
	Stimpi::Runtime::SetRuntimeMode(Stimpi::RuntimeMode::APPLICATION);

	testing::InitGoogleTest(&argc, argv);
	StimpiTest::RegisterCSharpTests();

	int result = RUN_ALL_TESTS();

	Stimpi::SceneManager::Instance()->CloseScene();
	scriptRuntime.reset();

	return result;
}