#include "stpch.h"
#include "Stimpi/Scene/Spacial/SpacialHashGrid.h"

#include "Stimpi/Scene/Component.h"

#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace Stimpi
{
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
