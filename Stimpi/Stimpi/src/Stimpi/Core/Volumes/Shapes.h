#pragma once

#include <glm/glm.hpp>

namespace Stimpi
{
	/* Types */

	// Axis aligned bounding box
	struct AABB
	{
		glm::vec2 m_Min;
		glm::vec2 m_Max;

		bool Overlaps(const AABB& other) const;
	};

	/* Utility methods */

	// Box around the rotated shape, rotation is in radians
	static AABB GetShapeBounds(const glm::vec2& center, const glm::vec2& size, float rotation)
	{
		const float c = std::abs(std::cos(rotation));
		const float s = std::abs(std::sin(rotation));
		const glm::vec2 halfSize = glm::abs(size) * 0.5f;
		const glm::vec2 extents = { halfSize.x * c + halfSize.y * s, halfSize.x * s + halfSize.y * c };
		return { center - extents, center + extents };
	}
}