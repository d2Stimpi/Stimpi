#include "stpch.h"
#include "Stimpi/Scripting/ScriptGlue.h"

#include "Stimpi/Scripting/Glue/Glue.h"

namespace Stimpi
{
	void ScriptGlue::RegisterFunctions()
	{
		RegisterEntityGlue();
		RegisterRenderingGlue();
		RegisterPhysicsGlue();
		RegisterInputGlue();
		RegisterContainersGlue();
	}
}
