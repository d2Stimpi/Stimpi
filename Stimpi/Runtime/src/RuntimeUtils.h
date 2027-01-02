#pragma once

#include <filesystem>

namespace Stimpi
{
	// The folder of the exe. The working directory can be any other folder, ex: when started from a shortcut.
	// Throws std::runtime_error if it can't be found
	std::filesystem::path GetGameDir();
}
