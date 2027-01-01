#include "stpch.h"
#include "Stimpi/Core/CommandLine.h"

namespace Stimpi
{
	static std::vector<std::string> s_Arguments;

	void CommandLine::Set(int argc, char** argv)
	{
		s_Arguments.assign(argv, argv + argc);
	}

	std::string CommandLine::GetValue(const std::string& name)
	{
		std::string prefix = "--" + name + "=";
		for (auto& argument : s_Arguments)
		{
			if (argument.rfind(prefix, 0) == 0)
				return argument.substr(prefix.size());
		}
		return {};
	}
}
