#include "stpch.h"
#include "Stimpi/Scripting/MonoUtils.h"

#include "Stimpi/Log.h"

#include "mono/metadata/assembly.h"
#include "mono/metadata/attrdefs.h"
#include "mono/metadata/class.h"
#include "mono/metadata/image.h"
#include "mono/metadata/metadata.h"
#include "mono/metadata/object.h"
#include "mono/utils/mono-error.h"
#include "mono/utils/mono-publib.h"

namespace Stimpi
{
	static uint32_t s_GCHandleCount = 0;

	uint32_t MonoUtils::NewGCHandle(MonoObject* obj, bool pinned)
	{
		s_GCHandleCount++;
		return mono_gchandle_new(obj, pinned);
	}

	void MonoUtils::FreeGCHandle(uint32_t handle)
	{
		s_GCHandleCount--;
		mono_gchandle_free(handle);
	}

	uint32_t MonoUtils::GetGCHandleCount()
	{
		return s_GCHandleCount;
	}

	ScopedGCHandle::ScopedGCHandle(void* obj) 
		: m_Handle(mono_gchandle_new((MonoObject*)obj, true))
	{}

	ScopedGCHandle::~ScopedGCHandle()
	{ 
		mono_gchandle_free(m_Handle);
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
}
