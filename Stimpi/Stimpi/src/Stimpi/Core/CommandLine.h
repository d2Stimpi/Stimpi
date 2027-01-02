#pragma once

#include "Stimpi/Core/Core.h"

#include <string>

namespace Stimpi
{
	// Arguments the application was started with, set by main in EntryPoint.h
	class ST_API CommandLine
	{
	public:
		static void Set(int argc, char** argv);
		// The value of --name=value, or an empty string
		static std::string GetValue(const std::string& name);
	};
}
