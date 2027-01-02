#include "stpch.h"
#pragma once

#ifndef STIMPI_BUILD_DLL

#ifndef ENTRY_DEF
#define ENTRY_DEF

#include "Stimpi/Core/CommandLine.h"

extern Stimpi::Application* Stimpi::CreateApplication();

// Ex: no project. There is no console in a game, and in the Editor it closes together with the application, so the log alone isn't enough
static int ShowFatalError(const char* title, const std::exception& e)
{
	ST_CORE_CRITICAL("{}: {}", title, e.what());
	SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, e.what(), nullptr);
	return 1;
}

int main(int argc, char** argv)
{
	Stimpi::Log::Init();
	Stimpi::CommandLine::Set(argc, argv);
	ST_PROFILE_BEGIN_SESSION("Create Application", "create_app.json");
	Stimpi::Application* app = nullptr;
	try
	{
		app = Stimpi::CreateApplication();
	}
	catch (const std::exception& e)
	{
		return ShowFatalError("Failed to start", e);
	}
	{
		ST_PROFILE_SCOPE("Test");
	}
	
	ST_PROFILE_END_SESSION();

	ST_PROFILE_BEGIN_SESSION("Run Application", "run_app.json");
#ifdef NDEBUG
	try
	{
		app->Run();
	}
	catch (const std::exception& e)
	{
		return ShowFatalError("Stopped because of an error", e);
	}
#else
	app->Run();	// Not caught, so the debugger stops where the exception is thrown
#endif
	ST_PROFILE_END_SESSION();

	ST_PROFILE_BEGIN_SESSION("End Application", "end_app.json");
	delete app;
	ST_PROFILE_END_SESSION();
	return 0;
}

#endif

#endif