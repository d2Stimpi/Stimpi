#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scripting/MonoTypes.h"

namespace Stimpi
{
	// Keeps a C# object alive, and at the same address, while C++ uses it.
	// Has to be released before the app domain of the object is unloaded: Mono reuses the handle values,
	// so a late release could free the handle of another object.
	class ST_API GCHandle
	{
	public:
		GCHandle() = default;
		explicit GCHandle(MonoObject* object);
		~GCHandle() { Reset(); }

		GCHandle(GCHandle&& other) noexcept;
		GCHandle& operator=(GCHandle&& other) noexcept;
		GCHandle(const GCHandle&) = delete;
		GCHandle& operator=(const GCHandle&) = delete;

		void Reset();

		// Handles in use, to find leaks
		static uint32_t GetCount();

	private:
		uint32_t m_Handle = 0;
	};
}
