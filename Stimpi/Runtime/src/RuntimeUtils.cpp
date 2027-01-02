#include "stpch.h"
#include "RuntimeUtils.h"

#include "Stimpi/Core/CommandLine.h"

#include <SDL.h>

#include <stdexcept>

namespace Stimpi
{
	std::filesystem::path GetGameDir()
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
}
