#include "SceneTest/SpacialHashGridTest.h"

#include "SceneTest/SceneTestUtils.h"
#include "Stimpi/Scene/Component.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <limits>
#include <random>

namespace StimpiTest
{
	// Sorted, but duplicates are kept so they fail the comparison
	static std::vector<uint32_t> ToSortedIDs(const std::vector<Entity>& entities)
	{
		std::vector<uint32_t> ids;
		for (const auto& entity : entities)
			ids.push_back((uint32_t)entity.GetHandle());

		std::sort(ids.begin(), ids.end());
		return ids;
	}

	void SpacialHashGridTest::SetUp()
	{
		m_Scene = std::make_unique<Scene>();
		EntityFactory::SetContext(m_Scene.get());
	}

	void SpacialHashGridTest::TearDown()
	{
		EntityFactory::SetContext(nullptr);
		m_Scene.reset();
	}

	Entity SpacialHashGridTest::CreateQuad(const glm::vec2& position, const glm::vec2& size, float rotation)
	{
		Entity entity = EntityFactory::CreateEntity({ ComponentType::QUAD });
		auto& quad = entity.GetComponent<QuadComponent>();
		quad.m_Position = { position, 0.0f };
		quad.m_Size = size;
		quad.m_Rotation = rotation;
		return entity;
	}

	Entity SpacialHashGridTest::CreateCircle(const glm::vec2& position, const glm::vec2& size)
	{
		Entity entity = EntityFactory::CreateEntity({ ComponentType::CIRCLE });
		auto& circle = entity.GetComponent<CircleComponent>();
		circle.m_Position = { position, 0.0f };
		circle.m_Size = size;
		return entity;
	}

	void SpacialHashGridTest::ExpectNearby(const std::vector<Entity>& expected, const glm::vec2& location)
	{
		SCOPED_TRACE(testing::Message() << "location: " << location.x << ", " << location.y);
		EXPECT_EQ(ToSortedIDs(expected), ToSortedIDs(m_Grid.FindNearby(location)));
	}

	void SpacialHashGridTest::ExpectNearby(const std::vector<Entity>& expected, const glm::vec2& location, const glm::vec2& bounds)
	{
		SCOPED_TRACE(testing::Message() << "location: " << location.x << ", " << location.y
			<< " bounds: " << bounds.x << ", " << bounds.y);
		EXPECT_EQ(ToSortedIDs(expected), ToSortedIDs(m_Grid.FindNearby(location, &bounds)));
	}

	TEST_F(SpacialHashGridTest, EmptyGridFindsNothing)
	{
		ExpectNearby({}, { 0.0f, 0.0f });
		ExpectNearby({}, { 0.0f, 0.0f }, { 100.0f, 100.0f });
	}

	TEST_F(SpacialHashGridTest, FindsOnlyEntitiesInSameCell)
	{
		Entity first = CreateQuad({ 3.0f, 3.0f }, { 2.0f, 2.0f });
		Entity second = CreateQuad({ 7.0f, 7.0f }, { 2.0f, 2.0f });
		Entity other = CreateQuad({ 15.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(first);
		m_Grid.Insert(second);
		m_Grid.Insert(other);

		ExpectNearby({ first, second }, { 5.0f, 5.0f });
		ExpectNearby({ other }, { 15.0f, 5.0f });
		ExpectNearby({}, { 5.0f, 15.0f });
	}

	TEST_F(SpacialHashGridTest, CellSizeIsPerAxis)
	{
		// Cells are 50x10
		SpacialHashGrid grid({ 2.0f, 10.0f }, { 100.0f, 100.0f });
		Entity entity = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		grid.Insert(entity);

		EXPECT_EQ(1, grid.FindNearby({ 45.0f, 5.0f }).size());
		EXPECT_EQ(0, grid.FindNearby({ 55.0f, 5.0f }).size());
		EXPECT_EQ(0, grid.FindNearby({ 5.0f, 15.0f }).size());
	}

	TEST_F(SpacialHashGridTest, CellsAroundOriginAreSeparate)
	{
		Entity topRight = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		Entity topLeft = CreateQuad({ -5.0f, 5.0f }, { 2.0f, 2.0f });
		Entity bottomRight = CreateQuad({ 5.0f, -5.0f }, { 2.0f, 2.0f });
		Entity bottomLeft = CreateQuad({ -5.0f, -5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(topRight);
		m_Grid.Insert(topLeft);
		m_Grid.Insert(bottomRight);
		m_Grid.Insert(bottomLeft);

		ExpectNearby({ topRight }, { 5.0f, 5.0f });
		ExpectNearby({ topLeft }, { -5.0f, 5.0f });
		ExpectNearby({ bottomRight }, { 5.0f, -5.0f });
		ExpectNearby({ bottomLeft }, { -5.0f, -5.0f });
	}

	TEST_F(SpacialHashGridTest, EntitiesOutsideOfBoundsAreFound)
	{
		Entity entity = CreateQuad({ 1005.0f, -1005.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(entity);

		ExpectNearby({ entity }, { 1005.0f, -1005.0f });
		// Must not be clamped to the border cell
		ExpectNearby({}, { 45.0f, -45.0f });
	}

	TEST_F(SpacialHashGridTest, LargeEntityIsFoundInAllCoveredCellsOnce)
	{
		// Covers 10 - 40 on both axes, without touching the cell borders
		Entity entity = CreateQuad({ 25.0f, 25.0f }, { 28.0f, 28.0f });
		m_Grid.Insert(entity);

		for (float x = 15.0f; x < 40.0f; x += 10.0f)
		{
			for (float y = 15.0f; y < 40.0f; y += 10.0f)
				ExpectNearby({ entity }, { x, y });
		}

		ExpectNearby({}, { 5.0f, 25.0f });
		ExpectNearby({}, { 45.0f, 25.0f });

		// Area covers multiple cells holding the same entity
		ExpectNearby({ entity }, { 25.0f, 25.0f }, { 50.0f, 50.0f });
	}

	TEST_F(SpacialHashGridTest, SearchBoundsAreFullSizeCenteredAtLocation)
	{
		Entity left = CreateQuad({ -15.0f, 5.0f }, { 2.0f, 2.0f });
		Entity right = CreateQuad({ 25.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(left);
		m_Grid.Insert(right);

		// Reaches from -4 to 14
		ExpectNearby({}, { 5.0f, 5.0f }, { 18.0f, 2.0f });
		// Reaches from -14 to 24
		ExpectNearby({ left, right }, { 5.0f, 5.0f }, { 38.0f, 2.0f });
	}

	TEST_F(SpacialHashGridTest, NegativeSearchBoundsAreSameAsPositive)
	{
		Entity left = CreateQuad({ -15.0f, 5.0f }, { 2.0f, 2.0f });
		Entity right = CreateQuad({ 25.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(left);
		m_Grid.Insert(right);

		ExpectNearby({ left, right }, { 5.0f, 5.0f }, { -38.0f, -2.0f });
		// Must not reach further than the positive size does
		ExpectNearby({}, { 5.0f, 5.0f }, { -18.0f, -2.0f });
	}

	TEST_F(SpacialHashGridTest, NegativeSearchBoundsOnSingleAxis)
	{
		Entity right = CreateQuad({ 25.0f, 5.0f }, { 2.0f, 2.0f });
		Entity top = CreateQuad({ 5.0f, 25.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(right);
		m_Grid.Insert(top);

		ExpectNearby({ right }, { 5.0f, 5.0f }, { -38.0f, 2.0f });
		ExpectNearby({ top }, { 5.0f, 5.0f }, { 2.0f, -38.0f });
	}

	TEST_F(SpacialHashGridTest, NegativeSearchBoundsAtNegativeLocation)
	{
		Entity entity = CreateQuad({ -45.0f, -45.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(entity);

		ExpectNearby({ entity }, { -25.0f, -25.0f }, { -38.0f, -38.0f });
	}

	TEST_F(SpacialHashGridTest, RotationIsUsedForPlacement)
	{
		Entity entity = CreateQuad({ 5.0f, 5.0f }, { 28.0f, 2.0f });
		m_Grid.Insert(entity);
		ExpectNearby({ entity }, { 15.0f, 5.0f });
		ExpectNearby({}, { 5.0f, 15.0f });

		entity.GetComponent<QuadComponent>().m_Rotation = glm::half_pi<float>();
		m_Grid.Update(entity);
		ExpectNearby({}, { 15.0f, 5.0f });
		ExpectNearby({ entity }, { 5.0f, 15.0f });
	}

	TEST_F(SpacialHashGridTest, NegativeSizeIsSameAsPositive)
	{
		Entity entity = CreateQuad({ 5.0f, 5.0f }, { -28.0f, 2.0f });
		m_Grid.Insert(entity);

		ExpectNearby({ entity }, { -5.0f, 5.0f });
		ExpectNearby({ entity }, { 5.0f, 5.0f });
		ExpectNearby({ entity }, { 15.0f, 5.0f });
	}

	TEST_F(SpacialHashGridTest, CircleEntityIsFound)
	{
		Entity entity = CreateCircle({ 5.0f, 5.0f }, { 18.0f, 18.0f });
		m_Grid.Insert(entity);

		ExpectNearby({ entity }, { 5.0f, 5.0f });
		ExpectNearby({ entity }, { 12.0f, 5.0f });
		ExpectNearby({}, { 25.0f, 5.0f });
	}

	TEST_F(SpacialHashGridTest, EntityWithoutShapeIsIgnored)
	{
		Entity entity = EntityFactory::CreateEntity({});
		m_Grid.Insert(entity);
		m_Grid.Update(entity);

		ExpectNearby({}, { 0.0f, 0.0f });
		EXPECT_FALSE(m_Grid.Remove(entity));
	}

	TEST_F(SpacialHashGridTest, InsertTwiceStoresOnce)
	{
		Entity entity = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(entity);
		m_Grid.Insert(entity);
		ExpectNearby({ entity }, { 5.0f, 5.0f });

		// A single Remove has to be enough
		EXPECT_TRUE(m_Grid.Remove(entity));
		ExpectNearby({}, { 5.0f, 5.0f });
	}

	TEST_F(SpacialHashGridTest, RemoveKeepsOtherEntities)
	{
		Entity first = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		Entity second = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		Entity third = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(first);
		m_Grid.Insert(second);
		m_Grid.Insert(third);

		EXPECT_TRUE(m_Grid.Remove(first));
		ExpectNearby({ second, third }, { 5.0f, 5.0f });
		EXPECT_TRUE(m_Grid.Remove(third));
		ExpectNearby({ second }, { 5.0f, 5.0f });
	}

	TEST_F(SpacialHashGridTest, RemoveReturnsFalseWhenNotInGrid)
	{
		Entity entity = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		EXPECT_FALSE(m_Grid.Remove(entity));

		m_Grid.Insert(entity);
		EXPECT_TRUE(m_Grid.Remove(entity));
		EXPECT_FALSE(m_Grid.Remove(entity));
	}

	TEST_F(SpacialHashGridTest, RemoveAfterMoveWithoutUpdate)
	{
		Entity entity = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(entity);

		entity.GetComponent<QuadComponent>().m_Position = { 55.0f, 55.0f, 0.0f };
		EXPECT_TRUE(m_Grid.Remove(entity));
		ExpectNearby({}, { 5.0f, 5.0f });
		ExpectNearby({}, { 55.0f, 55.0f });
	}

	TEST_F(SpacialHashGridTest, RemoveDestroyedEntity)
	{
		Entity entity = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(entity);

		ASSERT_TRUE(m_Scene->RemoveEntity(entity));
		EXPECT_TRUE(m_Grid.Remove(entity));
		ExpectNearby({}, { 5.0f, 5.0f });
	}

	TEST_F(SpacialHashGridTest, UpdateMovesEntity)
	{
		Entity entity = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(entity);

		// Inside of the same cell
		entity.GetComponent<QuadComponent>().m_Position = { 7.0f, 7.0f, 0.0f };
		m_Grid.Update(entity);
		ExpectNearby({ entity }, { 5.0f, 5.0f });

		// To another cell
		entity.GetComponent<QuadComponent>().m_Position = { -25.0f, 35.0f, 0.0f };
		m_Grid.Update(entity);
		ExpectNearby({}, { 5.0f, 5.0f });
		ExpectNearby({ entity }, { -25.0f, 35.0f });
	}

	TEST_F(SpacialHashGridTest, UpdateAppliesSizeChange)
	{
		Entity entity = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(entity);
		ExpectNearby({}, { 15.0f, 5.0f });

		entity.GetComponent<QuadComponent>().m_Size = { 28.0f, 2.0f };
		m_Grid.Update(entity);
		ExpectNearby({ entity }, { 15.0f, 5.0f });

		entity.GetComponent<QuadComponent>().m_Size = { 2.0f, 2.0f };
		m_Grid.Update(entity);
		ExpectNearby({}, { 15.0f, 5.0f });
		ExpectNearby({ entity }, { 5.0f, 5.0f });
	}

	TEST_F(SpacialHashGridTest, UpdateInsertsMissingEntity)
	{
		Entity entity = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Update(entity);

		ExpectNearby({ entity }, { 5.0f, 5.0f });
	}

	TEST_F(SpacialHashGridTest, UpdateRemovesEntityThatLostItsShape)
	{
		Entity entity = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(entity);

		entity.RemoveComponent<QuadComponent>();
		m_Grid.Update(entity);
		ExpectNearby({}, { 5.0f, 5.0f });
	}

	TEST_F(SpacialHashGridTest, FindClosestInEmptyGridIsInvalid)
	{
		EXPECT_FALSE((bool)m_Grid.FindClosest({ 0.0f, 0.0f }));
	}

	TEST_F(SpacialHashGridTest, FindClosestInSameCell)
	{
		Entity closer = CreateQuad({ 4.0f, 5.0f }, { 1.0f, 1.0f });
		Entity further = CreateQuad({ 8.0f, 5.0f }, { 1.0f, 1.0f });
		m_Grid.Insert(further);
		m_Grid.Insert(closer);

		EXPECT_EQ(closer.GetHandle(), m_Grid.FindClosest({ 2.0f, 5.0f }).GetHandle());
		EXPECT_EQ(further.GetHandle(), m_Grid.FindClosest({ 9.0f, 5.0f }).GetHandle());
	}

	TEST_F(SpacialHashGridTest, FindClosestPrefersCloserEntityFromNextCell)
	{
		// Entity in the same cell as location is further away than the one over the border
		Entity sameCell = CreateQuad({ 1.0f, 5.0f }, { 1.0f, 1.0f });
		Entity nextCell = CreateQuad({ 11.0f, 5.0f }, { 1.0f, 1.0f });
		m_Grid.Insert(sameCell);
		m_Grid.Insert(nextCell);

		EXPECT_EQ(nextCell.GetHandle(), m_Grid.FindClosest({ 9.0f, 5.0f }).GetHandle());
	}

	TEST_F(SpacialHashGridTest, FindClosestUsesEntityCenter)
	{
		// Edge of the large entity is closer to location, but its center is not
		Entity large = CreateQuad({ 30.0f, 5.0f }, { 48.0f, 4.0f });
		Entity small = CreateQuad({ -5.0f, 5.0f }, { 1.0f, 1.0f });
		m_Grid.Insert(large);
		m_Grid.Insert(small);

		EXPECT_EQ(small.GetHandle(), m_Grid.FindClosest({ 5.0f, 5.0f }).GetHandle());
	}

	TEST_F(SpacialHashGridTest, FindClosestReachesFarEntity)
	{
		Entity entity = CreateQuad({ -50005.0f, 70005.0f }, { 1.0f, 1.0f });
		m_Grid.Insert(entity);

		EXPECT_EQ(entity.GetHandle(), m_Grid.FindClosest({ 5.0f, 5.0f }).GetHandle());
	}

	TEST_F(SpacialHashGridTest, FindClosestFindsCircle)
	{
		Entity circle = CreateCircle({ 15.0f, 5.0f }, { 2.0f, 2.0f });
		Entity quad = CreateQuad({ 35.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(circle);
		m_Grid.Insert(quad);

		EXPECT_EQ(circle.GetHandle(), m_Grid.FindClosest({ 5.0f, 5.0f }).GetHandle());
	}

	TEST_F(SpacialHashGridTest, FindClosestSkipsExcludedEntity)
	{
		Entity self = CreateQuad({ 5.0f, 5.0f }, { 1.0f, 1.0f });
		m_Grid.Insert(self);

		EXPECT_EQ(self.GetHandle(), m_Grid.FindClosest({ 5.0f, 5.0f }).GetHandle());
		// The only entity is excluded
		EXPECT_FALSE((bool)m_Grid.FindClosest({ 5.0f, 5.0f }, self));

		Entity neighbour = CreateQuad({ 25.0f, 5.0f }, { 1.0f, 1.0f });
		m_Grid.Insert(neighbour);
		EXPECT_EQ(neighbour.GetHandle(), m_Grid.FindClosest({ 5.0f, 5.0f }, self).GetHandle());
	}

	TEST_F(SpacialHashGridTest, FindClosestAfterUpdateAndRemove)
	{
		Entity first = CreateQuad({ 5.0f, 5.0f }, { 1.0f, 1.0f });
		Entity second = CreateQuad({ 25.0f, 5.0f }, { 1.0f, 1.0f });
		m_Grid.Insert(first);
		m_Grid.Insert(second);
		ASSERT_EQ(first.GetHandle(), m_Grid.FindClosest({ 6.0f, 5.0f }).GetHandle());

		first.GetComponent<QuadComponent>().m_Position = { 95.0f, 5.0f, 0.0f };
		m_Grid.Update(first);
		EXPECT_EQ(second.GetHandle(), m_Grid.FindClosest({ 6.0f, 5.0f }).GetHandle());

		m_Grid.Remove(second);
		EXPECT_EQ(first.GetHandle(), m_Grid.FindClosest({ 6.0f, 5.0f }).GetHandle());
	}

	TEST_F(SpacialHashGridTest, FindClosestMatchesCheckingAllEntities)
	{
		// Fixed seed, so a failure can be reproduced
		std::mt19937 generator(1234);
		std::uniform_real_distribution<float> position(-200.0f, 200.0f);
		std::uniform_real_distribution<float> size(1.0f, 40.0f);
		std::uniform_real_distribution<float> rotation(-3.0f, 3.0f);

		std::vector<Entity> entities;
		for (int i = 0; i < 100; i++)
		{
			glm::vec2 center = { position(generator), position(generator) };
			glm::vec2 quadSize = { size(generator), size(generator) };
			entities.push_back(CreateQuad(center, quadSize, rotation(generator)));
			m_Grid.Insert(entities.back());
		}

		for (int i = 0; i < 200; i++)
		{
			// Some locations are outside of the area with entities
			glm::vec2 location = { position(generator) * 1.5f, position(generator) * 1.5f };
			SCOPED_TRACE(testing::Message() << "location: " << location.x << ", " << location.y);

			float expected = std::numeric_limits<float>::max();
			for (auto& entity : entities)
				expected = std::min(expected, glm::distance(location, entity.GetComponent<QuadComponent>().Center()));

			Entity closest = m_Grid.FindClosest(location);
			ASSERT_TRUE((bool)closest);
			// Compare distances, more than one entity can be equally close
			EXPECT_FLOAT_EQ(expected, glm::distance(location, closest.GetComponent<QuadComponent>().Center()));
		}
	}

	TEST_F(SpacialHashGridTest, MoveKeepsEntities)
	{
		Entity entity = CreateQuad({ 5.0f, 5.0f }, { 2.0f, 2.0f });
		m_Grid.Insert(entity);

		SpacialHashGrid moved(std::move(m_Grid));
		EXPECT_EQ(1, moved.FindNearby({ 5.0f, 5.0f }).size());
		EXPECT_TRUE(moved.Remove(entity));
		EXPECT_EQ(0, moved.FindNearby({ 5.0f, 5.0f }).size());
	}
}
