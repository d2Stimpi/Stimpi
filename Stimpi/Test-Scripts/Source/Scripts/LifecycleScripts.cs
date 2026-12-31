using System;
using System.Collections.Generic;

using Stimpi;

// Entity scripts with one purpose each. Created and checked by Testing/src/Scripting/ScriptLifecycleTest.cpp
namespace StimpiTest
{
    public class CountingScript : Entity
    {
        public int Creates;
        public int Updates;

        public override void OnCreate() { Creates++; }
        public override void OnUpdate(float ts) { Updates++; }
    }

    /// <summary>
    /// Spawns enough entities to make a C++ container that holds them grow several times
    /// </summary>
    public class SpawnInUpdateScript : Entity
    {
        public int Spawned;
        public int Updates;

        public override void OnCreate() { }

        public override void OnUpdate(float ts)
        {
            Updates++;
            if (Spawned > 0)
                return;

            for (int i = 0; i < 200; i++)
            {
                if (Entity.Create<CountingScript>() != null)
                    Spawned++;
            }
        }
    }

    public class SpawnInCreateScript : Entity
    {
        public int Creates;
        public int Spawned;

        public override void OnCreate()
        {
            Creates++;
            for (int i = 0; i < 200; i++)
            {
                if (Entity.Create<CountingScript>() != null)
                    Spawned++;
            }
        }

        public override void OnUpdate(float ts) { }
    }

    public class DestroySelfScript : Entity
    {
        public override void OnCreate() { }
        public override void OnUpdate(float ts) { Entity.Destroy(ID); }
    }

    [ScriptOrder(Priority = 1)]
    public class OrderedDestroySelfScript : Entity
    {
        public override void OnCreate() { }
        public override void OnUpdate(float ts) { Entity.Destroy(ID); }
    }

    /// <summary>
    /// Destroys the entity named "Target" and counts its own updates
    /// </summary>
    public class DestroyTargetScript : Entity
    {
        public int Destroyed;

        public override void OnCreate() { }

        public override void OnUpdate(float ts)
        {
            Entity target = Entity.FindByName("Target");
            if (target != null && Entity.Destroy(target.ID))
                Destroyed++;
        }
    }

    public class ThrowingScript : Entity
    {
        public int Updates;

        public override void OnCreate() { throw new InvalidOperationException("Thrown on purpose in OnCreate"); }

        public override void OnUpdate(float ts)
        {
            Updates++;
            throw new InvalidOperationException("Thrown on purpose in OnUpdate");
        }
    }

    public class ThrowingConstructorScript : Entity
    {
        public int Updates;

        public ThrowingConstructorScript() { throw new InvalidOperationException("Thrown on purpose in the constructor"); }

        public override void OnCreate() { }
        public override void OnUpdate(float ts) { Updates++; }
    }

    public class ReferenceScript : Entity
    {
        public Entity Target;
        public uint TargetInCreate;

        public override void OnCreate() { TargetInCreate = Target != null ? Target.ID : 0; }
        public override void OnUpdate(float ts) { }
    }

    /// <summary>
    /// Copies the entity in Source once, on the first update
    /// </summary>
    public class InstantiateScript : Entity
    {
        public Entity Source;
        public uint CopyID;

        public override void OnCreate() { }

        public override void OnUpdate(float ts)
        {
            if (CopyID == 0 && Source != null)
                CopyID = Instantiate(Source, new Vector2(0.0f, 0.0f), 0.0f).ID;
        }
    }

    /// <summary>
    /// Looks up an entity by name, to see which scene script calls use
    /// </summary>
    public class FindByNameScript : Entity
    {
        public uint FoundID;

        public override void OnCreate() { }

        public override void OnUpdate(float ts)
        {
            Entity found = Entity.FindByName("OnlyInOneScene");
            FoundID = found != null ? found.ID : 0;
        }
    }

    /// <summary>
    /// Counts the collisions that ended, and those where the entity still had its components
    /// </summary>
    public class CollisionEndScript : Entity
    {
        private static int s_Ended;
        private static int s_EndedComplete;
        public int Ended;
        public int EndedComplete;

        public override void OnCreate()
        {
            s_Ended = 0;
            s_EndedComplete = 0;
        }

        public override void OnUpdate(float ts)
        {
            Ended = s_Ended;
            EndedComplete = s_EndedComplete;
        }

        public override void OnCollisionEnd(Collision collision)
        {
            s_Ended++;
            if (HasComponent<TagComponent>() && HasComponent<QuadComponent>())
                s_EndedComplete++;
        }
    }

    public static class UpdateOrder
    {
        public static int Next;
    }

    [ScriptOrder(Priority = 1)]
    public class FirstScript : Entity
    {
        public int Order;
        public override void OnCreate() { }
        public override void OnUpdate(float ts) { Order = ++UpdateOrder.Next; }
    }

    [ScriptOrder(Priority = 2)]
    public class SecondScript : Entity
    {
        public int Order;
        public override void OnCreate() { }
        public override void OnUpdate(float ts) { Order = ++UpdateOrder.Next; }
    }

    public class UnorderedScript : Entity
    {
        public int Order;
        public override void OnCreate() { }
        public override void OnUpdate(float ts) { Order = ++UpdateOrder.Next; }
    }
}
