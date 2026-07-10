from __future__ import annotations

import unittest
from pathlib import Path


RESOURCE_BRIDGE = (
    Path(__file__).resolve().parents[1]
    / "managed"
    / "DiplomacyTrainerManagedBridge"
    / "ResourceBridge.cs"
)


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


if __name__ == "__main__":
    unittest.main()
