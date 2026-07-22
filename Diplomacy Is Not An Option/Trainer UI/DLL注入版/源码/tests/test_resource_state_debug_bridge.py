from __future__ import annotations

import unittest
from pathlib import Path


RESOURCE_STATE_CPP = (
    Path(__file__).resolve().parents[1]
    / "native"
    / "DiplomacyTrainerDll"
    / "src"
    / "resource_state.cpp"
)


class ResourceStateDebugBridgeTests(unittest.TestCase):
    def test_native_bridge_can_invoke_managed_json_probe(self) -> None:
        text = RESOURCE_STATE_CPP.read_text(encoding="utf-8")
        self.assertIn("mono_string_to_utf8", text)
        self.assertIn("mono_object_to_string", text)
        self.assertIn("InvokeManagedBridgeJson", text)
        self.assertIn("ManagedBridgeDebugErrorJson", text)
        self.assertIn("nativeStage", text)
        self.assertIn("ManagedBridgeDispatcherWindowProc", text)
        self.assertIn("SendMessageTimeoutW", text)
        self.assertIn("game_thread_dispatch_failed", text)
        self.assertIn("ShutdownManagedBridgeDispatcher", text)
        self.assertIn("EnsureEmbeddedManagedBridgeRuntime", text)
        self.assertIn("DiplomacyTrainerManagedBridgeRuntimeV5.dll", text)
        self.assertIn("DiplomacyTrainerManagedBridgeRuntimeV4.dll", text)
        self.assertIn("DiplomacyTrainerManagedBridgeRuntimeV3.dll", text)
        self.assertIn("DiplomacyTrainerManagedBridgeRuntimeV2.dll", text)
        self.assertIn("DiplomacyTrainerManagedBridgeRuntime.dll", text)
        self.assertIn("DiplomacyTrainerManagedBridge.dll", text)
        self.assertIn('"DebugWriteResource"', text)
        self.assertIn('"DebugProbeResource"', text)
        self.assertIn("ResourceState::DebugProbe", text)
        self.assertIn('feature_id == "sandbox_mode"', text)
        self.assertIn("type = 4;", text)


if __name__ == "__main__":
    unittest.main()
