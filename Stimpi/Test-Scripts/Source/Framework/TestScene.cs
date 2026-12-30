using System.Runtime.CompilerServices;

using Stimpi;

namespace StimpiTest
{
    /// <summary>
    /// Creates entities in the active scene. Each test starts with a new, empty scene.
    /// </summary>
    public static class TestScene
    {
        // Entity.FindEntityByID is not static, and only a derived class can create an Entity
        private class EntityLookup : Entity { }

        [MethodImplAttribute(MethodImplOptions.InternalCall)]
        private extern static uint TestScene_CreateEntity(string name);

        public static Entity CreateEntity(string name)
        {
            return new EntityLookup().FindEntityByID(TestScene_CreateEntity(name));
        }

        public static Entity CreateQuad(string name, Vector2 position)
        {
            return CreateQuad(name, position, Vector2.One);
        }

        public static Entity CreateQuad(string name, Vector2 position, Vector2 size)
        {
            Entity entity = CreateEntity(name);
            QuadComponent quad = entity.AddComponent<QuadComponent>();
            quad.Position = position;
            quad.Size = size;
            return entity;
        }
    }
}
