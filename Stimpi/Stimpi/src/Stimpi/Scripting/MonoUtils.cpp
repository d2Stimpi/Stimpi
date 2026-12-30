#include "stpch.h"
#include "Stimpi/Scripting/MonoUtils.h"

#include "Stimpi/Log.h"
#include "Stimpi/Scripting/GCHandle.h"
#include "Stimpi/Utils/SystemUtils.h"

#include "mono/metadata/appdomain.h"
#include "mono/metadata/assembly.h"
#include "mono/metadata/loader.h"
#include "mono/metadata/attrdefs.h"
#include "mono/metadata/class.h"
#include "mono/metadata/image.h"
#include "mono/metadata/metadata.h"
#include "mono/metadata/mono-gc.h"
#include "mono/metadata/object.h"
#include "mono/utils/mono-error.h"
#include "mono/utils/mono-publib.h"

namespace Stimpi
{
	static void LogException(MonoObject* exception)
	{
		GCHandle handle(exception);	// ToString allocates

		MonoObject* toStringException = nullptr;
		MonoString* text = mono_object_to_string(exception, &toStringException);
		if (toStringException || text == nullptr)
			ST_CORE_ERROR("[Script] Unhandled exception: {}", mono_class_get_name(mono_object_get_class(exception)));
		else
			ST_CORE_ERROR("[Script] Unhandled exception: {}", MonoUtils::MonoStringToUTF8(text));
	}

	bool MonoUtils::InvokeChecked(MonoMethod* method, MonoObject* instance, void** params, MonoObject** outResult)
	{
#if ST_SCRIPT_HOT_RELOAD
		ST_CORE_ASSERT_MSG(instance && mono_object_get_domain(instance) != mono_domain_get(), "C# object used without a ScriptScope of its scene");
#endif

		MonoObject* exception = nullptr;
		MonoObject* result = mono_runtime_invoke(method, instance, params, &exception);
		if (exception)
		{
			LogException(exception);
			return false;
		}

		if (outResult)
			*outResult = result;
		return true;
	}

	MonoObject* MonoUtils::CreateObject(MonoClass* monoClass)
	{
		MonoObject* object = mono_object_new(mono_domain_get(), monoClass);
		if (object == nullptr)
		{
			ST_CORE_ERROR("[Script] Failed to create an object of class {}", mono_class_get_name(monoClass));
			return nullptr;
		}

		// Not mono_runtime_object_init, it aborts the process if the constructor throws
		GCHandle handle(object);
		if (MonoMethod* constructor = mono_class_get_method_from_name(monoClass, ".ctor", 0))
			InvokeChecked(constructor, object, nullptr);

		return object;
	}

	void MonoUtils::PrintAssemblyTypes(MonoAssembly* assembly)
	{
		MonoImage* image = mono_assembly_get_image(assembly);
		const MonoTableInfo* typeDefinitionsTable = mono_image_get_table_info(image, MONO_TABLE_TYPEDEF);
		int32_t numTypes = mono_table_info_get_rows(typeDefinitionsTable);

		if (SCRIPTENGINE_DBG) ST_CORE_INFO("=== PrintAssemblyTypes ===");
		for (int32_t i = 0; i < numTypes; i++)
		{
			uint32_t cols[MONO_TYPEDEF_SIZE];
			mono_metadata_decode_row(typeDefinitionsTable, i, cols, MONO_TYPEDEF_SIZE);

			const char* nameSpace = mono_metadata_string_heap(image, cols[MONO_TYPEDEF_NAMESPACE]);
			const char* name = mono_metadata_string_heap(image, cols[MONO_TYPEDEF_NAME]);

			if (SCRIPTENGINE_DBG) ST_CORE_INFO("{0}.{1}", nameSpace, name);
		}
		if (SCRIPTENGINE_DBG) ST_CORE_INFO("==========================");
	}

	static bool CheckMonoError(MonoError& error)
	{
		bool hasError = !mono_error_ok(&error);
		if (hasError)
		{
			unsigned short errorCode = mono_error_get_error_code(&error);
			const char* errorMessage = mono_error_get_message(&error);
			ST_CORE_ERROR("Mono Error: {} - {}", errorCode, errorMessage);
			mono_error_cleanup(&error);
		}
		return hasError;
	}

	std::string MonoUtils::MonoStringToUTF8(MonoString* monoString)
	{
		if (monoString == nullptr || mono_string_length(monoString) == 0)
			return "";

		MonoError error;
		char* utf8 = mono_string_to_utf8_checked(monoString, &error);
		if (CheckMonoError(error))
			return "";

		std::string result(utf8);
		mono_free(utf8);

		return result;
	}

	uint8_t MonoUtils::GetFieldAccessibility(MonoClassField* field)
	{
		uint8_t accessibility = (uint8_t)Accessibility::NONE;
		uint32_t accessFlag = mono_field_get_flags(field) & MONO_FIELD_ATTR_FIELD_ACCESS_MASK;

		switch (accessFlag)
		{
			case MONO_FIELD_ATTR_PRIVATE:
			{
				accessibility = (uint8_t)Accessibility::PRIVATE;
				break;
			}
			case MONO_FIELD_ATTR_FAM_AND_ASSEM:
			{
				accessibility |= (uint8_t)Accessibility::PROTECTED;
				accessibility |= (uint8_t)Accessibility::INTERNAL;
				break;
			}
			case MONO_FIELD_ATTR_ASSEMBLY:
			{
				accessibility = (uint8_t)Accessibility::INTERNAL;
				break;
			}
			case MONO_FIELD_ATTR_FAMILY:
			{
				accessibility = (uint8_t)Accessibility::PROTECTED;
				break;
			}
			case MONO_FIELD_ATTR_FAM_OR_ASSEM:
			{
				accessibility |= (uint8_t)Accessibility::PRIVATE;
				accessibility |= (uint8_t)Accessibility::PROTECTED;
				break;
			}
			case MONO_FIELD_ATTR_PUBLIC:
			{
				accessibility = (uint8_t)Accessibility::PUBLIC;
				break;
			}
		}

		return accessibility;
	}

	/**
	 * Mono types  -> Cpp types
	 *
	 * MONO_TYPE_I
	 * MONO_TYPE_U		-> pointer ?
	 *
	 * MONO_TYPE_BOOLEAN
	 * MONO_TYPE_CHAR
	 * MONO_TYPE_I1		-> int8_t
	 * MONO_TYPE_U1		-> uint8_t
	 *
	 * MONO_TYPE_I2		-> int16_t
	 * MONO_TYPE_U2		-> uint16_t
	 *
	 * MONO_TYPE_I4		-> int32_t
	 * MONO_TYPE_U4		-> uint32_t
	 *
	 * MONO_TYPE_STRING	-> mono string
	 *
	 * MONO_TYPE_CLASS
	 * MONO_TYPE_OBJECT
	 *
	 * MONO_TYPE_PTR
	 * MONO_TYPE_FNPTR
	 * MONO_TYPE_ARRAY
	 * MONO_TYPE_SZARRAY
	 *
	 * MONO_TYPE_I8		-> int64_t
	 * MONO_TYPE_U8		-> uint64_t
	 * MONO_TYPE_R4		-> float
	 * MONO_TYPE_R8		-> double
	 */

	FieldType MonoUtils::GetFieldTypeFromMonoType(uint32_t monoType)
	{
		switch (monoType)
		{
		case MONO_TYPE_R4:			return FieldType::FIELD_TYPE_FLOAT;
		case MONO_TYPE_U4:			return FieldType::FIELD_TYPE_UINT;
		case MONO_TYPE_I4:			return FieldType::FIELD_TYPE_INT;
		case MONO_TYPE_CLASS:		return FieldType::FIELD_TYPE_CLASS;
		case MONO_TYPE_VALUETYPE:	return FieldType::FIELD_TYPE_STRUCT;
		}

		return FieldType::UNKNOWN;
	}

	MonoAssembly* MonoUtils::LoadAssembly(const std::filesystem::path& assemblyPath)
	{
#ifdef ST_PLATFORM_WEB
		// The script DLLs are part of the .NET app (see StimpiWeb.csproj). Loading them from bytes would create
		// a second copy of their types, and aborts the runtime in AOT builds
		std::string assemblyName = assemblyPath.stem().string();
		MonoImageOpenStatus loadStatus = MONO_IMAGE_OK;
		MonoAssemblyName* monoName = mono_assembly_name_new(assemblyName.c_str());
		MonoAssembly* loadedAssembly = mono_assembly_load(monoName, nullptr, &loadStatus);
		mono_assembly_name_free(monoName);

		if (loadedAssembly == nullptr)
			ST_CORE_ERROR("Failed to load script assembly {}, is it referenced in StimpiWeb.csproj?", assemblyName);

		return loadedAssembly;
#else
		uint32_t fileSize = 0;
		std::unique_ptr<char[]> fileData(FileSystem::ReadBytes(assemblyPath.string(), &fileSize));
		if (fileData == nullptr)
			return nullptr;

		// NOTE: We can't use this image for anything other than loading the assembly because this image doesn't have a reference to the assembly
		MonoImageOpenStatus status;
		MonoImage* image = mono_image_open_from_data_full(fileData.get(), fileSize, 1, &status, 0);

		if (image == nullptr || status != MONO_IMAGE_OK)
		{
			const char* errorMessage = mono_image_strerror(status);
			ST_CORE_ERROR("Failed to load script assembly {}: {}", assemblyPath.string(), errorMessage);
			return nullptr;
		}

		MonoAssembly* assembly = mono_assembly_load_from_full(image, assemblyPath.string().c_str(), &status, 0);
		mono_image_close(image);

		return assembly;
#endif
	}

	MonoClass* MonoUtils::FindClass(MonoAssembly* assembly, const std::string& namespaceName, const std::string& className)
	{
		return mono_class_from_name(mono_assembly_get_image(assembly), namespaceName.c_str(), className.c_str());
	}

	std::string MonoUtils::GetFullName(MonoClass* monoClass)
	{
		std::string namespaceName = mono_class_get_namespace(monoClass);
		std::string className = mono_class_get_name(monoClass);
		return namespaceName.empty() ? className : namespaceName + "." + className;
	}

	std::vector<MonoClass*> MonoUtils::GetDerivedClasses(MonoAssembly* assembly, MonoClass* baseClass)
	{
		std::vector<MonoClass*> classes;

		MonoImage* image = mono_assembly_get_image(assembly);
		const MonoTableInfo* typeDefinitionsTable = mono_image_get_table_info(image, MONO_TABLE_TYPEDEF);
		int32_t numTypes = mono_table_info_get_rows(typeDefinitionsTable);
		for (int32_t i = 0; i < numTypes; i++)
		{
			uint32_t cols[MONO_TYPEDEF_SIZE];
			mono_metadata_decode_row(typeDefinitionsTable, i, cols, MONO_TYPEDEF_SIZE);

			const char* nameSpace = mono_metadata_string_heap(image, cols[MONO_TYPEDEF_NAMESPACE]);
			const char* name = mono_metadata_string_heap(image, cols[MONO_TYPEDEF_NAME]);

			// Nested classes are not found by name, they can't be used as scripts
			MonoClass* monoClass = mono_class_from_name(image, nameSpace, name);
			if (monoClass && monoClass != baseClass && mono_class_is_subclass_of(monoClass, baseClass, false))
				classes.push_back(monoClass);
		}

		return classes;
	}

	void MonoUtils::AddInternalCall(const std::string& name, const void* function)
	{
		mono_add_internal_call(name.c_str(), function);
	}

	uint64_t MonoUtils::GetGCUsedSize()
	{
		return mono_gc_get_used_size();
	}

	uint64_t MonoUtils::GetGCHeapSize()
	{
		return mono_gc_get_heap_size();
	}

	void MonoUtils::ForceGCCollect()
	{
		mono_gc_collect(mono_gc_max_generation());
	}
}
