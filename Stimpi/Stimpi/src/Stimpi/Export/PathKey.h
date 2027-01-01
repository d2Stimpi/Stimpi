#pragma once

#include <filesystem>
#include <string>

namespace Stimpi
{
	// The same for all ways to write a path that Windows treats as equal: it ignores the case and the kind of separators
	std::string GetPathKey(const std::filesystem::path& path);
}
