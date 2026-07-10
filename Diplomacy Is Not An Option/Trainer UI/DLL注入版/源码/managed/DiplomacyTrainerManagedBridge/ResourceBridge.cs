using System;
using Components.RawComponents;
using Unity.Entities;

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

        private static int WriteSouls(int value)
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
