#include "stpch.h"
#include "Stimpi/Export/PathKey.h"

#ifdef _WIN32
	#ifndef NOMINMAX
		#define NOMINMAX
	#endif
	#include <Windows.h>
#endif

namespace Stimpi
{
	std::string GetPathKey(const std::filesystem::path& path)
	{
		auto key = path.lexically_normal().native();
#ifdef _WIN32
		CharLowerBuffW(key.data(), (DWORD)key.size());
#endif
		return std::filesystem::path(key).generic_u8string();
	}
}
