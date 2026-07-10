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


if __name__ == "__main__":
    unittest.main()
