from __future__ import annotations

import unittest
from pathlib import Path


RUNTIME = (
    Path(__file__).resolve().parents[1]
    / "native"
    / "DiplomacyTrainerDll"
    / "src"
    / "runtime_controller.cpp"
)


class RuntimeCaptureHookTests(unittest.TestCase):
    def test_runtime_unlocks_and_auto_enables_all_resource_capture_hooks(self) -> None:
        text = RUNTIME.read_text(encoding="utf-8")
        gate = text[text.index("bool IsPhase6CaptureHook") : text.index("bool IsPhase7ConfirmedHook")]
        startup = text[text.index("void RuntimeController::EnableStartupCaptureHooks") : text.index("OverlayActionResult RuntimeController::HandleOverlayAction")]
        for name in ("init", "wood", "stone", "iron"):
            self.assertIn(f'name == "{name}"', gate)
            self.assertIn(f'"{name}"', startup)
        for name in ("crystal", "soul", "coin"):
            self.assertNotIn(f'name == "{name}"', gate)

    def test_shutdown_path_does_not_refresh_resource_snapshot(self) -> None:
        text = RUNTIME.read_text(encoding="utf-8")
        shutdown = text[text.index('if (command == "shutdown")') : text.index('return ErrorResponse(id, "invalid_request"')]
        self.assertIn("RestoreHooks();", shutdown)
        self.assertIn("overlay_.Hide();", shutdown)
        self.assertNotIn("RefreshOverlaySnapshot();", shutdown)

    def test_overlay_shutdown_action_unloads_runtime(self) -> None:
        text = RUNTIME.read_text(encoding="utf-8")
        action = text[text.index("OverlayActionResult RuntimeController::HandleOverlayAction") : text.index("void RuntimeController::RestoreHooks")]
        self.assertIn('request.command == "shutdown"', action)
        self.assertIn("overlay_shutdown_requested", action)
        self.assertIn("RestoreHooks();", action)
        self.assertIn("overlay_.Hide();", action)
        self.assertIn("ScheduleShutdown();", action)


if __name__ == "__main__":
    unittest.main()
