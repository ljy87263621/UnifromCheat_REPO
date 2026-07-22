from __future__ import annotations

import unittest
from pathlib import Path


RESOURCE_BRIDGE = (
    Path(__file__).resolve().parents[1]
    / "managed"
    / "DiplomacyTrainerManagedBridge"
    / "ResourceBridge.cs"
)
BRIDGE_CSPROJ = RESOURCE_BRIDGE.with_name("DiplomacyTrainerManagedBridge.csproj")


class ManagedResourceBridgeTests(unittest.TestCase):
    def test_coin_and_soul_writes_use_game_resource_update_pipeline_first(self) -> None:
        text = RESOURCE_BRIDGE.read_text(encoding="utf-8")
        self.assertIn("TryWriteViaResourceUtility(Money, value", text)
        self.assertIn("TryWriteViaResourceUtility(Souls, value", text)
        self.assertIn("new ResourcesChangeTracker(system)", text)
        self.assertIn("system.RunUpdateResource(container, ecb);", text)
        self.assertIn("QueueResourceRelatedGameStateRefresh(manager);", text)

    def test_direct_singleton_write_is_only_a_fallback(self) -> None:
        text = RESOURCE_BRIDGE.read_text(encoding="utf-8")
        money = text[text.index("private static int WriteMoney(int value)") : text.index("private static int WriteSouls(int value)")]
        souls = text[text.index("private static int WriteSouls(int value)") : text.index("private static int WriteMoneyDirect(int value)")]
        self.assertIn("return WriteMoneyDirect(value);", money)
        self.assertIn("return WriteSoulsDirect(value);", souls)

    def test_runtime_debug_probe_exports_worlds_snapshots_and_write_trace(self) -> None:
        text = RESOURCE_BRIDGE.read_text(encoding="utf-8")
        self.assertIn("public static string DebugProbeResource", text)
        self.assertIn("public static string DebugWriteResource", text)
        self.assertIn("AppendWorlds(json)", text)
        self.assertIn("ManagedExceptionJson", text)
        self.assertIn("top_level_exception", text)
        self.assertIn('\\"before\\"', text)
        self.assertIn('\\"after\\"', text)
        self.assertIn('"trace"', text)
        self.assertIn("CurrentAmount()", text)

    def test_semantic_feature_bridge_auto_sandboxes_and_restores_diagnostic_sandbox_mode(self) -> None:
        text = RESOURCE_BRIDGE.read_text(encoding="utf-8")
        self.assertIn("public static string FeatureStateJson", text)
        self.assertIn("public static string FeatureSetJson", text)
        self.assertIn("public static string FeatureRestoreJson", text)
        self.assertIn("public static string FeatureTickJson", text)
        self.assertIn("ManagedFeatureJson", text)
        self.assertIn("managed_bridge_auto_sandbox_cheat_proxy", text)
        self.assertIn("SyncSemanticFeaturesFromSandboxCheats", text)
        self.assertIn("autoSandboxMode", text)
        self.assertIn('AppendJsonField(json, "missionTypeGateBypassed", false)', text)
        self.assertIn("ApplyInstantBuild", text)
        self.assertIn("ConstructionWorkCollector", text)
        self.assertIn("ApplyInstantTrain", text)
        self.assertIn("UnitTrainingProcess", text)
        self.assertIn("ApplyFreeBuildTrain", text)
        self.assertIn("PriceBase", text)
        self.assertIn("RestorePriceOverrides", text)
        self.assertIn("ParamSetJson", text)
        self.assertIn("ApplyResearchSpeedMultiplier", text)
        self.assertIn("ApplyResourceCapacityMultiplier", text)
        self.assertIn("ApplyResourceGainMultiplier", text)
        self.assertIn("UnitEditorStateJson", text)
        self.assertIn("UnitEditorSetJson", text)
        self.assertIn("CurrentSettingsSingleton", text)
        self.assertIn("MissionConfiguration.MissionType.Sandbox", text)
        self.assertIn("SandboxCheats", text)
        self.assertIn("_originalSandboxCheatsCaptured", text)
        self.assertIn("SetSandboxMode(settings, manager, true", text)
        self.assertIn("auto_sandbox_ready", text)
        self.assertIn("auto_sandbox_applied", text)
        self.assertIn("active_auto_sandbox_cheat_proxy", text)
        self.assertIn("restored_auto_sandbox", text)
        self.assertIn("AnyManagedSandboxFeatureEnabled", text)
        self.assertIn("QueueResourceRelatedGameStateRefresh(manager);", text)
        self.assertIn("FeatureSandboxMode = 4", text)
        self.assertIn("_originalMissionTypeCaptured", text)
        self.assertIn("_originalSandboxOverrideHadValue", text)
        self.assertIn("settings.missionConfiguration.type = MissionConfiguration.MissionType.Sandbox", text)
        self.assertIn("settings.sandboxOverride = new SandboxOverride", text)
        self.assertIn("sandbox_mode_restored", text)

    def test_capacity_multiplier_rebases_on_original_storage_blob(self) -> None:
        text = RESOURCE_BRIDGE.read_text(encoding="utf-8")
        method = text[
            text.index("private static int ApplyResourceCapacityMultiplier")
            : text.index("private static int RestoreStorageOverrides")
        ]
        self.assertIn("_storageOverrides.TryGetValue(key, out StorageOverrideBackup backup)", method)
        self.assertIn("Original = storage.value", method)
        self.assertIn("StorageBaseData data = backup.Original.Value;", method)
        self.assertNotIn("StorageBaseData data = storage.value.Value;", method)

    def test_unit_editor_reads_and_writes_research_affect_data(self) -> None:
        text = RESOURCE_BRIDGE.read_text(encoding="utf-8")
        self.assertIn("using Components.RawComponents.ResearchComponents;", text)
        self.assertIn("QueueUnitRelatedGameStateRefresh(manager);", text)
        self.assertIn("GameStateUpdateTaskType.Units", text)
        self.assertIn("GameStateUpdateTaskType.Selection", text)
        self.assertIn("GameStateUpdateTaskType.Health", text)
        self.assertIn("TryReadEffectiveHealthBaseData", text)
        self.assertIn("TryReadEffectiveUnitBaseData", text)
        self.assertIn("TryReadEffectiveNavigationData", text)
        self.assertIn("ResearchHealthAffectData", text)
        self.assertIn("ResearchUnitAffectData", text)
        self.assertIn("ResearchNavigationAgentAffectData", text)
        self.assertIn("applied_research_affect", text)

    def test_managed_bridge_uses_v5_assembly_identity_for_hot_reinject(self) -> None:
        text = BRIDGE_CSPROJ.read_text(encoding="utf-8")
        self.assertIn("<AssemblyName>DiplomacyTrainerManagedBridgeRuntimeV5</AssemblyName>", text)


if __name__ == "__main__":
    unittest.main()
