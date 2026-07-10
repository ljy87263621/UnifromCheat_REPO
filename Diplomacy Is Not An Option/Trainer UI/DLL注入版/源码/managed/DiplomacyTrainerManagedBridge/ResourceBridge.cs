using System;
using Systems;
using Systems.GameStateSystems;
using Components.RawComponents;
using Unity.Collections;
using Unity.Entities;
using Utility;

namespace DiplomacyTrainer.ManagedBridge
{
    public static class ResourceBridge
    {
        private const int Error = int.MinValue;
        private const int Money = 4;
        private const int Souls = 5;

        public static int ReadResource(int resourceType, int unused)
        {
            try
            {
                switch (resourceType)
                {
                    case Money:
                        return ReadMoney();
                    case Souls:
                        return ReadSouls();
                    default:
                        return Error;
                }
            }
            catch
            {
                return Error;
            }
        }

        public static int WriteResource(int resourceType, int value)
        {
            try
            {
                if (value < 0)
                {
                    value = 0;
                }

                switch (resourceType)
                {
                    case Money:
                        return WriteMoney(value);
                    case Souls:
                        return WriteSouls(value);
                    default:
                        return Error;
                }
            }
            catch
            {
                return Error;
            }
        }

        private static int ReadMoney()
        {
            if (!TryCreateSingletonQuery<CurrentMoney>(out EntityManager manager, out EntityQuery query))
            {
                return Error;
            }

            try
            {
                manager.CompleteAllJobs();
                CurrentMoney current = query.GetSingleton<CurrentMoney>();
                return current.CurrentAmount();
            }
            finally
            {
                query.Dispose();
            }
        }

        private static int ReadSouls()
        {
            if (!TryCreateSingletonQuery<CurrentSouls>(out EntityManager manager, out EntityQuery query))
            {
                return Error;
            }

            try
            {
                manager.CompleteAllJobs();
                CurrentSouls current = query.GetSingleton<CurrentSouls>();
                return current.CurrentAmount();
            }
            finally
            {
                query.Dispose();
            }
        }

        private static int WriteMoney(int value)
        {
            if (TryWriteViaResourceUtility(Money, value, out int actual))
            {
                return actual;
            }

            return WriteMoneyDirect(value);
        }

        private static int WriteSouls(int value)
        {
            if (TryWriteViaResourceUtility(Souls, value, out int actual))
            {
                return actual;
            }

            return WriteSoulsDirect(value);
        }

        private static int WriteMoneyDirect(int value)
        {
            if (!TryCreateSingletonQuery<CurrentMoney>(out EntityManager manager, out EntityQuery query))
            {
                return Error;
            }

            try
            {
                manager.CompleteAllJobs();
                CurrentMoney current = query.GetSingleton<CurrentMoney>();
                current = SetMoneyValue(current, value);
                query.SetSingleton(current);
                manager.CompleteAllJobs();
                return query.GetSingleton<CurrentMoney>().CurrentAmount();
            }
            finally
            {
                query.Dispose();
            }
        }

        private static int WriteSoulsDirect(int value)
        {
            if (!TryCreateSingletonQuery<CurrentSouls>(out EntityManager manager, out EntityQuery query))
            {
                return Error;
            }

            try
            {
                manager.CompleteAllJobs();
                CurrentSouls current = query.GetSingleton<CurrentSouls>();
                current = SetSoulsValue(current, value);
                query.SetSingleton(current);
                manager.CompleteAllJobs();
                return query.GetSingleton<CurrentSouls>().CurrentAmount();
            }
            finally
            {
                query.Dispose();
            }
        }

        private static bool TryWriteViaResourceUtility(int resourceType, int value, out int actual)
        {
            actual = Error;
            if (!TryFindResourceSystem(out SandboxCheatsSystem system))
            {
                return false;
            }

            NativeReference<ResourcesChangeTracker> container = default;
            EntityCommandBuffer ecb = default;
            bool containerCreated = false;
            bool ecbCreated = false;
            try
            {
                EntityManager manager = system.EntityManager;
                manager.CompleteAllJobs();

                ResourcesChangeTracker tracker = new ResourcesChangeTracker(system);
                if (resourceType == Money)
                {
                    tracker.Money = value;
                }
                else if (resourceType == Souls)
                {
                    tracker.Souls = value;
                }
                else
                {
                    return false;
                }

                container = new NativeReference<ResourcesChangeTracker>(Allocator.TempJob)
                {
                    Value = tracker
                };
                containerCreated = true;

                ecb = new EntityCommandBuffer(Allocator.TempJob);
                ecbCreated = true;
                system.RunUpdateResource(container, ecb);
                ecb.Playback(manager);
                QueueResourceRelatedGameStateRefresh(manager);
                manager.CompleteAllJobs();

                actual = resourceType == Money
                    ? system.GetSingleton<CurrentMoney>().CurrentAmount()
                    : system.GetSingleton<CurrentSouls>().CurrentAmount();
                return true;
            }
            catch
            {
                actual = Error;
                return false;
            }
            finally
            {
                if (ecbCreated)
                {
                    ecb.Dispose();
                }
                if (containerCreated)
                {
                    container.Dispose();
                }
            }
        }

        private static bool TryFindResourceSystem(out SandboxCheatsSystem system)
        {
            if (TryFindResourceSystemInWorld(World.DefaultGameObjectInjectionWorld, out system))
            {
                return true;
            }

            foreach (World world in World.All)
            {
                if (TryFindResourceSystemInWorld(world, out system))
                {
                    return true;
                }
            }

            system = null;
            return false;
        }

        private static bool TryFindResourceSystemInWorld(World world, out SandboxCheatsSystem system)
        {
            system = null;
            if (world == null || !world.IsCreated)
            {
                return false;
            }

            try
            {
                system = world.GetExistingSystem<SandboxCheatsSystem>();
                return system != null;
            }
            catch
            {
                system = null;
                return false;
            }
        }

        private static void QueueResourceRelatedGameStateRefresh(EntityManager manager)
        {
            try
            {
                GameStateUpdateTasksUtility.UpdateGameState(manager, GameStateUpdateTaskType.Resources);
                GameStateUpdateTasksUtility.UpdateGameState(manager, GameStateUpdateTaskType.Buildings);
                GameStateUpdateTasksUtility.UpdateGameState(manager, GameStateUpdateTaskType.Researches);
                GameStateUpdateTasksUtility.UpdateGameState(manager, GameStateUpdateTaskType.UI);
            }
            catch
            {
            }
        }

        private static CurrentMoney SetMoneyValue(CurrentMoney current, int value)
        {
            int delta = value - current.CurrentAmount();
            current.valueContainer.Change(delta);
            current.valueContainer.value = value;
            current.value = value;
            return current;
        }

        private static CurrentSouls SetSoulsValue(CurrentSouls current, int value)
        {
            int delta = value - current.CurrentAmount();
            current.valueContainer.Change(delta);
            current.valueContainer.value = value;
            current.value = value;
            return current;
        }

        private static bool TryCreateSingletonQuery<T>(out EntityManager manager, out EntityQuery query)
            where T : struct, IComponentData
        {
            query = default;
            if (TryCreateSingletonQueryInWorld<T>(World.DefaultGameObjectInjectionWorld, out manager, out query))
            {
                return true;
            }

            foreach (World world in World.All)
            {
                if (TryCreateSingletonQueryInWorld<T>(world, out manager, out query))
                {
                    return true;
                }
            }

            manager = default;
            query = default;
            return false;
        }

        private static bool TryCreateSingletonQueryInWorld<T>(World world, out EntityManager manager, out EntityQuery query)
            where T : struct, IComponentData
        {
            manager = default;
            query = default;
            if (world == null || !world.IsCreated)
            {
                return false;
            }

            manager = world.EntityManager;
            manager.CompleteAllJobs();
            query = manager.CreateEntityQuery(ComponentType.ReadWrite<T>());
            if (query.CalculateEntityCount() == 1)
            {
                return true;
            }

            query.Dispose();
            query = default;
            manager = default;
            return false;
        }
    }
}
