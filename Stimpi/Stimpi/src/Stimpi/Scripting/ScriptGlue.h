#pragma once

#include "Stimpi/Scripting/ScriptDomain.h"

namespace Stimpi
{
	class ScriptGlue
	{
	public:
		// Internal calls, once per process
		static void RegisterFunctions();
		// Component types that C# can use, they are different in each domain
		static void RegisterComponents(MonoImage* coreImage, ComponentTypeMap& componentTypes);
	};
}
