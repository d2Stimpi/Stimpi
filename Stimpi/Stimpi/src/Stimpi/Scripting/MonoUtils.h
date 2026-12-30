#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scripting/MonoTypes.h"
#include "Stimpi/Scripting/ScriptObject.h"

#include <filesystem>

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

	class ST_API MonoUtils
	{
	public:
		static void PrintAssemblyTypes(MonoAssembly* assembly);
		static std::string MonoStringToUTF8(MonoString* monoString);
		static uint8_t GetFieldAccessibility(MonoClassField* field);
		static FieldType GetFieldTypeFromMonoType(uint32_t monoType);

		// Loads the assembly into the current domain. Returns nullptr if the file is missing or not a valid assembly
		static MonoAssembly* LoadAssembly(const std::filesystem::path& assemblyPath);
		static MonoClass* FindClass(MonoAssembly* assembly, const std::string& namespaceName, const std::string& className);
		static std::string GetFullName(MonoClass* monoClass);
		static std::vector<MonoClass*> GetDerivedClasses(MonoAssembly* assembly, MonoClass* baseClass);

		// All calls into C# go through here. An exception thrown by the method is logged, and false is returned.
		// instance is null for static methods, outResult is only set on success.
		static bool InvokeChecked(MonoMethod* method, MonoObject* instance, void** params, MonoObject** outResult = nullptr);
		// Creates an object and calls its parameterless constructor. Returns the object even if the constructor threw
		static MonoObject* CreateObject(MonoClass* monoClass);
		// Name includes the namespace and class, for example "Stimpi.InternalCalls::Entity_Remove"
		static void AddInternalCall(const std::string& name, const void* function);

		// Garbage collector, for debugging
		static uint64_t GetGCUsedSize();
		static uint64_t GetGCHeapSize();
		static void ForceGCCollect();
	};
}
