#include "stpch.h"
#include "Stimpi/Scripting/GCHandle.h"

#include "mono/metadata/object.h"

namespace Stimpi
{
	static uint32_t s_HandleCount = 0;

	GCHandle::GCHandle(MonoObject* object)
	{
		if (object)
		{
			m_Handle = mono_gchandle_new(object, true);
			s_HandleCount++;
		}
	}

	GCHandle::GCHandle(GCHandle&& other) noexcept
		: m_Handle(std::exchange(other.m_Handle, 0))
	{
	}

	GCHandle& GCHandle::operator=(GCHandle&& other) noexcept
	{
		if (this != &other)
		{
			Reset();
			m_Handle = std::exchange(other.m_Handle, 0);
		}
		return *this;
	}

	void GCHandle::Reset()
	{
		if (m_Handle != 0)
		{
			mono_gchandle_free(m_Handle);
			m_Handle = 0;
			s_HandleCount--;
		}
	}

	uint32_t GCHandle::GetCount()
	{
		return s_HandleCount;
	}
}
