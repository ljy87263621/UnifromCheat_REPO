using System;
using System.Text;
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

        public static string DebugProbeResource(int resourceType, int unused)
        {
            try
            {
                return DebugResource(resourceType, unused, write: false);
            }
            catch (Exception ex)
            {
                return ManagedExceptionJson("probe", resourceType, unused, ex);
            }
        }

        public static string DebugWriteResource(int resourceType, int value)
        {
            try
            {
                return DebugResource(resourceType, value, write: true);
            }
            catch (Exception ex)
            {
                return ManagedExceptionJson("writeProbe", resourceType, value, ex);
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
            return TryWriteViaResourceUtility(resourceType, value, out actual, null);
        }

        private static bool TryWriteViaResourceUtility(int resourceType, int value, out int actual, StringBuilder trace)
        {
            actual = Error;
            AppendTrace(trace, "resource_utility_start");
            if (!TryFindResourceSystem(out SandboxCheatsSystem system))
            {
                AppendTrace(trace, "sandbox_system_missing");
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
                AppendTrace(trace, "jobs_completed_before");

                ResourcesChangeTracker tracker = new ResourcesChangeTracker(system);
                AppendTrace(trace, "tracker_created");
                if (resourceType == Money)
                {
                    tracker.Money = value;
                    AppendTrace(trace, "tracker_money_set");
                }
                else if (resourceType == Souls)
                {
                    tracker.Souls = value;
                    AppendTrace(trace, "tracker_souls_set");
                }
                else
                {
                    AppendTrace(trace, "unsupported_resource_type");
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
                AppendTrace(trace, "run_update_resource_completed");
                ecb.Playback(manager);
                AppendTrace(trace, "ecb_playback_completed");
                QueueResourceRelatedGameStateRefresh(manager);
                AppendTrace(trace, "game_state_refresh_queued");
                manager.CompleteAllJobs();
                AppendTrace(trace, "jobs_completed_after");

                actual = resourceType == Money
                    ? system.GetSingleton<CurrentMoney>().CurrentAmount()
                    : system.GetSingleton<CurrentSouls>().CurrentAmount();
                AppendTrace(trace, "actual_read:" + actual);
                return true;
            }
            catch (Exception ex)
            {
                actual = Error;
                AppendTrace(trace, "exception:" + ex.GetType().Name + ":" + ex.Message);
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

        private static string DebugResource(int resourceType, int value, bool write)
        {
            StringBuilder json = new StringBuilder(2048);
            json.Append('{');
            AppendJsonField(json, "ok", true);
            json.Append(',');
            AppendJsonField(json, "mode", write ? "writeProbe" : "probe");
            json.Append(',');
            AppendJsonField(json, "requestedResourceType", resourceType);
            json.Append(',');
            AppendJsonField(json, "requestedResourceName", ResourceName(resourceType));
            json.Append(',');
            AppendJsonField(json, "requestedValue", value);
            json.Append(',');
            AppendWorlds(json);
            json.Append(',');
            json.Append("\"before\":{");
            AppendResourceSnapshots(json);
            json.Append('}');

            if (write)
            {
                json.Append(',');
                AppendWriteProbe(json, resourceType, value);
                json.Append(',');
                json.Append("\"after\":{");
                AppendResourceSnapshots(json);
                json.Append('}');
            }

            json.Append('}');
            return json.ToString();
        }

        private static string ManagedExceptionJson(string mode, int resourceType, int value, Exception ex)
        {
            StringBuilder json = new StringBuilder(512);
            json.Append('{');
            AppendJsonField(json, "ok", false);
            json.Append(',');
            AppendJsonField(json, "managedStage", "top_level_exception");
            json.Append(',');
            AppendJsonField(json, "mode", mode);
            json.Append(',');
            AppendJsonField(json, "requestedResourceType", resourceType);
            json.Append(',');
            AppendJsonField(json, "requestedResourceName", ResourceName(resourceType));
            json.Append(',');
            AppendJsonField(json, "requestedValue", value);
            json.Append(',');
            AppendJsonField(json, "exceptionType", ex.GetType().FullName);
            json.Append(',');
            AppendJsonField(json, "exceptionMessage", ex.Message);
            json.Append(',');
            AppendJsonField(json, "stackTrace", ex.StackTrace ?? "");
            json.Append('}');
            return json.ToString();
        }

        private static void AppendWorlds(StringBuilder json)
        {
            json.Append("\"worlds\":[");
            bool first = true;
            AppendWorld(json, World.DefaultGameObjectInjectionWorld, "DefaultGameObjectInjectionWorld", ref first);
            foreach (World world in World.All)
            {
                AppendWorld(json, world, null, ref first);
            }
            json.Append(']');
        }

        private static void AppendWorld(StringBuilder json, World world, string alias, ref bool first)
        {
            if (world == null)
            {
                return;
            }
            if (!first)
            {
                json.Append(',');
            }
            first = false;
            json.Append('{');
            AppendJsonField(json, "alias", alias ?? "");
            json.Append(',');
            AppendJsonField(json, "name", SafeWorldName(world));
            json.Append(',');
            AppendJsonField(json, "isCreated", world.IsCreated);
            json.Append(',');
            bool hasSandbox = TryFindResourceSystemInWorld(world, out _);
            AppendJsonField(json, "hasSandboxCheatsSystem", hasSandbox);
            json.Append('}');
        }

        private static string SafeWorldName(World world)
        {
            try
            {
                return world.Name ?? "";
            }
            catch
            {
                return "";
            }
        }

        private static void AppendResourceSnapshots(StringBuilder json)
        {
            AppendMoneySnapshot(json);
            json.Append(',');
            AppendSoulsSnapshot(json);
        }

        private static void AppendMoneySnapshot(StringBuilder json)
        {
            json.Append("\"money\":");
            if (!TryCreateSingletonQuery<CurrentMoney>(out EntityManager manager, out EntityQuery query))
            {
                json.Append("{\"available\":false}");
                return;
            }

            try
            {
                manager.CompleteAllJobs();
                CurrentMoney current = query.GetSingleton<CurrentMoney>();
                json.Append('{');
                AppendJsonField(json, "available", true);
                json.Append(',');
                AppendJsonField(json, "value", current.value);
                json.Append(',');
                AppendJsonField(json, "containerValue", current.valueContainer.value);
                json.Append(',');
                AppendJsonField(json, "currentAmount", current.CurrentAmount());
                json.Append(',');
                AppendJsonField(json, "dailyIncrease", current.valueContainer.dailyIncrease);
                json.Append(',');
                AppendJsonField(json, "dailyDecrease", current.valueContainer.dailyDecrease);
                json.Append('}');
            }
            catch (Exception ex)
            {
                json.Append("{\"available\":false,\"error\":");
                AppendJsonString(json, ex.GetType().Name + ":" + ex.Message);
                json.Append('}');
            }
            finally
            {
                query.Dispose();
            }
        }

        private static void AppendSoulsSnapshot(StringBuilder json)
        {
            json.Append("\"souls\":");
            if (!TryCreateSingletonQuery<CurrentSouls>(out EntityManager manager, out EntityQuery query))
            {
                json.Append("{\"available\":false}");
                return;
            }

            try
            {
                manager.CompleteAllJobs();
                CurrentSouls current = query.GetSingleton<CurrentSouls>();
                json.Append('{');
                AppendJsonField(json, "available", true);
                json.Append(',');
                AppendJsonField(json, "value", current.value);
                json.Append(',');
                AppendJsonField(json, "containerValue", current.valueContainer.value);
                json.Append(',');
                AppendJsonField(json, "currentAmount", current.CurrentAmount());
                json.Append(',');
                AppendJsonField(json, "dailyIncrease", current.valueContainer.dailyIncrease);
                json.Append(',');
                AppendJsonField(json, "dailyDecrease", current.valueContainer.dailyDecrease);
                json.Append('}');
            }
            catch (Exception ex)
            {
                json.Append("{\"available\":false,\"error\":");
                AppendJsonString(json, ex.GetType().Name + ":" + ex.Message);
                json.Append('}');
            }
            finally
            {
                query.Dispose();
            }
        }

        private static void AppendWriteProbe(StringBuilder json, int resourceType, int value)
        {
            json.Append("\"write\":{");
            AppendJsonField(json, "resourceUtilityAttempted", resourceType == Money || resourceType == Souls);
            if (resourceType != Money && resourceType != Souls)
            {
                json.Append(',');
                AppendJsonField(json, "ok", false);
                json.Append(',');
                AppendJsonField(json, "error", "writeProbe requires coin or soul");
                json.Append('}');
                return;
            }

            StringBuilder trace = new StringBuilder(512);
            bool utilityOk = TryWriteViaResourceUtility(resourceType, value, out int actual, trace);
            json.Append(',');
            AppendJsonField(json, "resourceUtilityOk", utilityOk);
            json.Append(',');
            AppendJsonField(json, "resourceUtilityActual", actual);
            json.Append(',');
            AppendJsonArray(json, "trace", trace.ToString());
            bool ok = utilityOk;
            if (!utilityOk)
            {
                int directActual = resourceType == Money ? WriteMoneyDirect(value) : WriteSoulsDirect(value);
                ok = directActual != Error;
                json.Append(',');
                AppendJsonField(json, "directFallbackActual", directActual);
                json.Append(',');
                AppendJsonField(json, "directFallbackOk", directActual != Error);
            }
            json.Append(',');
            AppendJsonField(json, "ok", ok);
            json.Append('}');
        }

        private static string ResourceName(int resourceType)
        {
            switch (resourceType)
            {
                case Money:
                    return "coin";
                case Souls:
                    return "soul";
                case -1:
                    return "all";
                default:
                    return "unknown";
            }
        }

        private static void AppendTrace(StringBuilder trace, string message)
        {
            if (trace == null)
            {
                return;
            }
            if (trace.Length > 0)
            {
                trace.Append('\n');
            }
            trace.Append(message ?? "");
        }

        private static void AppendJsonField(StringBuilder json, string name, string value)
        {
            AppendJsonString(json, name);
            json.Append(':');
            AppendJsonString(json, value ?? "");
        }

        private static void AppendJsonField(StringBuilder json, string name, int value)
        {
            AppendJsonString(json, name);
            json.Append(':');
            json.Append(value);
        }

        private static void AppendJsonField(StringBuilder json, string name, bool value)
        {
            AppendJsonString(json, name);
            json.Append(':');
            json.Append(value ? "true" : "false");
        }

        private static void AppendJsonArray(StringBuilder json, string name, string newlineDelimitedValues)
        {
            AppendJsonString(json, name);
            json.Append(":[");
            if (!string.IsNullOrEmpty(newlineDelimitedValues))
            {
                string[] values = newlineDelimitedValues.Split('\n');
                for (int index = 0; index < values.Length; ++index)
                {
                    if (index != 0)
                    {
                        json.Append(',');
                    }
                    AppendJsonString(json, values[index]);
                }
            }
            json.Append(']');
        }

        private static void AppendJsonString(StringBuilder json, string value)
        {
            json.Append('"');
            if (!string.IsNullOrEmpty(value))
            {
                foreach (char ch in value)
                {
                    switch (ch)
                    {
                        case '\\':
                            json.Append("\\\\");
                            break;
                        case '"':
                            json.Append("\\\"");
                            break;
                        case '\n':
                            json.Append("\\n");
                            break;
                        case '\r':
                            json.Append("\\r");
                            break;
                        case '\t':
                            json.Append("\\t");
                            break;
                        default:
                            json.Append(ch);
                            break;
                    }
                }
            }
            json.Append('"');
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
