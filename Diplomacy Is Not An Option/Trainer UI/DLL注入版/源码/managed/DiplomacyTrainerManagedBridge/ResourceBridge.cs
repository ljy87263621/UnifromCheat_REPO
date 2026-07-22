using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text;
using Components;
using Components.SharedContainerSingletons;
using Components.Structs;
using Systems;
using Systems.GameStateSystems;
using Components.SingletonComponents;
using Components.RawComponents;
using Components.RawComponents.ResearchComponents;
using ScriptableObjectDefinitions;
using ScriptableObjectDefinitions.ConfigOverrides;
using Unity.Collections;
using Unity.Entities;
using Utility;
using Utility.EnumsStorage;
using Utility.InterfacesStorage;
using Utility.NativeContainers;

namespace DiplomacyTrainer.ManagedBridge
{
    public static class ResourceBridge
    {
        private const int Error = int.MinValue;
        private const int Food = 0;
        private const int Wood = 1;
        private const int Stone = 2;
        private const int Iron = 3;
        private const int Money = 4;
        private const int Souls = 5;
        private const int FeatureInstantBuild = 1;
        private const int FeatureInstantTrain = 2;
        private const int FeatureFreeBuildTrain = 3;
        private const int FeatureSandboxMode = 4;
        private const int ParamResourceGainMultiplier = 1;
        private const int ParamResearchSpeedMultiplier = 2;
        private const int ParamResourceCapacityMultiplier = 3;
        private const float ValueScale = 1000f;

        private static bool _originalSandboxCheatsCaptured;
        private static SandboxCheats _originalSandboxCheats;
        private static bool _originalCheatOverrideCaptured;
        private static bool _originalCheatOverrideHadValue;
        private static SandboxOverride _originalCheatOverride;
        private static bool _originalMissionTypeCaptured;
        private static MissionConfiguration.MissionType _originalMissionType;
        private static bool _originalSandboxOverrideHadValue;
        private static SandboxOverride _originalSandboxOverride;
        private static bool _instantBuildEnabled;
        private static bool _instantTrainEnabled;
        private static bool _freeBuildTrainEnabled;
        private static float _resourceGainMultiplier = 1f;
        private static float _researchSpeedMultiplier = 1f;
        private static float _resourceCapacityMultiplier = 1f;
        private static bool _resourceGainSnapshotCaptured;
        private static ResourceSnapshot _resourceGainSnapshot;
        private static bool _originalResearchSpeedCaptured;
        private static float _originalResearchSpeed = 1f;
        private static readonly Dictionary<long, PriceOverrideBackup> _priceOverrides = new Dictionary<long, PriceOverrideBackup>();
        private static readonly Dictionary<long, StorageOverrideBackup> _storageOverrides = new Dictionary<long, StorageOverrideBackup>();

        public static int ReadResource(int resourceType, int unused)
        {
            try
            {
                switch (resourceType)
                {
                    case Food:
                        return ReadResourceDirect<CurrentFood>();
                    case Wood:
                        return ReadResourceDirect<CurrentWood>();
                    case Stone:
                        return ReadResourceDirect<CurrentStone>();
                    case Iron:
                        return ReadResourceDirect<CurrentIron>();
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
                    case Food:
                        return WriteResourceDirect<CurrentFood>(value);
                    case Wood:
                        return WriteResourceDirect<CurrentWood>(value);
                    case Stone:
                        return WriteResourceDirect<CurrentStone>(value);
                    case Iron:
                        return WriteResourceDirect<CurrentIron>(value);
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

        public static string FeatureStateJson(int featureId, int unused)
        {
            try
            {
                return ManagedFeatureJson(featureId, requestedEnabled: false, set: false);
            }
            catch (Exception ex)
            {
                return FeatureExceptionJson("state", featureId, false, ex);
            }
        }

        public static string FeatureSetJson(int featureId, int enabled)
        {
            bool requestedEnabled = enabled != 0;
            try
            {
                return ManagedFeatureJson(featureId, requestedEnabled, set: true);
            }
            catch (Exception ex)
            {
                return FeatureExceptionJson("set", featureId, requestedEnabled, ex);
            }
        }

        public static string FeatureRestoreJson(int unusedFeatureId, int unused)
        {
            try
            {
                return RestoreSandboxFeaturesJson();
            }
            catch (Exception ex)
            {
                return FeatureExceptionJson("restore", 0, false, ex);
            }
        }

        public static string FeatureTickJson(int unusedFeatureId, int unused)
        {
            try
            {
                return TickManagedEffectsJson();
            }
            catch (Exception ex)
            {
                return FeatureExceptionJson("tick", 0, false, ex);
            }
        }

        public static string ParamStateJson(int paramId, int unused)
        {
            try
            {
                return ManagedParamJson(paramId, 0f, set: false);
            }
            catch (Exception ex)
            {
                return ParamExceptionJson("state", paramId, 0f, ex);
            }
        }

        public static string ParamSetJson(int paramId, int scaledValue)
        {
            float value = scaledValue / ValueScale;
            try
            {
                return ManagedParamJson(paramId, value, set: true);
            }
            catch (Exception ex)
            {
                return ParamExceptionJson("set", paramId, value, ex);
            }
        }

        public static string UnitEditorStateJson(int unusedFieldId, int unused)
        {
            try
            {
                return CurrentUnitJson();
            }
            catch (Exception ex)
            {
                return UnitEditorExceptionJson("state", 0, 0f, ex);
            }
        }

        public static string UnitEditorSetJson(int fieldId, int scaledValue)
        {
            float value = scaledValue / ValueScale;
            try
            {
                return SetCurrentUnitFieldJson(fieldId, value);
            }
            catch (Exception ex)
            {
                return UnitEditorExceptionJson("set", fieldId, value, ex);
            }
        }

        private static int ReadResourceDirect<T>()
            where T : struct, IComponentData, IUserUIResource
        {
            if (!TryCreateSingletonQuery<T>(out EntityManager manager, out EntityQuery query))
            {
                return Error;
            }

            try
            {
                manager.CompleteAllJobs();
                T current = query.GetSingleton<T>();
                return current.CurrentAmount();
            }
            finally
            {
                query.Dispose();
            }
        }

        private static int WriteResourceDirect<T>(int value)
            where T : struct, IComponentData, IUserUIResource
        {
            if (!TryCreateSingletonQuery<T>(out EntityManager manager, out EntityQuery query))
            {
                return Error;
            }

            try
            {
                manager.CompleteAllJobs();
                T current = query.GetSingleton<T>();
                int delta = value - current.CurrentAmount();
                current.IncreaseAmount(delta);
                query.SetSingleton(current);
                manager.CompleteAllJobs();
                return query.GetSingleton<T>().CurrentAmount();
            }
            finally
            {
                query.Dispose();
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

        private static void QueueUnitRelatedGameStateRefresh(EntityManager manager)
        {
            try
            {
                GameStateUpdateTasksUtility.UpdateGameState(manager, GameStateUpdateTaskType.Units);
                GameStateUpdateTasksUtility.UpdateGameState(manager, GameStateUpdateTaskType.Selection);
                GameStateUpdateTasksUtility.UpdateGameState(manager, GameStateUpdateTaskType.Health);
                GameStateUpdateTasksUtility.UpdateGameState(manager, GameStateUpdateTaskType.UI);
            }
            catch
            {
            }
        }

        private static string ManagedFeatureJson(int featureId, bool requestedEnabled, bool set)
        {
            if (featureId == FeatureSandboxMode)
            {
                return SandboxFeatureJson(featureId, requestedEnabled, set);
            }

            StringBuilder json = new StringBuilder(768);
            json.Append('{');
            AppendJsonField(json, "ok", true);
            json.Append(',');
            AppendJsonField(json, "mode", set ? "set" : "state");
            json.Append(',');
            AppendJsonField(json, "id", SandboxFeatureName(featureId));
            json.Append(',');
            AppendJsonField(json, "featureId", featureId);
            json.Append(',');
            AppendJsonField(json, "source", "managed_bridge_auto_sandbox_cheat_proxy");
            json.Append(',');
            AppendJsonField(json, "requestedEnabled", requestedEnabled);

            if (!IsKnownSandboxFeature(featureId))
            {
                AppendSandboxFeatureResult(json, false, false, false, false, false, "unknown_feature", "unknown", false);
                json.Append('}');
                return json.ToString();
            }

            if (!TryGetCurrentSettings(out SandboxCheatsSystem system, out CurrentSettingsSingleton settings))
            {
                AppendSandboxFeatureResult(json, false, false, false, false, false, "current_settings_unavailable", "unknown", false);
                json.Append(',');
                AppendJsonField(json, "nativeCheatProxy", true);
                json.Append(',');
                AppendJsonField(json, "autoSandboxMode", true);
                json.Append(',');
                AppendJsonField(json, "missionTypeGateBypassed", false);
                json.Append('}');
                return json.ToString();
            }

            EntityManager manager = system.EntityManager;
            manager.CompleteAllJobs();
            ReadSandboxState(settings, out bool sandbox, out bool hasSandboxOverride, out string missionType);
            SyncSemanticFeaturesFromSandboxCheats(settings);
            bool enabled = sandbox
                && hasSandboxOverride
                && SandboxFeatureEnabled(settings.sandboxOverride.Value.cheats, featureId);
            bool applied = false;
            string reason = "state";
            int affected = 0;
            bool available = settings.missionConfiguration != null;
            if (available)
            {
                if (set)
                {
                    bool preparedSandbox = false;
                    if (requestedEnabled)
                    {
                        string sandboxModeReason;
                        preparedSandbox = SetSandboxMode(settings, manager, true, out sandboxModeReason);
                        ReadSandboxState(settings, out sandbox, out hasSandboxOverride, out missionType);
                        if (!sandbox || !hasSandboxOverride)
                        {
                            available = false;
                            reason = "auto_sandbox_failed:" + sandboxModeReason;
                        }
                        else
                        {
                            reason = preparedSandbox ? "auto_sandbox_ready" : sandboxModeReason;
                        }
                    }
                    else if (!hasSandboxOverride)
                    {
                        reason = "sandbox_override_missing";
                    }

                    if (available && hasSandboxOverride)
                    {
                        SandboxOverride sandboxOverride = settings.sandboxOverride.Value;
                        if (!_originalSandboxCheatsCaptured)
                        {
                            _originalSandboxCheats = sandboxOverride.cheats;
                            _originalSandboxCheatsCaptured = true;
                        }
                        SetSandboxFeature(ref sandboxOverride.cheats, featureId, requestedEnabled);
                        settings.sandboxOverride = sandboxOverride;
                        GameState.Settings = settings;
                        SyncSemanticFeaturesFromSandboxCheats(settings);
                        ReadSandboxState(settings, out sandbox, out hasSandboxOverride, out missionType);
                        enabled = sandbox
                            && hasSandboxOverride
                            && SandboxFeatureEnabled(settings.sandboxOverride.Value.cheats, featureId);
                        applied = enabled == requestedEnabled;
                        reason = applied
                            ? (requestedEnabled
                                ? (preparedSandbox ? "auto_sandbox_applied" : "applied_native_sandbox_cheat_proxy")
                                : "applied_native_sandbox_cheat_proxy")
                            : "value_not_retained";

                        if (applied && !requestedEnabled && _originalMissionTypeCaptured)
                        {
                            bool anyManagedCheatEnabled = hasSandboxOverride
                                && AnyManagedSandboxFeatureEnabled(settings.sandboxOverride.Value.cheats);
                            if (!anyManagedCheatEnabled)
                            {
                                string restoreReason;
                                bool restored = SetSandboxMode(settings, manager, false, out restoreReason);
                                ReadSandboxState(settings, out sandbox, out hasSandboxOverride, out missionType);
                                enabled = sandbox
                                    && hasSandboxOverride
                                    && SandboxFeatureEnabled(settings.sandboxOverride.Value.cheats, featureId);
                                reason = restored || restoreReason == "restored_to_original_sandbox"
                                    ? "restored_auto_sandbox"
                                    : restoreReason;
                            }
                        }
                    }
                    else if (available && !requestedEnabled && !enabled)
                    {
                        applied = true;
                        reason = "already_disabled";
                    }
                }
                else if (enabled)
                {
                    reason = "active_auto_sandbox_cheat_proxy";
                }

                if (available && (enabled || set))
                {
                    affected = ApplyManagedEffects(manager, featureId);
                    if (featureId == FeatureFreeBuildTrain && !requestedEnabled)
                    {
                        affected += RestorePriceOverrides(manager);
                    }
                    QueueResourceRelatedGameStateRefresh(manager);
                    manager.CompleteAllJobs();
                }
            }

            ReadSandboxState(settings, out sandbox, out hasSandboxOverride, out missionType);
            enabled = sandbox
                && hasSandboxOverride
                && SandboxFeatureEnabled(settings.sandboxOverride.Value.cheats, featureId);
            AppendSandboxFeatureResult(
                json,
                available: available,
                enabled: enabled,
                applied: applied,
                sandbox: sandbox,
                hasSandboxOverride: hasSandboxOverride,
                reason: reason,
                missionType: missionType,
                originalCaptured: _originalSandboxCheatsCaptured || _originalCheatOverrideCaptured || _priceOverrides.Count > 0);
            json.Append(',');
            AppendJsonField(json, "affected", affected);
            json.Append(',');
            AppendJsonField(json, "nativeCheatProxy", true);
            json.Append(',');
            AppendJsonField(json, "autoSandboxMode", true);
            json.Append(',');
            AppendJsonField(json, "missionTypeGateBypassed", false);
            json.Append('}');
            return json.ToString();
        }

        private static string TickManagedEffectsJson()
        {
            StringBuilder json = new StringBuilder(512);
            json.Append('{');
            AppendJsonField(json, "ok", true);
            json.Append(',');
            AppendJsonField(json, "mode", "tick");
            json.Append(',');
            AppendJsonField(json, "source", "managed_bridge_semantic_ecs");

            if (!TryFindEntityManager(out EntityManager manager))
            {
                json.Append(',');
                AppendJsonField(json, "applied", false);
                json.Append(',');
                AppendJsonField(json, "reason", "entity_manager_unavailable");
                json.Append('}');
                return json.ToString();
            }

            manager.CompleteAllJobs();
            int affected = ApplyManagedEffects(manager, 0);
            QueueResourceRelatedGameStateRefresh(manager);
            manager.CompleteAllJobs();
            json.Append(',');
            AppendJsonField(json, "applied", affected > 0);
            json.Append(',');
            AppendJsonField(json, "reason", affected > 0 ? "applied_semantic_ecs" : "state");
            json.Append(',');
            AppendJsonField(json, "affected", affected);
            json.Append(',');
            AppendJsonField(json, "instantBuild", _instantBuildEnabled);
            json.Append(',');
            AppendJsonField(json, "instantTrain", _instantTrainEnabled);
            json.Append(',');
            AppendJsonField(json, "freeBuildTrain", _freeBuildTrainEnabled);
            json.Append('}');
            return json.ToString();
        }

        private static int ApplyManagedEffects(EntityManager manager, int onlyFeatureId)
        {
            int affected = 0;
            if (_instantTrainEnabled && (onlyFeatureId == 0 || onlyFeatureId == FeatureInstantTrain))
            {
                affected += ApplyInstantTrain(manager);
            }
            if (_instantBuildEnabled && (onlyFeatureId == 0 || onlyFeatureId == FeatureInstantBuild))
            {
                affected += ApplyInstantBuild(manager);
            }
            if (_freeBuildTrainEnabled && (onlyFeatureId == 0 || onlyFeatureId == FeatureFreeBuildTrain))
            {
                affected += ApplyFreeBuildTrain(manager);
            }
            if (_resourceGainMultiplier > 1f && onlyFeatureId == 0)
            {
                affected += ApplyResourceGainMultiplier();
            }
            if (_researchSpeedMultiplier >= 1f && onlyFeatureId == 0)
            {
                affected += ApplyResearchSpeedMultiplier(manager);
            }
            if (_resourceCapacityMultiplier >= 1f && onlyFeatureId == 0)
            {
                affected += ApplyResourceCapacityMultiplier(manager);
            }
            return affected;
        }

        private static int ApplyInstantTrain(EntityManager manager)
        {
            EntityQuery query = default;
            try
            {
                query = manager.CreateEntityQuery(ComponentType.ReadWrite<UnitTrainingProcess>());
                NativeArray<Entity> entities = query.ToEntityArray(Allocator.Temp);
                int affected = 0;
                try
                {
                    for (int entityIndex = 0; entityIndex < entities.Length; entityIndex++)
                    {
                        Entity entity = entities[entityIndex];
                        if (!manager.HasComponent<UnitTrainingProcess>(entity))
                        {
                            continue;
                        }
                        DynamicBuffer<UnitTrainingProcess> buffer = manager.GetBuffer<UnitTrainingProcess>(entity);
                        for (int index = 0; index < buffer.Length; index++)
                        {
                            UnitTrainingProcess process = buffer[index];
                            if (process.TimeToTrainingEnd > 0f)
                            {
                                process.TimeToTrainingEnd = 0f;
                                buffer[index] = process;
                                affected++;
                            }
                        }
                        if (manager.HasComponent<Progress>(entity))
                        {
                            Progress progress = manager.GetComponentData<Progress>(entity);
                            progress.Value = 1f;
                            manager.SetComponentData(entity, progress);
                        }
                    }
                }
                finally
                {
                    entities.Dispose();
                }
                return affected;
            }
            catch
            {
                return 0;
            }
            finally
            {
                if (query != default)
                {
                    query.Dispose();
                }
            }
        }

        private static int ApplyInstantBuild(EntityManager manager)
        {
            EntityQuery query = default;
            try
            {
                query = manager.CreateEntityQuery(
                    ComponentType.ReadWrite<ConstructionWorkCollector>(),
                    ComponentType.ReadOnly<InConstruction>());
                NativeArray<Entity> entities = query.ToEntityArray(Allocator.Temp);
                int affected = 0;
                try
                {
                    for (int index = 0; index < entities.Length; index++)
                    {
                        Entity entity = entities[index];
                        if (manager.HasComponent<InRepair>(entity))
                        {
                            continue;
                        }
                        ConstructionWorkCollector collector = manager.GetComponentData<ConstructionWorkCollector>(entity);
                        float required = collector.WorkAmountRequired;
                        if (required <= 0f)
                        {
                            required = collector.WorkAmountDone;
                        }
                        bool changed = collector.WorkAmountDone < required || !collector.IsBitSet(ConstructionState.Done);
                        collector.WorkAmountDone = required;
                        collector.SetBit(ConstructionState.Started);
                        collector.SetBit(ConstructionState.InProgress);
                        collector.SetBit(ConstructionState.Done);
                        manager.SetComponentData(entity, collector);
                        if (manager.HasComponent<Progress>(entity))
                        {
                            Progress progress = manager.GetComponentData<Progress>(entity);
                            progress.Value = 1f;
                            manager.SetComponentData(entity, progress);
                        }
                        if (changed)
                        {
                            affected++;
                        }
                    }
                }
                finally
                {
                    entities.Dispose();
                }
                return affected;
            }
            catch
            {
                return 0;
            }
            finally
            {
                if (query != default)
                {
                    query.Dispose();
                }
            }
        }

        private static int ApplyFreeBuildTrain(EntityManager manager)
        {
            EntityQuery query = default;
            try
            {
                query = manager.CreateEntityQuery(ComponentType.ReadWrite<PriceBase>());
                NativeArray<Entity> entities = query.ToEntityArray(Allocator.Temp);
                int affected = 0;
                try
                {
                    for (int index = 0; index < entities.Length; index++)
                    {
                        Entity entity = entities[index];
                        long key = EntityKey(entity);
                        PriceBase price = manager.GetComponentData<PriceBase>(entity);
                        if (!_priceOverrides.ContainsKey(key))
                        {
                            _priceOverrides[key] = new PriceOverrideBackup
                            {
                                Entity = entity,
                                Original = price.GetBlobForOverride()
                            };
                        }

                        PriceBaseData data = price.Value();
                        PriceBaseData free = data;
                        free.foodPrice = 0;
                        free.woodPrice = 0;
                        free.stonePrice = 0;
                        free.ironPrice = 0;
                        free.moneyPrice = 0;
                        free.soulsPrice = 0;
                        free.bonesPrice = 0;
                        free.spiritPrice = 0;
                        free.deathMetalPrice = 0;
                        if (!free.Equals(data))
                        {
                            price.SetBlobForOverride(BlobConstructor.ConstructSharedImmutableData(free));
                            manager.SetComponentData(entity, price);
                            affected++;
                        }
                    }
                }
                finally
                {
                    entities.Dispose();
                }
                return affected;
            }
            catch
            {
                return 0;
            }
            finally
            {
                if (query != default)
                {
                    query.Dispose();
                }
            }
        }

        private static int RestorePriceOverrides(EntityManager manager)
        {
            int restored = 0;
            foreach (PriceOverrideBackup backup in _priceOverrides.Values)
            {
                if (!manager.Exists(backup.Entity) || !manager.HasComponent<PriceBase>(backup.Entity))
                {
                    continue;
                }
                PriceBase price = manager.GetComponentData<PriceBase>(backup.Entity);
                price.SetBlobForOverride(backup.Original);
                manager.SetComponentData(backup.Entity, price);
                restored++;
            }
            _priceOverrides.Clear();
            return restored;
        }

        private static int ApplyResourceGainMultiplier()
        {
            ResourceSnapshot current = ResourceSnapshot.Capture();
            if (!_resourceGainSnapshotCaptured)
            {
                _resourceGainSnapshot = current;
                _resourceGainSnapshotCaptured = true;
                return 0;
            }

            int affected = 0;
            affected += ScalePositiveResourceDelta(Food, _resourceGainSnapshot.Food, current.Food);
            affected += ScalePositiveResourceDelta(Wood, _resourceGainSnapshot.Wood, current.Wood);
            affected += ScalePositiveResourceDelta(Stone, _resourceGainSnapshot.Stone, current.Stone);
            affected += ScalePositiveResourceDelta(Iron, _resourceGainSnapshot.Iron, current.Iron);
            affected += ScalePositiveResourceDelta(Money, _resourceGainSnapshot.Money, current.Money);
            affected += ScalePositiveResourceDelta(Souls, _resourceGainSnapshot.Souls, current.Souls);
            _resourceGainSnapshot = ResourceSnapshot.Capture();
            return affected;
        }

        private static int ScalePositiveResourceDelta(int resourceType, int previous, int current)
        {
            int delta = current - previous;
            if (delta <= 0 || _resourceGainMultiplier <= 1f)
            {
                return 0;
            }

            int bonus = (int)Math.Round(delta * (_resourceGainMultiplier - 1f));
            if (bonus <= 0)
            {
                return 0;
            }

            int target = current > int.MaxValue - bonus ? int.MaxValue : current + bonus;
            int actual = WriteResource(resourceType, target);
            return actual == Error ? 0 : 1;
        }

        private static int ApplyResearchSpeedMultiplier(EntityManager manager)
        {
            if (!TryGetResearchContainer(manager, out ResearchContainer container))
            {
                return 0;
            }
            if (!container.ResearchSpeed.IsCreated)
            {
                return 0;
            }
            if (!_originalResearchSpeedCaptured)
            {
                _originalResearchSpeed = container.ResearchSpeed.Value;
                _originalResearchSpeedCaptured = true;
            }
            if (_researchSpeedMultiplier <= 1f)
            {
                if (Math.Abs(container.ResearchSpeed.Value - _originalResearchSpeed) <= 0.0001f)
                {
                    return 0;
                }
                container.ResearchSpeed.Value = _originalResearchSpeed;
                return 1;
            }
            float target = _originalResearchSpeed * Math.Max(1f, _researchSpeedMultiplier);
            if (Math.Abs(container.ResearchSpeed.Value - target) <= 0.0001f)
            {
                return 0;
            }
            container.ResearchSpeed.Value = target;
            return 1;
        }

        private static int ApplyResourceCapacityMultiplier(EntityManager manager)
        {
            if (_resourceCapacityMultiplier <= 1f)
            {
                return RestoreStorageOverrides(manager);
            }

            EntityQuery query = default;
            try
            {
                query = manager.CreateEntityQuery(ComponentType.ReadWrite<StorageBase>());
                NativeArray<Entity> entities = query.ToEntityArray(Allocator.Temp);
                int affected = 0;
                try
                {
                    for (int index = 0; index < entities.Length; index++)
                    {
                        Entity entity = entities[index];
                        long key = EntityKey(entity);
                        StorageBase storage = manager.GetComponentData<StorageBase>(entity);
                        if (!_storageOverrides.TryGetValue(key, out StorageOverrideBackup backup))
                        {
                            backup = new StorageOverrideBackup
                            {
                                Entity = entity,
                                Original = storage.value
                            };
                            _storageOverrides[key] = backup;
                        }
                        StorageBaseData data = backup.Original.Value;
                        StorageBaseData modified = data;
                        modified.foodCapacity = ScaleInt(data.foodCapacity, _resourceCapacityMultiplier);
                        modified.woodStoneIronCapacity = ScaleInt(data.woodStoneIronCapacity, _resourceCapacityMultiplier);
                        modified.corpseCapacity = ScaleInt(data.corpseCapacity, _resourceCapacityMultiplier);
                        modified.bonesCapacity = ScaleInt(data.bonesCapacity, _resourceCapacityMultiplier);
                        modified.spiritCapacity = ScaleInt(data.spiritCapacity, _resourceCapacityMultiplier);
                        modified.deathMetalCapacity = ScaleInt(data.deathMetalCapacity, _resourceCapacityMultiplier);
                        storage.value = BlobConstructor.ConstructSharedImmutableData(modified);
                        manager.SetComponentData(entity, storage);
                        affected++;
                    }
                }
                finally
                {
                    entities.Dispose();
                }
                return affected;
            }
            catch
            {
                return 0;
            }
            finally
            {
                if (query != default)
                {
                    query.Dispose();
                }
            }
        }

        private static int RestoreStorageOverrides(EntityManager manager)
        {
            int restored = 0;
            foreach (StorageOverrideBackup backup in _storageOverrides.Values)
            {
                if (!manager.Exists(backup.Entity) || !manager.HasComponent<StorageBase>(backup.Entity))
                {
                    continue;
                }
                StorageBase storage = manager.GetComponentData<StorageBase>(backup.Entity);
                storage.value = backup.Original;
                manager.SetComponentData(backup.Entity, storage);
                restored++;
            }
            _storageOverrides.Clear();
            return restored;
        }

        private static int ScaleInt(int value, float multiplier)
        {
            if (value <= 0)
            {
                return value;
            }
            double scaled = Math.Round(value * multiplier);
            if (scaled > int.MaxValue)
            {
                return int.MaxValue;
            }
            return Math.Max(value, (int)scaled);
        }

        private static bool TryGetResearchContainer(EntityManager manager, out ResearchContainer container)
        {
            container = default;
            EntityQuery query = default;
            try
            {
                query = manager.CreateEntityQuery(ComponentType.ReadOnly<ResearchContainerSingleton>());
                if (query.CalculateEntityCount() != 1)
                {
                    return false;
                }
                ResearchContainerSingleton singleton = query.GetSingleton<ResearchContainerSingleton>();
                if (singleton == null)
                {
                    return false;
                }
                container = singleton.Container;
                return true;
            }
            catch
            {
                container = default;
                return false;
            }
            finally
            {
                if (query != default)
                {
                    query.Dispose();
                }
            }
        }

        private static string ManagedParamJson(int paramId, float requestedValue, bool set)
        {
            StringBuilder json = new StringBuilder(512);
            json.Append('{');
            AppendJsonField(json, "ok", true);
            json.Append(',');
            AppendJsonField(json, "mode", set ? "set" : "state");
            json.Append(',');
            AppendJsonField(json, "id", ParamName(paramId));
            json.Append(',');
            AppendJsonField(json, "paramId", paramId);
            json.Append(',');
            AppendJsonField(json, "source", "managed_bridge_semantic_ecs");

            if (!IsKnownParam(paramId))
            {
                AppendParamResult(json, 0f, false, false, "unknown_param", 0);
                json.Append('}');
                return json.ToString();
            }

            if (set)
            {
                SetParamValue(paramId, Math.Max(1f, requestedValue));
            }

            bool available = TryFindEntityManager(out EntityManager manager);
            int affected = 0;
            string reason = "state";
            bool applied = false;
            if (!available)
            {
                reason = "entity_manager_unavailable";
            }
            else
            {
                manager.CompleteAllJobs();
                if (paramId == ParamResearchSpeedMultiplier)
                {
                    affected = ApplyResearchSpeedMultiplier(manager);
                    applied = true;
                    reason = affected > 0 || CurrentParamValue(paramId) == 1f ? "applied" : "retained";
                }
                else if (paramId == ParamResourceCapacityMultiplier)
                {
                    affected = ApplyResourceCapacityMultiplier(manager);
                    applied = true;
                    reason = affected > 0 || CurrentParamValue(paramId) == 1f ? "applied" : "retained";
                }
                else if (paramId == ParamResourceGainMultiplier)
                {
                    _resourceGainSnapshot = ResourceSnapshot.Capture();
                    _resourceGainSnapshotCaptured = true;
                    applied = true;
                    reason = "applied_via_positive_delta_compensation";
                }
                QueueResourceRelatedGameStateRefresh(manager);
                manager.CompleteAllJobs();
            }

            AppendParamResult(json, CurrentParamValue(paramId), available, applied, reason, affected);
            json.Append('}');
            return json.ToString();
        }

        private static void AppendParamResult(StringBuilder json, float value, bool available, bool applied, string reason, int affected)
        {
            json.Append(',');
            AppendJsonField(json, "available", available);
            json.Append(',');
            AppendJsonField(json, "value", value);
            json.Append(',');
            AppendJsonField(json, "applied", applied);
            json.Append(',');
            AppendJsonField(json, "reason", reason);
            json.Append(',');
            AppendJsonField(json, "affected", affected);
        }

        private static bool SemanticFeatureEnabled(int featureId)
        {
            switch (featureId)
            {
                case FeatureInstantBuild:
                    return _instantBuildEnabled;
                case FeatureInstantTrain:
                    return _instantTrainEnabled;
                case FeatureFreeBuildTrain:
                    return _freeBuildTrainEnabled;
                default:
                    return false;
            }
        }

        private static void SetSemanticFeature(int featureId, bool enabled)
        {
            switch (featureId)
            {
                case FeatureInstantBuild:
                    _instantBuildEnabled = enabled;
                    break;
                case FeatureInstantTrain:
                    _instantTrainEnabled = enabled;
                    break;
                case FeatureFreeBuildTrain:
                    _freeBuildTrainEnabled = enabled;
                    break;
            }
        }

        private static string ParamName(int paramId)
        {
            switch (paramId)
            {
                case ParamResourceGainMultiplier:
                    return "resource_gain_multiplier";
                case ParamResearchSpeedMultiplier:
                    return "research_speed_multiplier";
                case ParamResourceCapacityMultiplier:
                    return "resource_capacity_multiplier";
                default:
                    return "unknown";
            }
        }

        private static bool IsKnownParam(int paramId)
        {
            return paramId == ParamResourceGainMultiplier
                || paramId == ParamResearchSpeedMultiplier
                || paramId == ParamResourceCapacityMultiplier;
        }

        private static float CurrentParamValue(int paramId)
        {
            switch (paramId)
            {
                case ParamResourceGainMultiplier:
                    return _resourceGainMultiplier;
                case ParamResearchSpeedMultiplier:
                    return _researchSpeedMultiplier;
                case ParamResourceCapacityMultiplier:
                    return _resourceCapacityMultiplier;
                default:
                    return 0f;
            }
        }

        private static void SetParamValue(int paramId, float value)
        {
            switch (paramId)
            {
                case ParamResourceGainMultiplier:
                    _resourceGainMultiplier = value;
                    break;
                case ParamResearchSpeedMultiplier:
                    _researchSpeedMultiplier = value;
                    break;
                case ParamResourceCapacityMultiplier:
                    _resourceCapacityMultiplier = value;
                    break;
            }
        }

        private static string CurrentMissionTypeName()
        {
            try
            {
                if (TryGetCurrentSettings(out _, out CurrentSettingsSingleton settings) && settings.missionConfiguration != null)
                {
                    return settings.missionConfiguration.type.ToString();
                }
            }
            catch
            {
            }
            return "unknown";
        }

        private static bool CurrentHasSandboxOverride()
        {
            try
            {
                return TryGetCurrentSettings(out _, out CurrentSettingsSingleton settings) && settings.sandboxOverride.HasValue;
            }
            catch
            {
                return false;
            }
        }

        private static string CurrentUnitJson()
        {
            StringBuilder json = new StringBuilder(2048);
            json.Append('{');
            AppendJsonField(json, "ok", true);
            json.Append(',');
            AppendJsonField(json, "mode", "state");
            json.Append(',');
            AppendJsonField(json, "source", "managed_bridge_selected_unit");
            json.Append(',');
            AppendJsonField(json, "selectionCount", SafeSelectedCount());
            json.Append(',');
            AppendJsonField(json, "unitCount", GameState.SelectionCommonState.unitsSelectedCount);
            json.Append(',');
            AppendJsonField(json, "selectionType", GameState.SelectionCommonState.selectionType.ToString());

            if (!TryFindEntityManager(out EntityManager manager))
            {
                json.Append(',');
                AppendJsonField(json, "available", false);
                json.Append(',');
                AppendJsonField(json, "reason", "entity_manager_unavailable");
                json.Append(',');
                AppendUnitFieldsArray(json, default, default, default, default, false, false, false, false);
                json.Append('}');
                return json.ToString();
            }

            manager.CompleteAllJobs();
            if (!TryGetCurrentSelectedUnitEntity(manager, out Entity entity))
            {
                json.Append(',');
                AppendJsonField(json, "available", false);
                json.Append(',');
                AppendJsonField(json, "reason", "selected_unit_unavailable");
                json.Append(',');
                AppendUnitFieldsArray(json, default, default, default, default, false, false, false, false);
                json.Append('}');
                return json.ToString();
            }

            bool hasHealth = manager.HasComponent<Health>(entity);
            Health health = hasHealth ? manager.GetComponentData<Health>(entity) : default;
            bool hasHealthBase = TryReadEffectiveHealthBaseData(manager, entity, out HealthBaseData healthBase);
            bool hasUnitBase = TryReadEffectiveUnitBaseData(manager, entity, out UnitBaseData unitBase);
            bool hasAgentBase = TryReadEffectiveNavigationData(manager, entity, out NavigationAgentBaseData navigation);

            json.Append(',');
            AppendJsonField(json, "available", true);
            json.Append(',');
            AppendJsonField(json, "reason", "selected_unit");
            json.Append(',');
            AppendJsonField(json, "entityIndex", entity.Index);
            json.Append(',');
            AppendJsonField(json, "entityVersion", entity.Version);
            json.Append(',');
            AppendJsonField(json, "objectId", manager.HasComponent<ObjectId>(entity) ? manager.GetComponentData<ObjectId>(entity).value : GameState.SelectionCommonState.id);
            json.Append(',');
            AppendJsonField(json, "progress", GameState.SelectionCommonState.progress);
            json.Append(',');
            AppendJsonField(json, "hasProgress", GameState.SelectionCommonState.hasProgress);
            json.Append(',');
            AppendUnitFieldsArray(json, health, healthBase, unitBase, navigation, hasHealth, hasHealthBase, hasUnitBase, hasAgentBase);
            json.Append('}');
            return json.ToString();
        }

        private static string SetCurrentUnitFieldJson(int fieldId, float value)
        {
            StringBuilder json = new StringBuilder(768);
            json.Append('{');
            AppendJsonField(json, "ok", true);
            json.Append(',');
            AppendJsonField(json, "mode", "set");
            json.Append(',');
            AppendJsonField(json, "source", "managed_bridge_selected_unit");
            json.Append(',');
            AppendJsonField(json, "fieldId", fieldId);
            json.Append(',');
            AppendJsonField(json, "field", UnitFieldName(fieldId));
            json.Append(',');
            AppendJsonField(json, "requestedValue", value);

            if (!TryFindEntityManager(out EntityManager manager))
            {
                json.Append(',');
                AppendJsonField(json, "applied", false);
                json.Append(',');
                AppendJsonField(json, "reason", "entity_manager_unavailable");
                json.Append('}');
                return json.ToString();
            }

            manager.CompleteAllJobs();
            if (!TryGetCurrentSelectedUnitEntity(manager, out Entity entity))
            {
                json.Append(',');
                AppendJsonField(json, "applied", false);
                json.Append(',');
                AppendJsonField(json, "reason", "selected_unit_unavailable");
                json.Append('}');
                return json.ToString();
            }

            bool applied = SetUnitField(manager, entity, fieldId, Math.Max(0f, value), out string reason);
            QueueUnitRelatedGameStateRefresh(manager);
            manager.CompleteAllJobs();
            json.Append(',');
            AppendJsonField(json, "applied", applied);
            json.Append(',');
            AppendJsonField(json, "reason", reason);
            json.Append(',');
            AppendJsonField(json, "entityIndex", entity.Index);
            json.Append(',');
            AppendJsonField(json, "entityVersion", entity.Version);
            json.Append('}');
            return json.ToString();
        }

        private static bool SetUnitField(EntityManager manager, Entity entity, int fieldId, float value, out string reason)
        {
            reason = "applied";
            switch (fieldId)
            {
                case 1:
                    if (!manager.HasComponent<Health>(entity))
                    {
                        reason = "health_component_missing";
                        return false;
                    }
                    Health health = manager.GetComponentData<Health>(entity);
                    health.currentHealth = value;
                    manager.SetComponentData(entity, health);
                    return true;
                case 2:
                    if (TryGetResearchAffectEntity(manager, entity, out Entity healthAffect)
                        && manager.HasComponent<ResearchHealthAffectData>(healthAffect))
                    {
                        ResearchHealthAffectData researchHealth = manager.GetComponentData<ResearchHealthAffectData>(healthAffect);
                        HealthBaseData researchHealthData = researchHealth.value;
                        researchHealthData.maxHealth = value;
                        researchHealth.value = researchHealthData;
                        manager.SetComponentData(healthAffect, researchHealth);
                        ClampCurrentHealthToMax(manager, entity, value);
                        reason = "applied_research_affect";
                        return true;
                    }
                    if (!manager.HasComponent<HealthBase>(entity))
                    {
                        reason = "health_base_component_missing";
                        return false;
                    }
                    HealthBase healthBase = manager.GetComponentData<HealthBase>(entity);
                    HealthBaseData healthData = healthBase.GetData();
                    healthData.maxHealth = value;
                    healthBase.value = BlobConstructor.ConstructSharedImmutableData(healthData);
                    manager.SetComponentData(entity, healthBase);
                    ClampCurrentHealthToMax(manager, entity, value);
                    return true;
                case 3:
                    return SetUnitBaseField(manager, entity, fieldId, value, out reason);
                case 4:
                    return SetUnitBaseField(manager, entity, fieldId, value, out reason);
                case 5:
                    return SetUnitBaseField(manager, entity, fieldId, value, out reason);
                case 6:
                    return SetUnitBaseField(manager, entity, fieldId, value, out reason);
                case 7:
                    return SetUnitBaseField(manager, entity, fieldId, value, out reason);
                case 8:
                    return SetNavigationField(manager, entity, fieldId, value, out reason);
                case 9:
                    return SetNavigationField(manager, entity, fieldId, value, out reason);
                case 10:
                    return SetNavigationField(manager, entity, fieldId, value, out reason);
                default:
                    reason = "unknown_field";
                    return false;
            }
        }

        private static bool SetUnitBaseField(EntityManager manager, Entity entity, int fieldId, float value, out string reason)
        {
            reason = "applied";
            if (TryGetResearchAffectEntity(manager, entity, out Entity unitAffect)
                && manager.HasComponent<ResearchUnitAffectData>(unitAffect))
            {
                ResearchUnitAffectData researchUnit = manager.GetComponentData<ResearchUnitAffectData>(unitAffect);
                UnitBaseData researchUnitData = researchUnit.value;
                if (!TrySetUnitBaseDataField(ref researchUnitData, fieldId, value, out reason))
                {
                    return false;
                }
                researchUnit.value = researchUnitData;
                manager.SetComponentData(unitAffect, researchUnit);
                reason = "applied_research_affect";
                return true;
            }
            if (!manager.HasComponent<UnitBase>(entity))
            {
                reason = "unit_base_component_missing";
                return false;
            }
            UnitBase unitBase = manager.GetComponentData<UnitBase>(entity);
            UnitBaseData data = unitBase.GetData();
            if (!TrySetUnitBaseDataField(ref data, fieldId, value, out reason))
            {
                return false;
            }
            unitBase.value = BlobConstructor.ConstructSharedImmutableData(data);
            manager.SetComponentData(entity, unitBase);
            return true;
        }

        private static bool TrySetUnitBaseDataField(ref UnitBaseData data, int fieldId, float value, out string reason)
        {
            reason = "applied";
            switch (fieldId)
            {
                case 3:
                    data.damage = value;
                    break;
                case 4:
                    data.attackRate = value;
                    break;
                case 5:
                    data.minAttackRange = value;
                    break;
                case 6:
                    data.maxAttackRange = value;
                    break;
                case 7:
                    data.maxTargetSearchRange = value;
                    break;
                default:
                    reason = "unknown_unit_base_field";
                    return false;
            }
            return true;
        }

        private static bool SetNavigationField(EntityManager manager, Entity entity, int fieldId, float value, out string reason)
        {
            reason = "applied";
            if (TryGetResearchAffectEntity(manager, entity, out Entity navigationAffect)
                && manager.HasComponent<ResearchNavigationAgentAffectData>(navigationAffect))
            {
                ResearchNavigationAgentAffectData researchNavigation = manager.GetComponentData<ResearchNavigationAgentAffectData>(navigationAffect);
                NavigationAgentBaseData researchNavigationData = researchNavigation.value;
                if (!TrySetNavigationDataField(ref researchNavigationData, fieldId, value, out reason))
                {
                    return false;
                }
                researchNavigation.value = researchNavigationData;
                manager.SetComponentData(navigationAffect, researchNavigation);
                reason = "applied_research_affect";
                return true;
            }
            if (!manager.HasComponent<Navigation.AgentBase>(entity))
            {
                reason = "navigation_agent_base_component_missing";
                return false;
            }
            Navigation.AgentBase agentBase = manager.GetComponentData<Navigation.AgentBase>(entity);
            NavigationAgentBaseData data = agentBase.GetData();
            if (!TrySetNavigationDataField(ref data, fieldId, value, out reason))
            {
                return false;
            }
            agentBase.value = BlobConstructor.ConstructSharedImmutableData(data);
            manager.SetComponentData(entity, agentBase);
            return true;
        }

        private static bool TrySetNavigationDataField(ref NavigationAgentBaseData data, int fieldId, float value, out string reason)
        {
            reason = "applied";
            switch (fieldId)
            {
                case 8:
                    data.speed = value;
                    break;
                case 9:
                    data.rotationSpeed = value;
                    break;
                case 10:
                    data.acceleration = value;
                    break;
                default:
                    reason = "unknown_navigation_field";
                    return false;
            }
            return true;
        }

        private static bool TryGetResearchAffectEntity(EntityManager manager, Entity entity, out Entity affect)
        {
            affect = Entity.Null;
            if (!manager.HasComponent<ResearchAffectedData>(entity))
            {
                return false;
            }

            ResearchAffectedData data = manager.GetComponentData<ResearchAffectedData>(entity);
            if (data.affect == Entity.Null || !manager.Exists(data.affect))
            {
                return false;
            }

            affect = data.affect;
            return true;
        }

        private static bool TryReadEffectiveHealthBaseData(EntityManager manager, Entity entity, out HealthBaseData data)
        {
            if (TryGetResearchAffectEntity(manager, entity, out Entity affect)
                && manager.HasComponent<ResearchHealthAffectData>(affect))
            {
                data = manager.GetComponentData<ResearchHealthAffectData>(affect).value;
                return true;
            }
            if (manager.HasComponent<HealthBase>(entity))
            {
                data = manager.GetComponentData<HealthBase>(entity).GetData();
                return true;
            }
            data = default;
            return false;
        }

        private static bool TryReadEffectiveUnitBaseData(EntityManager manager, Entity entity, out UnitBaseData data)
        {
            if (TryGetResearchAffectEntity(manager, entity, out Entity affect)
                && manager.HasComponent<ResearchUnitAffectData>(affect))
            {
                data = manager.GetComponentData<ResearchUnitAffectData>(affect).value;
                return true;
            }
            if (manager.HasComponent<UnitBase>(entity))
            {
                data = manager.GetComponentData<UnitBase>(entity).GetData();
                return true;
            }
            data = default;
            return false;
        }

        private static bool TryReadEffectiveNavigationData(EntityManager manager, Entity entity, out NavigationAgentBaseData data)
        {
            if (TryGetResearchAffectEntity(manager, entity, out Entity affect)
                && manager.HasComponent<ResearchNavigationAgentAffectData>(affect))
            {
                data = manager.GetComponentData<ResearchNavigationAgentAffectData>(affect).value;
                return true;
            }
            if (manager.HasComponent<Navigation.AgentBase>(entity))
            {
                data = manager.GetComponentData<Navigation.AgentBase>(entity).GetData();
                return true;
            }
            data = default;
            return false;
        }

        private static void ClampCurrentHealthToMax(EntityManager manager, Entity entity, float maxHealth)
        {
            if (!manager.HasComponent<Health>(entity))
            {
                return;
            }

            Health current = manager.GetComponentData<Health>(entity);
            if (current.currentHealth > maxHealth)
            {
                current.currentHealth = maxHealth;
                manager.SetComponentData(entity, current);
            }
        }

        private static void AppendUnitFieldsArray(
            StringBuilder json,
            Health health,
            HealthBaseData healthBase,
            UnitBaseData unitBase,
            NavigationAgentBaseData navigation,
            bool hasHealth,
            bool hasHealthBase,
            bool hasUnitBase,
            bool hasAgentBase)
        {
            json.Append("\"fields\":[");
            AppendUnitField(json, 1, "current_health", "Current health", hasHealth ? health.currentHealth : 0f, hasHealth, true);
            json.Append(',');
            AppendUnitField(json, 2, "max_health", "Max health", hasHealthBase ? healthBase.maxHealth : 0f, hasHealthBase, true);
            json.Append(',');
            AppendUnitField(json, 3, "damage", "Damage", hasUnitBase ? unitBase.damage : 0f, hasUnitBase, true);
            json.Append(',');
            AppendUnitField(json, 4, "attack_rate", "Attack rate", hasUnitBase ? unitBase.attackRate : 0f, hasUnitBase, true);
            json.Append(',');
            AppendUnitField(json, 5, "min_attack_range", "Min attack range", hasUnitBase ? unitBase.minAttackRange : 0f, hasUnitBase, true);
            json.Append(',');
            AppendUnitField(json, 6, "max_attack_range", "Max attack range", hasUnitBase ? unitBase.maxAttackRange : 0f, hasUnitBase, true);
            json.Append(',');
            AppendUnitField(json, 7, "target_search_range", "Target search range", hasUnitBase ? unitBase.maxTargetSearchRange : 0f, hasUnitBase, true);
            json.Append(',');
            AppendUnitField(json, 8, "move_speed", "Move speed", hasAgentBase ? navigation.speed : 0f, hasAgentBase, true);
            json.Append(',');
            AppendUnitField(json, 9, "rotation_speed", "Rotation speed", hasAgentBase ? navigation.rotationSpeed : 0f, hasAgentBase, true);
            json.Append(',');
            AppendUnitField(json, 10, "acceleration", "Acceleration", hasAgentBase ? navigation.acceleration : 0f, hasAgentBase, true);
            json.Append(',');
            AppendUnitField(json, 101, "regeneration", "Regeneration", hasHealthBase ? healthBase.regenerationValue : 0f, hasHealthBase, false);
            json.Append(',');
            AppendUnitField(json, 102, "dodge", "Selected dodge", GameState.SelectedUnitsState.sameSelectionDodgeValue, true, false);
            json.Append(',');
            AppendUnitField(json, 103, "critical", "Selected critical", GameState.SelectedUnitsState.sameSelectionCriticalValue, true, false);
            json.Append(',');
            AppendUnitField(json, 104, "allowance_price", "Allowance price", GameState.SelectedUnitsState.sameSelectionAllowancePrice, true, false);
            json.Append(',');
            AppendUnitField(json, 105, "spreader_price", "Spreader price", GameState.SelectedUnitsState.sameSelectionSpreaderPrice, true, false);
            json.Append(']');
        }

        private static void AppendUnitField(StringBuilder json, int id, string name, string label, float value, bool available, bool editable)
        {
            json.Append('{');
            AppendJsonField(json, "id", id);
            json.Append(',');
            AppendJsonField(json, "name", name);
            json.Append(',');
            AppendJsonField(json, "label", label);
            json.Append(',');
            AppendJsonField(json, "value", value);
            json.Append(',');
            AppendJsonField(json, "available", available);
            json.Append(',');
            AppendJsonField(json, "editable", editable && available);
            json.Append('}');
        }

        private static string UnitFieldName(int fieldId)
        {
            switch (fieldId)
            {
                case 1:
                    return "current_health";
                case 2:
                    return "max_health";
                case 3:
                    return "damage";
                case 4:
                    return "attack_rate";
                case 5:
                    return "min_attack_range";
                case 6:
                    return "max_attack_range";
                case 7:
                    return "target_search_range";
                case 8:
                    return "move_speed";
                case 9:
                    return "rotation_speed";
                case 10:
                    return "acceleration";
                default:
                    return "unknown";
            }
        }

        private static int SafeSelectedCount()
        {
            try
            {
                return GameState.SelectedEntities.IsCreated ? GameState.SelectedEntities.Length : 0;
            }
            catch
            {
                return 0;
            }
        }

        private static bool TryGetCurrentSelectedUnitEntity(EntityManager manager, out Entity entity)
        {
            entity = Entity.Null;
            try
            {
                if (GameState.SelectedEntities.IsCreated)
                {
                    for (int index = 0; index < GameState.SelectedEntities.Length; index++)
                    {
                        Entity candidate = GameState.SelectedEntities[index];
                        if (!manager.Exists(candidate))
                        {
                            continue;
                        }
                        if (manager.HasComponent<UnitBase>(candidate) || manager.HasComponent<Health>(candidate))
                        {
                            entity = candidate;
                            return true;
                        }
                    }
                }
            }
            catch
            {
            }

            EntityQuery query = default;
            try
            {
                query = manager.CreateEntityQuery(
                    ComponentType.ReadOnly<Selected>(),
                    ComponentType.ReadOnly<UnitBase>());
                NativeArray<Entity> entities = query.ToEntityArray(Allocator.Temp);
                try
                {
                    if (entities.Length <= 0)
                    {
                        return false;
                    }
                    entity = entities[0];
                    return true;
                }
                finally
                {
                    entities.Dispose();
                }
            }
            catch
            {
                entity = Entity.Null;
                return false;
            }
            finally
            {
                if (query != default)
                {
                    query.Dispose();
                }
            }
        }

        private static string SandboxFeatureJson(int featureId, bool requestedEnabled, bool set)
        {
            StringBuilder json = new StringBuilder(768);
            json.Append('{');
            AppendJsonField(json, "ok", true);
            json.Append(',');
            AppendJsonField(json, "mode", set ? "set" : "state");
            json.Append(',');
            AppendJsonField(json, "id", SandboxFeatureName(featureId));
            json.Append(',');
            AppendJsonField(json, "featureId", featureId);
            json.Append(',');
            AppendJsonField(json, "source", "managed_bridge_sandbox_cheats");
            json.Append(',');
            AppendJsonField(json, "requestedEnabled", requestedEnabled);

            if (!IsKnownSandboxFeature(featureId))
            {
                AppendSandboxFeatureResult(json, false, false, false, false, false, "unknown_feature", "unknown", false);
                json.Append('}');
                return json.ToString();
            }

            if (!TryGetCurrentSettings(out SandboxCheatsSystem system, out CurrentSettingsSingleton settings))
            {
                AppendSandboxFeatureResult(json, false, false, false, false, false, "current_settings_unavailable", "unknown", false);
                json.Append('}');
                return json.ToString();
            }

            EntityManager manager = system.EntityManager;
            manager.CompleteAllJobs();
            bool sandbox = settings.missionConfiguration != null
                && settings.missionConfiguration.type == MissionConfiguration.MissionType.Sandbox;
            bool hasSandboxOverride = settings.sandboxOverride.HasValue;
            string missionType = settings.missionConfiguration != null
                ? settings.missionConfiguration.type.ToString()
                : "unknown";
            if (featureId == FeatureSandboxMode)
            {
                bool sandboxModeApplied = false;
                string sandboxModeReason = sandbox ? "state" : "not_sandbox";
                if (set)
                {
                    sandboxModeApplied = SetSandboxMode(settings, manager, requestedEnabled, out sandboxModeReason);
                    sandbox = settings.missionConfiguration != null
                        && settings.missionConfiguration.type == MissionConfiguration.MissionType.Sandbox;
                    hasSandboxOverride = settings.sandboxOverride.HasValue;
                    missionType = settings.missionConfiguration != null
                        ? settings.missionConfiguration.type.ToString()
                        : "unknown";
                }

                AppendSandboxFeatureResult(
                    json,
                    available: settings.missionConfiguration != null,
                    enabled: sandbox,
                    applied: sandboxModeApplied,
                    sandbox: sandbox,
                    hasSandboxOverride: hasSandboxOverride,
                    reason: sandboxModeReason,
                    missionType: missionType,
                    originalCaptured: _originalMissionTypeCaptured);
                json.Append(',');
                AppendJsonField(json, "trainerOverride", _originalMissionTypeCaptured);
                json.Append('}');
                return json.ToString();
            }

            bool enabled = sandbox
                && hasSandboxOverride
                && SandboxFeatureEnabled(settings.sandboxOverride.Value.cheats, featureId);
            bool applied = false;
            string reason = settings.missionConfiguration != null
                ? (sandbox ? (hasSandboxOverride ? "state" : "sandbox_override_missing") : "mission_type_not_sandbox")
                : "mission_configuration_missing";

            if (set)
            {
                bool preparedSandbox = false;
                if (requestedEnabled && !sandbox)
                {
                    reason = "mission_type_not_sandbox_blocked";
                }
                else if (requestedEnabled && !hasSandboxOverride)
                {
                    string sandboxModeReason;
                    preparedSandbox = SetSandboxMode(settings, manager, true, out sandboxModeReason);
                    ReadSandboxState(settings, out sandbox, out hasSandboxOverride, out missionType);
                    reason = preparedSandbox
                        ? "sandbox_override_ready"
                        : "sandbox_override_failed:" + sandboxModeReason;
                }

                if (sandbox && hasSandboxOverride)
                {
                    SandboxOverride sandboxOverride = settings.sandboxOverride.Value;
                    if (!_originalSandboxCheatsCaptured)
                    {
                        _originalSandboxCheats = sandboxOverride.cheats;
                        _originalSandboxCheatsCaptured = true;
                    }
                    SetSandboxFeature(ref sandboxOverride.cheats, featureId, requestedEnabled);
                    settings.sandboxOverride = sandboxOverride;
                    GameState.Settings = settings;
                    QueueResourceRelatedGameStateRefresh(manager);
                    manager.CompleteAllJobs();
                    ReadSandboxState(settings, out sandbox, out hasSandboxOverride, out missionType);
                    enabled = settings.sandboxOverride.HasValue
                        && SandboxFeatureEnabled(settings.sandboxOverride.Value.cheats, featureId);
                    applied = enabled == requestedEnabled;
                    reason = applied
                        ? (preparedSandbox ? "sandbox_override_applied" : "applied")
                        : "value_not_retained";

                    if (applied && !requestedEnabled && _originalMissionTypeCaptured)
                    {
                        bool anyManagedCheatEnabled = settings.sandboxOverride.HasValue
                            && AnyManagedSandboxFeatureEnabled(settings.sandboxOverride.Value.cheats);
                        if (!anyManagedCheatEnabled)
                        {
                            string restoreReason;
                            bool restored = SetSandboxMode(settings, manager, false, out restoreReason);
                            ReadSandboxState(settings, out sandbox, out hasSandboxOverride, out missionType);
                            enabled = settings.sandboxOverride.HasValue
                                && SandboxFeatureEnabled(settings.sandboxOverride.Value.cheats, featureId);
                            reason = restored ? "restored_sandbox_override" : restoreReason;
                        }
                    }
                }
            }

            AppendSandboxFeatureResult(
                json,
                available: settings.missionConfiguration != null,
                enabled: enabled,
                applied: applied,
                sandbox: sandbox,
                hasSandboxOverride: hasSandboxOverride,
                reason: reason,
                missionType: missionType,
                originalCaptured: _originalSandboxCheatsCaptured);
            json.Append('}');
            return json.ToString();
        }

        private static void ReadSandboxState(
            CurrentSettingsSingleton settings,
            out bool sandbox,
            out bool hasSandboxOverride,
            out string missionType)
        {
            sandbox = settings.missionConfiguration != null
                && settings.missionConfiguration.type == MissionConfiguration.MissionType.Sandbox;
            hasSandboxOverride = settings.sandboxOverride.HasValue;
            missionType = settings.missionConfiguration != null
                ? settings.missionConfiguration.type.ToString()
                : "unknown";
        }

        private static bool EnsureSandboxOverrideForNativeCheats(
            CurrentSettingsSingleton settings,
            EntityManager manager,
            out string reason)
        {
            reason = "state";
            if (settings.missionConfiguration == null)
            {
                reason = "mission_configuration_missing";
                return false;
            }

            if (!_originalCheatOverrideCaptured)
            {
                _originalCheatOverrideHadValue = settings.sandboxOverride.HasValue;
                _originalCheatOverride = settings.sandboxOverride.GetValueOrDefault();
                _originalCheatOverrideCaptured = true;
            }

            if (!settings.sandboxOverride.HasValue)
            {
                settings.sandboxOverride = new SandboxOverride
                {
                    cheats = new SandboxCheats(),
                    faction = settings.missionConfiguration.faction
                };
                GameState.Settings = settings;
                QueueResourceRelatedGameStateRefresh(manager);
                manager.CompleteAllJobs();
                reason = "sandbox_override_created_without_mission_type_change";
            }
            else
            {
                reason = "sandbox_override_ready_without_mission_type_change";
            }

            return settings.sandboxOverride.HasValue;
        }

        private static bool SandboxFeatureEnabled(CurrentSettingsSingleton settings, int featureId)
        {
            return settings.sandboxOverride.HasValue
                && SandboxFeatureEnabled(settings.sandboxOverride.Value.cheats, featureId);
        }

        private static void SyncSemanticFeaturesFromSandboxCheats(CurrentSettingsSingleton settings)
        {
            SandboxCheats cheats = settings.sandboxOverride.HasValue
                ? settings.sandboxOverride.Value.cheats
                : default(SandboxCheats);
            _instantBuildEnabled = cheats.immediateConstruction;
            _instantTrainEnabled = cheats.immediateTrain;
            _freeBuildTrainEnabled = cheats.freeConstructionAndTrain;
        }

        private static bool SetSandboxMode(
            CurrentSettingsSingleton settings,
            EntityManager manager,
            bool requestedEnabled,
            out string reason)
        {
            reason = "state";
            if (settings.missionConfiguration == null)
            {
                reason = "mission_configuration_missing";
                return false;
            }

            if (requestedEnabled)
            {
                bool changed = false;
                if (!_originalMissionTypeCaptured)
                {
                    _originalMissionType = settings.missionConfiguration.type;
                    _originalSandboxOverrideHadValue = settings.sandboxOverride.HasValue;
                    _originalSandboxOverride = settings.sandboxOverride.GetValueOrDefault();
                    _originalMissionTypeCaptured = true;
                }

                if (settings.missionConfiguration.type != MissionConfiguration.MissionType.Sandbox)
                {
                    settings.missionConfiguration.type = MissionConfiguration.MissionType.Sandbox;
                    changed = true;
                }

                if (!settings.sandboxOverride.HasValue)
                {
                    settings.sandboxOverride = new SandboxOverride
                    {
                        cheats = new SandboxCheats(),
                        faction = settings.missionConfiguration.faction
                    };
                    changed = true;
                }

                GameState.Settings = settings;
                QueueResourceRelatedGameStateRefresh(manager);
                manager.CompleteAllJobs();
                bool enabled = settings.missionConfiguration.type == MissionConfiguration.MissionType.Sandbox
                    && settings.sandboxOverride.HasValue;
                reason = enabled ? (changed ? "applied" : "already_sandbox") : "value_not_retained";
                return enabled == requestedEnabled;
            }

            if (!_originalMissionTypeCaptured)
            {
                reason = "not_trainer_overridden";
                return false;
            }

            settings.missionConfiguration.type = _originalMissionType;
            settings.sandboxOverride = _originalSandboxOverrideHadValue
                ? (SandboxOverride?)_originalSandboxOverride
                : null;
            GameState.Settings = settings;
            QueueResourceRelatedGameStateRefresh(manager);
            manager.CompleteAllJobs();
            _originalMissionTypeCaptured = false;
            _originalSandboxCheatsCaptured = false;
            bool disabled = settings.missionConfiguration.type != MissionConfiguration.MissionType.Sandbox;
            reason = disabled ? "restored" : "restored_to_original_sandbox";
            return disabled == !requestedEnabled;
        }

        private static string RestoreSandboxFeaturesJson()
        {
            StringBuilder json = new StringBuilder(768);
            json.Append('{');
            AppendJsonField(json, "ok", true);
            json.Append(',');
            AppendJsonField(json, "mode", "restore");
            json.Append(',');
            AppendJsonField(json, "source", "managed_bridge_sandbox_cheats");
            json.Append(',');
            AppendJsonField(json, "originalCaptured", _originalSandboxCheatsCaptured);
            json.Append(',');
            AppendJsonField(json, "nativeCheatProxyCaptured", _originalCheatOverrideCaptured);
            json.Append(',');
            AppendJsonField(json, "sandboxModeCaptured", _originalMissionTypeCaptured);

            int semanticRestored = RestoreSemanticEffects();
            if (!_originalSandboxCheatsCaptured && !_originalCheatOverrideCaptured && !_originalMissionTypeCaptured)
            {
                json.Append(',');
                AppendJsonField(json, "restored", semanticRestored > 0);
                json.Append(',');
                AppendJsonField(json, "reason", semanticRestored > 0 ? "semantic_restored" : "no_original_captured");
                json.Append(',');
                AppendJsonField(json, "semanticRestored", semanticRestored);
                json.Append('}');
                return json.ToString();
            }

            if (!TryGetCurrentSettings(out SandboxCheatsSystem system, out CurrentSettingsSingleton settings))
            {
                json.Append(',');
                AppendJsonField(json, "restored", false);
                json.Append(',');
                AppendJsonField(json, "reason", "current_settings_unavailable");
                json.Append(',');
                AppendJsonField(json, "semanticRestored", semanticRestored);
                json.Append('}');
                return json.ToString();
            }

            EntityManager manager = system.EntityManager;
            manager.CompleteAllJobs();
            if (_originalMissionTypeCaptured)
            {
                settings.missionConfiguration.type = _originalMissionType;
                settings.sandboxOverride = _originalSandboxOverrideHadValue
                    ? (SandboxOverride?)_originalSandboxOverride
                    : null;
                GameState.Settings = settings;
                QueueResourceRelatedGameStateRefresh(manager);
                manager.CompleteAllJobs();
                _originalMissionTypeCaptured = false;
                _originalSandboxCheatsCaptured = false;
                _originalCheatOverrideCaptured = false;

                json.Append(',');
                AppendJsonField(json, "restored", true);
                json.Append(',');
                AppendJsonField(json, "reason", "sandbox_mode_restored");
                json.Append(',');
                AppendJsonField(json, "missionType", settings.missionConfiguration != null ? settings.missionConfiguration.type.ToString() : "unknown");
                json.Append(',');
                AppendJsonField(json, "hasSandboxOverride", settings.sandboxOverride.HasValue);
                json.Append(',');
                AppendJsonField(json, "semanticRestored", semanticRestored);
                json.Append('}');
                return json.ToString();
            }

            if (_originalCheatOverrideCaptured)
            {
                settings.sandboxOverride = _originalCheatOverrideHadValue
                    ? (SandboxOverride?)_originalCheatOverride
                    : null;
                GameState.Settings = settings;
                QueueResourceRelatedGameStateRefresh(manager);
                manager.CompleteAllJobs();
                _originalCheatOverrideCaptured = false;
                _originalSandboxCheatsCaptured = false;

                json.Append(',');
                AppendJsonField(json, "restored", true);
                json.Append(',');
                AppendJsonField(json, "reason", "native_sandbox_cheat_proxy_restored");
                json.Append(',');
                AppendJsonField(json, "missionType", settings.missionConfiguration != null ? settings.missionConfiguration.type.ToString() : "unknown");
                json.Append(',');
                AppendJsonField(json, "hasSandboxOverride", settings.sandboxOverride.HasValue);
                json.Append(',');
                AppendJsonField(json, "semanticRestored", semanticRestored);
                json.Append('}');
                return json.ToString();
            }

            if (!settings.sandboxOverride.HasValue)
            {
                json.Append(',');
                AppendJsonField(json, "restored", false);
                json.Append(',');
                AppendJsonField(json, "reason", "sandbox_override_missing");
                json.Append(',');
                AppendJsonField(json, "semanticRestored", semanticRestored);
                json.Append('}');
                return json.ToString();
            }

            SandboxOverride sandboxOverride = settings.sandboxOverride.Value;
            sandboxOverride.cheats = _originalSandboxCheats;
            settings.sandboxOverride = sandboxOverride;
            GameState.Settings = settings;
            QueueResourceRelatedGameStateRefresh(manager);
            manager.CompleteAllJobs();
            _originalSandboxCheatsCaptured = false;

            json.Append(',');
            AppendJsonField(json, "restored", true);
            json.Append(',');
            AppendJsonField(json, "reason", "restored");
            json.Append(',');
            AppendJsonField(json, "instantBuild", sandboxOverride.cheats.immediateConstruction);
            json.Append(',');
            AppendJsonField(json, "instantTrain", sandboxOverride.cheats.immediateTrain);
            json.Append(',');
            AppendJsonField(json, "freeBuildTrain", sandboxOverride.cheats.freeConstructionAndTrain);
            json.Append(',');
            AppendJsonField(json, "semanticRestored", semanticRestored);
            json.Append('}');
            return json.ToString();
        }

        private static int RestoreSemanticEffects()
        {
            int restored = 0;
            _instantBuildEnabled = false;
            _instantTrainEnabled = false;
            _freeBuildTrainEnabled = false;
            _resourceGainMultiplier = 1f;
            _resourceGainSnapshotCaptured = false;
            _resourceCapacityMultiplier = 1f;
            _researchSpeedMultiplier = 1f;
            if (TryFindEntityManager(out EntityManager manager))
            {
                manager.CompleteAllJobs();
                restored += RestorePriceOverrides(manager);
                restored += RestoreStorageOverrides(manager);
                if (_originalResearchSpeedCaptured && TryGetResearchContainer(manager, out ResearchContainer container) && container.ResearchSpeed.IsCreated)
                {
                    container.ResearchSpeed.Value = _originalResearchSpeed;
                    restored++;
                }
                QueueResourceRelatedGameStateRefresh(manager);
                manager.CompleteAllJobs();
            }
            _originalResearchSpeedCaptured = false;
            return restored;
        }

        private static void AppendSandboxFeatureResult(
            StringBuilder json,
            bool available,
            bool enabled,
            bool applied,
            bool sandbox,
            bool hasSandboxOverride,
            string reason,
            string missionType,
            bool originalCaptured)
        {
            json.Append(',');
            AppendJsonField(json, "available", available);
            json.Append(',');
            AppendJsonField(json, "enabled", enabled);
            json.Append(',');
            AppendJsonField(json, "applied", applied);
            json.Append(',');
            AppendJsonField(json, "reason", reason);
            json.Append(',');
            AppendJsonField(json, "sandbox", sandbox);
            json.Append(',');
            AppendJsonField(json, "missionType", missionType);
            json.Append(',');
            AppendJsonField(json, "hasSandboxOverride", hasSandboxOverride);
            json.Append(',');
            AppendJsonField(json, "originalCaptured", originalCaptured);
        }

        private static bool TryGetCurrentSettings(out SandboxCheatsSystem system, out CurrentSettingsSingleton settings)
        {
            settings = null;
            if (!TryFindResourceSystem(out system))
            {
                return false;
            }

            try
            {
                system.EntityManager.CompleteAllJobs();
                settings = ComponentSystemBaseManagedComponentExtensions.GetSingleton<CurrentSettingsSingleton>(system);
                return settings != null;
            }
            catch
            {
                settings = null;
                return false;
            }
        }

        private static bool IsKnownSandboxFeature(int featureId)
        {
            return featureId == FeatureInstantBuild
                || featureId == FeatureInstantTrain
                || featureId == FeatureFreeBuildTrain
                || featureId == FeatureSandboxMode;
        }

        private static string SandboxFeatureName(int featureId)
        {
            switch (featureId)
            {
                case FeatureInstantBuild:
                    return "instant_build";
                case FeatureInstantTrain:
                    return "instant_train";
                case FeatureFreeBuildTrain:
                    return "free_build_train";
                case FeatureSandboxMode:
                    return "sandbox_mode";
                default:
                    return "unknown";
            }
        }

        private static bool SandboxFeatureEnabled(SandboxCheats cheats, int featureId)
        {
            switch (featureId)
            {
                case FeatureInstantBuild:
                    return cheats.immediateConstruction;
                case FeatureInstantTrain:
                    return cheats.immediateTrain;
                case FeatureFreeBuildTrain:
                    return cheats.freeConstructionAndTrain;
                default:
                    return false;
            }
        }

        private static bool AnyManagedSandboxFeatureEnabled(SandboxCheats cheats)
        {
            return cheats.immediateConstruction
                || cheats.immediateTrain
                || cheats.freeConstructionAndTrain;
        }

        private static void SetSandboxFeature(ref SandboxCheats cheats, int featureId, bool enabled)
        {
            switch (featureId)
            {
                case FeatureInstantBuild:
                    cheats.immediateConstruction = enabled;
                    break;
                case FeatureInstantTrain:
                    cheats.immediateTrain = enabled;
                    break;
                case FeatureFreeBuildTrain:
                    cheats.freeConstructionAndTrain = enabled;
                    break;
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

        private static string FeatureExceptionJson(string mode, int featureId, bool requestedEnabled, Exception ex)
        {
            StringBuilder json = new StringBuilder(512);
            json.Append('{');
            AppendJsonField(json, "ok", false);
            json.Append(',');
            AppendJsonField(json, "managedStage", "top_level_exception");
            json.Append(',');
            AppendJsonField(json, "mode", mode);
            json.Append(',');
            AppendJsonField(json, "id", SandboxFeatureName(featureId));
            json.Append(',');
            AppendJsonField(json, "featureId", featureId);
            json.Append(',');
            AppendJsonField(json, "requestedEnabled", requestedEnabled);
            json.Append(',');
            AppendJsonField(json, "exceptionType", ex.GetType().FullName);
            json.Append(',');
            AppendJsonField(json, "exceptionMessage", ex.Message);
            json.Append(',');
            AppendJsonField(json, "stackTrace", ex.StackTrace ?? "");
            json.Append('}');
            return json.ToString();
        }

        private static string ParamExceptionJson(string mode, int paramId, float value, Exception ex)
        {
            StringBuilder json = new StringBuilder(512);
            json.Append('{');
            AppendJsonField(json, "ok", false);
            json.Append(',');
            AppendJsonField(json, "managedStage", "top_level_exception");
            json.Append(',');
            AppendJsonField(json, "mode", mode);
            json.Append(',');
            AppendJsonField(json, "id", ParamName(paramId));
            json.Append(',');
            AppendJsonField(json, "paramId", paramId);
            json.Append(',');
            AppendJsonField(json, "value", value);
            json.Append(',');
            AppendJsonField(json, "exceptionType", ex.GetType().FullName);
            json.Append(',');
            AppendJsonField(json, "exceptionMessage", ex.Message);
            json.Append(',');
            AppendJsonField(json, "stackTrace", ex.StackTrace ?? "");
            json.Append('}');
            return json.ToString();
        }

        private static string UnitEditorExceptionJson(string mode, int fieldId, float value, Exception ex)
        {
            StringBuilder json = new StringBuilder(512);
            json.Append('{');
            AppendJsonField(json, "ok", false);
            json.Append(',');
            AppendJsonField(json, "managedStage", "top_level_exception");
            json.Append(',');
            AppendJsonField(json, "mode", mode);
            json.Append(',');
            AppendJsonField(json, "fieldId", fieldId);
            json.Append(',');
            AppendJsonField(json, "field", UnitFieldName(fieldId));
            json.Append(',');
            AppendJsonField(json, "value", value);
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

        private static void AppendJsonField(StringBuilder json, string name, float value)
        {
            AppendJsonString(json, name);
            json.Append(':');
            if (float.IsNaN(value) || float.IsInfinity(value))
            {
                json.Append('0');
                return;
            }
            json.Append(value.ToString("R", CultureInfo.InvariantCulture));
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

        private static bool TryFindEntityManager(out EntityManager manager)
        {
            if (TryFindEntityManagerInWorld(World.DefaultGameObjectInjectionWorld, out manager))
            {
                return true;
            }

            foreach (World world in World.All)
            {
                if (TryFindEntityManagerInWorld(world, out manager))
                {
                    return true;
                }
            }

            manager = default;
            return false;
        }

        private static bool TryFindEntityManagerInWorld(World world, out EntityManager manager)
        {
            manager = default;
            if (world == null || !world.IsCreated)
            {
                return false;
            }

            try
            {
                manager = world.EntityManager;
                manager.CompleteAllJobs();
                return true;
            }
            catch
            {
                manager = default;
                return false;
            }
        }

        private static long EntityKey(Entity entity)
        {
            return ((long)entity.Index << 32) ^ (uint)entity.Version;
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

        private struct PriceOverrideBackup
        {
            public Entity Entity;

            public BlobAssetReference<PriceBaseData> Original;
        }

        private struct StorageOverrideBackup
        {
            public Entity Entity;

            public BlobAssetReference<StorageBaseData> Original;
        }

        private struct ResourceSnapshot
        {
            public int Food;

            public int Wood;

            public int Stone;

            public int Iron;

            public int Money;

            public int Souls;

            public static ResourceSnapshot Capture()
            {
                return new ResourceSnapshot
                {
                    Food = ReadResourceDirect<CurrentFood>(),
                    Wood = ReadResourceDirect<CurrentWood>(),
                    Stone = ReadResourceDirect<CurrentStone>(),
                    Iron = ReadResourceDirect<CurrentIron>(),
                    Money = ReadMoney(),
                    Souls = ReadSouls()
                };
            }
        }
    }
}
