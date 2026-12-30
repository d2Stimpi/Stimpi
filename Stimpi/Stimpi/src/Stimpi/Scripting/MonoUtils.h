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

		// Counted, to find leaks
		static uint32_t NewGCHandle(MonoObject* obj, bool pinned);
		static void FreeGCHandle(uint32_t handle);
		static uint32_t GetGCHandleCount();
	};

	// Keeps a C# object alive, and at the same address, while C++ uses it
	class ScopedGCHandle
	{
	public:
		ScopedGCHandle(void* obj);
		~ScopedGCHandle();
		ScopedGCHandle(const ScopedGCHandle&) = delete;
		ScopedGCHandle& operator=(const ScopedGCHandle&) = delete;
	private:
		uint32_t m_Handle;
	};
}
