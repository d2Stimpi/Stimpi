#include "stpch.h"
#include "Stimpi/Scripting/ScriptGlue.h"

#include "Stimpi/Scripting/Glue/Glue.h"

namespace Stimpi
{
	void ScriptGlue::RegisterFucntions()
	{
		RegisterEntityGlue();
		RegisterRenderingGlue();
		RegisterPhysicsGlue();
		RegisterInputGlue();
		RegisterContainersGlue();
	}
}
