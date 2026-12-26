#pragma once

#include <string>
#include <string_view>
#include <typeinfo>

#ifndef _MSC_VER
	#include <cstdlib>
	#include <cxxabi.h>
#endif

namespace Stimpi
{
	/**
	 * Type name without its namespace, for example "QuadComponent" for Stimpi::QuadComponent.
	 * typeid(T).name() is readable on MSVC, but Clang and GCC return an encoded name that has to be demangled first.
	 */
	template <typename T>
	std::string_view GetShortTypeName()
	{
		static const std::string s_Name = []()
		{
#ifdef _MSC_VER
			std::string name = typeid(T).name();
#else
			int status = 0;
			char* demangled = abi::__cxa_demangle(typeid(T).name(), nullptr, nullptr, &status);
			std::string name = status == 0 ? demangled : typeid(T).name();
			std::free(demangled);
#endif
			return name.substr(name.find_last_of(": ") + 1);
		}();
		return s_Name;
	}
}
