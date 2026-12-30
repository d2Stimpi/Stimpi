using System;
using System.Linq;

using Stimpi;

namespace StimpiTest
{
    public static class SpacialHashGridTest
    {
        private const uint InvalidID = 987654;
        private static readonly Vector2 s_Location = new Vector2(5, 5);

        private static Entity InsertQuad(string name, float x)
        {
            Entity entity = TestScene.CreateQuad(name, new Vector2(x, 5));
            Assert.IsTrue(SpacialHashGrid.Insert(entity.ID));
            return entity;
        }

        private static void ExpectEntities(Entity[] actual, params Entity[] expected)
        {
            Assert.AreEqual(ToText(expected), ToText(actual));
        }

        private static string ToText(Entity[] entities)
        {
            return string.Join(", ", entities.Select(entity => entity.ID).OrderBy(id => id));
        }

        [Test]
        public static void EmptyGridFindsNothing()
        {
            Assert.AreEqual(0, SpacialHashGrid.FindNearby(s_Location).Length);
            Assert.IsNull(SpacialHashGrid.FindClosest(s_Location));
        }

        [Test]
        public static void EntityWithoutShapeIsNotInserted()
        {
            Assert.IsFalse(SpacialHashGrid.Insert(TestScene.CreateEntity("NoShape").ID));
        }

        [Test]
        public static void InvalidEntityIsRejected()
        {
            Assert.IsFalse(SpacialHashGrid.Insert(0));
            Assert.IsFalse(SpacialHashGrid.Insert(InvalidID));
            Assert.IsFalse(SpacialHashGrid.Update(InvalidID));
            Assert.IsFalse(SpacialHashGrid.Remove(InvalidID));
        }

        [Test]
        public static void FindNearbyReturnsEntitiesInArea()
        {
            Entity a = InsertQuad("A", 10);
            Entity b = InsertQuad("B", 20);
            Entity far = InsertQuad("Far", 205);

            ExpectEntities(SpacialHashGrid.FindNearby(s_Location), a, b);
            ExpectEntities(SpacialHashGrid.FindNearby(s_Location, new Vector2(600, 10)), a, b, far);
        }

        [Test]
        public static void FoundEntitiesCanBeUsed()
        {
            InsertQuad("A", 10);

            Entity found = SpacialHashGrid.FindNearby(s_Location)[0];
            Assert.AreEqual("A", found.GetComponent<TagComponent>().Tag);
        }

        [Test]
        public static void FindClosestReturnsClosest()
        {
            InsertQuad("Far", 20);
            Entity closest = InsertQuad("Closest", 10);

            Assert.AreEqual(closest.ID, SpacialHashGrid.FindClosest(s_Location).ID);
        }

        [Test]
        public static void FindClosestSkipsExcluded()
        {
            Entity a = InsertQuad("A", 10);
            Entity b = InsertQuad("B", 20);

            Assert.AreEqual(b.ID, SpacialHashGrid.FindClosest(s_Location, a.ID).ID);
        }

        [Test]
        public static void UpdateAfterMove()
        {
            Entity a = InsertQuad("A", 10);
            Entity b = InsertQuad("B", 20);

            a.GetComponent<QuadComponent>().Position = new Vector2(500, 5);
            Assert.IsTrue(SpacialHashGrid.Update(a.ID));

            Assert.AreEqual(b.ID, SpacialHashGrid.FindClosest(s_Location).ID);
            Assert.AreEqual(a.ID, SpacialHashGrid.FindClosest(new Vector2(490, 5)).ID);
        }

        [Test]
        public static void RemoveOnlyOnce()
        {
            Entity a = InsertQuad("A", 10);

            Assert.IsTrue(SpacialHashGrid.Remove(a.ID));
            Assert.IsFalse(SpacialHashGrid.Remove(a.ID));
            Assert.IsNull(SpacialHashGrid.FindClosest(s_Location));
        }

        [Test]
        public static void ClearRemovesAll()
        {
            InsertQuad("A", 10);
            InsertQuad("B", 20);

            SpacialHashGrid.Clear();
            Assert.IsNull(SpacialHashGrid.FindClosest(s_Location));
        }

        [Test]
        public static void ManyQueriesWithGarbageCollection()
        {
            Entity a = InsertQuad("A", 10);
            Entity b = InsertQuad("B", 20);

            for (int i = 0; i < 5000; i++)
                SpacialHashGrid.FindNearby(s_Location);
            GC.Collect();

            ExpectEntities(SpacialHashGrid.FindNearby(s_Location), a, b);
        }
    }
}
