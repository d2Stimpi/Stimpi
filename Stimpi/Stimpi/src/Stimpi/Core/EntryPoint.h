#include "stpch.h"
#pragma once

#ifndef STIMPI_BUILD_DLL

#ifndef ENTRY_DEF
#define ENTRY_DEF

#include "Stimpi/Core/CommandLine.h"

extern Stimpi::Application* Stimpi::CreateApplication();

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
		// Ex: no project. The console closes together with the application, so the log alone isn't enough
		ST_CORE_CRITICAL("Failed to start: {}", e.what());
		SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Failed to start", e.what(), nullptr);
		return 1;
	}
	{
		ST_PROFILE_SCOPE("Test");
	}
	
	ST_PROFILE_END_SESSION();

	ST_PROFILE_BEGIN_SESSION("Run Application", "run_app.json");
	app->Run();
	ST_PROFILE_END_SESSION();

	ST_PROFILE_BEGIN_SESSION("End Application", "end_app.json");
	delete app;
	ST_PROFILE_END_SESSION();
	return 0;
}

#endif

#endif