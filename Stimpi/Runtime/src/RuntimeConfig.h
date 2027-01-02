#pragma once

#include "Stimpi/Core/Window.h"

#include <filesystem>

namespace Stimpi
{
	// Reads the window settings from the config.ini of the game. A missing or invalid one has its default value
	WindowConfiguration ReadWindowConfiguration(const std::filesystem::path& configFilePath);
}
