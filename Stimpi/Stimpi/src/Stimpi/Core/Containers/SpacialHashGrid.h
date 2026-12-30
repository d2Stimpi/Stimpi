#pragma once

#include "Stimpi/Core/Core.h"
#include "Stimpi/Scene/Entity.h"

#include <glm/glm.hpp>

#include <unordered_map>
#include <vector>

namespace Stimpi
{
	/**
	 *  Broad-phase lookup of entities by location. Entities are placed in every cell their
	 *  (rotated) Quad or Circle bounding box touches.
	 *
	 *  The grid is not limited to "bounds" - entities outside of it are still stored and found.
	 */
	class ST_API SpacialHashGrid
	{
		using Index = glm::ivec2;
		using Bucket = std::vector<Entity>;

		struct IndexHash
		{
			size_t operator()(const Index& index) const;
		};

		// Inclusive range of cells
		struct CellRange
		{
			Index m_Min{0, 0};
			Index m_Max{0, 0};
		};

		using HashGridData = std::unordered_map<Index, Bucket, IndexHash>;
		using EntityCells = std::unordered_map<entt::entity, CellRange>;

	public:
		// dimensions - number of cells per axis, bounds - full size of the area they cover
		SpacialHashGrid(const glm::vec2& dimensions, const glm::vec2& bounds);
		~SpacialHashGrid();

		SpacialHashGrid(const SpacialHashGrid&) = delete;
		SpacialHashGrid& operator=(const SpacialHashGrid&) = delete;
		SpacialHashGrid(SpacialHashGrid&&) = default;
		SpacialHashGrid& operator=(SpacialHashGrid&&) = default;

		// Entities without a Quad or Circle component are ignored
		void Insert(Entity entity);
		// Returns false if entity is not in the grid. Safe to call for already destroyed entities
		bool Remove(Entity entity);
		// Call after entity has moved, rotated or changed size
		void Update(Entity entity);
		void Clear();

		// Returns each entity that shares a cell with the area centered at location, without duplicates.
		// bounds - full size of the area, nullptr to check only the cell that contains location
		std::vector<Entity> FindNearby(const glm::vec2& location, const glm::vec2* bounds = nullptr);

		// Returns the entity whose center is closest to location, or an invalid Entity if there is none.
		// exclude - entity to skip, for example the one that is searching for its neighbours
		Entity FindClosest(const glm::vec2& location, Entity exclude = Entity()) const;

	private:
		Index GetCellIndex(const glm::vec2& position) const;
		CellRange GetCellRange(const glm::vec2& center, const glm::vec2& size) const;
		bool GetEntityCellRange(Entity entity, CellRange& range) const;

		void AddToCells(Entity entity, const CellRange& range);

	private:
		glm::vec2 m_CellSize;
		HashGridData m_Data;
		// Cells each entity was placed in, so it can be removed after its position changes
		EntityCells m_EntityCells;
	};
}
