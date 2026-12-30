#include "stpch.h"
#include "Stimpi/Scene/Camera.h"

#include <limits>

namespace Stimpi
{
	Camera::Camera()
		: Camera(0.0f, 1280.0f, 0.0f, 720.0f)
	{

	}

	Camera::Camera(float left, float right, float bottom, float top)
	{
		m_Camera = std::make_shared<OrthoCamera>(left, right, bottom, top);
		SetAspectRation(right, top);
		
		m_ViewportWidth = right;
		m_ViewportHeight = top;
	}

	Camera::~Camera()
	{

	}

	AABB Camera::GetBounds()
	{
		const glm::mat4 clipToWorld = glm::inverse(GetViewProjectionMatrix());
		const glm::vec2 corners[] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };

		AABB bounds = { glm::vec2(std::numeric_limits<float>::max()), glm::vec2(std::numeric_limits<float>::lowest()) };
		for (auto& corner : corners)
		{
			const glm::vec2 world = glm::vec2(clipToWorld * glm::vec4(corner, 0.0f, 1.0f));
			bounds.m_Min = glm::min(bounds.m_Min, world);
			bounds.m_Max = glm::max(bounds.m_Max, world);
		}

		return bounds;
	}
}