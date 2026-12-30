#include "stpch.h"
#include "Stimpi/Core/Volumes/Shapes.h"

namespace Stimpi
{
	bool AABB::Overlaps(const AABB& other) const
	{
		return m_Min.x <= other.m_Max.x && m_Max.x >= other.m_Min.x &&
			m_Min.y <= other.m_Max.y && m_Max.y >= other.m_Min.y;
	}
}