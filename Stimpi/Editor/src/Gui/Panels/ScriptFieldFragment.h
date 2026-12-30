#pragma once

#include "Stimpi/Scripting/ScriptInstance.h"

namespace Stimpi
{
	class ScriptFieldFragment
	{
	public:
		static void RegisterScriptFieldFunctions();

		static bool IsFieldTypeSupported(ScriptObject* ownerObj, ScriptField* field);
		static void ScriptFieldInput(ScriptObject* ownerObj, ScriptField* field);

	private:
		static std::string CallFragmentFunction(ScriptObject* ownerObj, ScriptField* field);
		static void HandlePayloadType(ScriptObject* ownerObj, ScriptField* field);
	};
}