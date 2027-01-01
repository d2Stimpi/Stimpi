#pragma once

#include "Stimpi/Core/Core.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace Stimpi
{
	// Reads all string literals of a .NET assembly, without Mono. Returns nullopt if the file isn't one
	ST_API std::optional<std::vector<std::u16string>> ReadScriptStrings(const std::filesystem::path& assemblyPath);
}
