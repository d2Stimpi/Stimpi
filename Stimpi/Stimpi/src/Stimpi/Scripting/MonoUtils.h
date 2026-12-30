#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scripting/MonoTypes.h"
#include "Stimpi/Scripting/ScriptObject.h"

// Set to true to log loaded types, fields and methods
#define SCRIPTENGINE_DBG	(false)

namespace Stimpi
{
	enum class Accessibility : uint8_t
	{
		NONE = 0,
		PRIVATE = (1 << 0),
		INTERNAL = (1 << 1),
		PROTECTED = (1 << 2),
		PUBLIC = (1 << 3)
	};

	class MonoUtils
	{
	public:
		static void PrintAssemblyTypes(MonoAssembly* assembly);
		static std::string MonoStringToUTF8(MonoString* monoString);
		static uint8_t GetFieldAccessibility(MonoClassField* field);
		static FieldType GetFieldTypeFromMonoType(uint32_t monoType);

		// All calls into C# go through here. An exception thrown by the method is logged, and false is returned.
		// instance is null for static methods, outResult is only set on success.
		static bool InvokeChecked(MonoMethod* method, MonoObject* instance, void** params, MonoObject** outResult = nullptr);
		// Creates an object and calls its parameterless constructor. Returns the object even if the constructor threw
		static MonoObject* CreateObject(MonoClass* monoClass);
	};
}
