#include "stpch.h"
#include "Stimpi/Core/Containers/SpacialHashGrid.h"

#include "Stimpi/Scene/Component.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_set>

namespace Stimpi
{
	// Quad has priority over Circle, same as when placing entity in the grid
	static bool GetEntityCenter(Entity entity, glm::vec2& center)
	{
		if (entity.HasComponent<QuadComponent>())
			center = entity.GetComponent<QuadComponent>().Center();
		else if (entity.HasComponent<CircleComponent>())
			center = entity.GetComponent<CircleComponent>().Center();
		else
			return false;

		return true;
	}

	size_t SpacialHashGrid::IndexHash::operator()(const Index& index) const
	{
		// Pack both coordinates in one 64bit key, unique per cell
		uint64_t key = ((uint64_t)(uint32_t)index.x << 32) | (uint32_t)index.y;
		return std::hash<uint64_t>{}(key);
	}

	SpacialHashGrid::SpacialHashGrid(const glm::vec2& dimensions, const glm::vec2& bounds)
		: m_CellSize(bounds / dimensions)
	{
		ST_CORE_ASSERT_MSG(!(dimensions.x > 0.0f && dimensions.y > 0.0f), "SpacialHashGrid dimensions must be positive");
		ST_CORE_ASSERT_MSG(!(bounds.x > 0.0f && bounds.y > 0.0f), "SpacialHashGrid bounds must be positive");
	}

	SpacialHashGrid::~SpacialHashGrid()
	{

	}

	void SpacialHashGrid::Insert(Entity entity)
	{
		// Clear old placement, if any, so entity is never stored twice
		Remove(entity);

		CellRange range;
		if (GetEntityCellRange(entity, range))
			AddToCells(entity, range);
	}

	bool SpacialHashGrid::Remove(Entity entity)
	{
		auto cellsIt = m_EntityCells.find(entity.GetHandle());
		if (cellsIt == m_EntityCells.end())
			return false;

		const CellRange& range = cellsIt->second;
		for (int y = range.m_Min.y; y <= range.m_Max.y; y++)
		{
			for (int x = range.m_Min.x; x <= range.m_Max.x; x++)
			{
				auto bucketIt = m_Data.find({ x, y });
				if (bucketIt == m_Data.end())
					continue;

				Bucket& bucket = bucketIt->second;
				auto found = std::find_if(bucket.begin(), bucket.end(), [&entity](const Entity& other)
					{
						return other.GetHandle() == entity.GetHandle();
					});

				if (found != bucket.end())
				{
					// Order in bucket is not important, avoid shifting elements (complexity of O(1))
					*found = bucket.back();
					bucket.pop_back();
				}

				if (bucket.empty())
					m_Data.erase(bucketIt);
			}
		}

		m_EntityCells.erase(cellsIt);
		return true;
	}

	void SpacialHashGrid::Update(Entity entity)
	{
		auto cellsIt = m_EntityCells.find(entity.GetHandle());
		CellRange range;
		if (cellsIt != m_EntityCells.end() && GetEntityCellRange(entity, range))
		{
			// Most updates do not cross a cell border
			const CellRange& current = cellsIt->second;
			if (current.m_Min == range.m_Min && current.m_Max == range.m_Max)
				return;
		}

		Insert(entity);
	}

	void SpacialHashGrid::Clear()
	{
		m_Data.clear();
		m_EntityCells.clear();
	}

	std::vector<Entity> SpacialHashGrid::FindNearby(const glm::vec2& location, const glm::vec2* bounds)
	{
		std::vector<Entity> result;
		std::unordered_set<entt::entity> visited;

		const CellRange range = GetCellRange(location, bounds ? *bounds : glm::vec2(0.0f));
		for (int y = range.m_Min.y; y <= range.m_Max.y; y++)
		{
			for (int x = range.m_Min.x; x <= range.m_Max.x; x++)
			{
				auto bucketIt = m_Data.find({ x, y });
				if (bucketIt == m_Data.end())
					continue;

				for (const Entity& entity : bucketIt->second)
				{
					// Entity can span multiple cells
					if (visited.insert(entity.GetHandle()).second)
						result.push_back(entity);
				}
			}
		}

		return result;
	}

	Entity SpacialHashGrid::FindClosest(const glm::vec2& location, Entity exclude) const
	{
		Entity closest;
		float closestDistance = std::numeric_limits<float>::max();

		if (m_Data.empty())
			return closest;

		auto checkEntity = [&](const Entity& entity)
			{
				glm::vec2 center;
				if (entity.GetHandle() == exclude.GetHandle() || !GetEntityCenter(entity, center))
					return;

				const float distance = glm::distance(location, center);
				if (distance < closestDistance)
				{
					closestDistance = distance;
					closest = entity;
				}
			};

		const Index startCell = GetCellIndex(location);
		const glm::vec2 startCellMin = glm::vec2(startCell) * m_CellSize;
		const glm::vec2 startCellMax = startCellMin + m_CellSize;
		// Distance to the nearest border of the start cell
		const glm::vec2 toBorder = glm::min(location - startCellMin, startCellMax - location);

		// Search in square rings of cells around the start cell
		size_t checkedCells = 0;
		for (int ring = 0; checkedCells < m_EntityCells.size(); ring++)
		{
			for (int y = -ring; y <= ring; y++)
			{
				// Top and bottom rows are checked completely, other rows only at both ends
				const bool isFullRow = std::abs(y) == ring;
				const int step = isFullRow ? 1 : 2 * ring;
				for (int x = -ring; x <= ring; x += step)
				{
					checkedCells++;
					auto bucketIt = m_Data.find({ startCell.x + x, startCell.y + y });
					if (bucketIt == m_Data.end())
						continue;

					for (const Entity& entity : bucketIt->second)
						checkEntity(entity);
				}
			}

			// Center of any entity that is not checked yet is outside of the searched rings
			const glm::vec2 searchedDistance = toBorder + (float)ring * m_CellSize;
			if (closestDistance <= std::min(searchedDistance.x, searchedDistance.y))
				return closest;
		}

		// Entities are far away or too sparse, so it is faster to check each one than to keep expanding.
		// All entities in the grid belong to the same scene.
		Scene* scene = Entity(m_Data.begin()->second.front()).GetScene();
		for (auto& item : m_EntityCells)
			checkEntity(Entity(item.first, scene));

		return closest;
	}

	SpacialHashGrid::Index SpacialHashGrid::GetCellIndex(const glm::vec2& position) const
	{
		// Floor instead of truncating, otherwise cells around 0 would be merged
		return { glm::floor(position / m_CellSize) };
	}

	SpacialHashGrid::CellRange SpacialHashGrid::GetCellRange(const glm::vec2& center, const glm::vec2& size) const
	{
		// Size can be negative when called from FindNearby(),
		// negative or flipped entities are already handled in GetEntityCellRange()
		const glm::vec2 halfSize = glm::abs(size) * 0.5f;
		return { GetCellIndex(center - halfSize), GetCellIndex(center + halfSize) };
	}

	bool SpacialHashGrid::GetEntityCellRange(Entity entity, CellRange& range) const
	{
		glm::vec2 center;
		glm::vec2 size;
		float rotation = 0.0f;

		if (entity.HasComponent<QuadComponent>())
		{
			auto& quad = entity.GetComponent<QuadComponent>();
			center = quad.Center();
			size = quad.m_Size;
			rotation = quad.m_Rotation;
		}
		else if (entity.HasComponent<CircleComponent>())
		{
			auto& circle = entity.GetComponent<CircleComponent>();
			center = circle.Center();
			size = circle.m_Size;
			rotation = circle.m_Rotation;
		}
		else
		{
			return false;
		}

		// Axis aligned box around the rotated one, rotation is in radians
		const float c = std::abs(std::cos(rotation));
		const float s = std::abs(std::sin(rotation));
		// Size can be negative on flipped entities
		size = glm::abs(size);
		range = GetCellRange(center, { size.x * c + size.y * s, size.x * s + size.y * c });
		return true;
	}

	void SpacialHashGrid::AddToCells(Entity entity, const CellRange& range)
	{
		for (int y = range.m_Min.y; y <= range.m_Max.y; y++)
		{
			for (int x = range.m_Min.x; x <= range.m_Max.x; x++)
			{
				m_Data[{ x, y }].push_back(entity);
			}
		}

		m_EntityCells[entity.GetHandle()] = range;
	}
}
