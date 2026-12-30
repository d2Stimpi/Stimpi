using System;

namespace Stimpi
{
    /// <summary>
    /// Fast lookup of entities by location. There is one grid per scene, shared by all scripts.
    /// Entities are not added or updated automatically - use Insert, and Update after an entity has moved.
    /// </summary>
    public class SpacialHashGrid
    {
        /// <summary>Returns false if entity is not valid, or has no Quad or Circle component.</summary>
        public static bool Insert(uint entityID)
        {
            return InternalCalls.SpacialHashGrid_Insert(entityID);
        }

        /// <summary>Call after entity has moved, rotated or changed size. Inserts the entity if it is not in the grid.</summary>
        public static bool Update(uint entityID)
        {
            return InternalCalls.SpacialHashGrid_Update(entityID);
        }

        /// <summary>Returns false if entity is not in the grid. Destroyed entities are removed automatically.</summary>
        public static bool Remove(uint entityID)
        {
            return InternalCalls.SpacialHashGrid_Remove(entityID);
        }

        /// <summary>Removes all entities, including the ones added by other scripts.</summary>
        public static void Clear()
        {
            InternalCalls.SpacialHashGrid_Clear();
        }

        /// <summary>
        /// Returns entities that share a grid cell with the area centered at location. This is a rough check,
        /// some of the entities can be outside of the area. Bounds is the full size of the area.
        /// </summary>
        public static Entity[] FindNearby(Vector2 location, Vector2 bounds)
        {
            return InternalCalls.SpacialHashGrid_FindNearby(ref location, ref bounds);
        }

        /// <summary>Returns entities from the grid cell that contains location.</summary>
        public static Entity[] FindNearby(Vector2 location)
        {
            return FindNearby(location, Vector2.Zero);
        }

        /// <summary>
        /// Returns the entity whose center is closest to location, or null if there is none.
        /// Use excludeID to skip an entity, for example the one that is searching.
        /// </summary>
        public static Entity FindClosest(Vector2 location, uint excludeID = 0)
        {
            uint entityID = InternalCalls.SpacialHashGrid_FindClosest(ref location, excludeID);
            if (entityID != 0)
                return new Entity(entityID);

            return null;
        }
    }
}
