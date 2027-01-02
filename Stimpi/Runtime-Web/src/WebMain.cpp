// Entry point of the web build, called from Program.cs once .NET has started Mono.
// Does the job of Core/EntryPoint.h, but the application must outlive this function: the browser keeps calling its main loop.
#include <emscripten.h>
#include <filesystem>

#include "Stimpi.h"

extern "C" EMSCRIPTEN_KEEPALIVE int stimpi_web_start()
{
	Stimpi::Log::Init();

	// C++ exceptions must not reach the C# caller
	try
	{
		// The game is in the root of the virtual file system, which is also what SDL_GetBasePath returns
		auto* app = Stimpi::CreateApplication();	// Runtime/src/RuntimeApplication.cpp
		app->Run();
	}
	catch (const std::exception& e)
	{
		ST_CORE_CRITICAL("Engine failed to start: {}", e.what());
		return 1;
	}

	return 0;
}
