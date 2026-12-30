#pragma once

#include <gtest/gtest.h>

#include "Stimpi/Scene/Entity.h"
#include "Stimpi/Core/Containers/SpacialHashGrid.h"

using namespace Stimpi;

namespace StimpiTest
{
	class SpacialHashGridTest : public testing::Test
	{
	public:
		void SetUp() override;
		void TearDown() override;

		Entity CreateQuad(const glm::vec2& position, const glm::vec2& size, float rotation = 0.0f);
		Entity CreateCircle(const glm::vec2& position, const glm::vec2& size);

		// Checks the exact set of entities found, order is not important
		void ExpectNearby(const std::vector<Entity>& expected, const glm::vec2& location);
		void ExpectNearby(const std::vector<Entity>& expected, const glm::vec2& location, const glm::vec2& bounds);

	protected:
		std::unique_ptr<Scene> m_Scene;
		// 10x10 cells over 100x100 area, each cell is 10x10
		SpacialHashGrid m_Grid{ { 10.0f, 10.0f }, { 100.0f, 100.0f } };
	};
}
