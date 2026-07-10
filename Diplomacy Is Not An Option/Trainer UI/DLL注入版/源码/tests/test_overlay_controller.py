from __future__ import annotations

import unittest
from pathlib import Path


OVERLAY_CPP = (
    Path(__file__).resolve().parents[1]
    / "native"
    / "DiplomacyTrainerDll"
    / "src"
    / "overlay_controller.cpp"
)


class OverlayControllerTests(unittest.TestCase):
    def test_overlay_removes_auto_hooks_panel_and_renders_log_panel(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        paint = text[text.index("void OverlayController::PaintBuffered") : text.index("void OverlayController::SetVisibleOnThread")]
        self.assertNotIn('"Auto Hooks"', paint)
        self.assertIn("DrawLogPanel", paint)
        self.assertIn(".Tail(0)", text)

    def test_overlay_has_english_chinese_toggle_and_hardcoded_chinese_labels(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("LanguageToggleRect", text)
        self.assertIn("language_chinese_", text)
        self.assertIn("\\u8d44\\u6e90", text)
        self.assertIn("\\u65e5\\u5fd7", text)

    def test_overlay_uses_unique_window_class_for_reinjection(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("window_class_name_", text)
        self.assertIn('std::wstring(kWindowClassName) + L"."', text)
        self.assertIn("RegisterClassW", text)
        self.assertIn("CreateWindowExW", text)
        self.assertIn("UnregisterClassW", text)

    def test_overlay_window_is_created_without_game_window_owner(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        create_call = text[text.index("window_ = CreateWindowExW(") : text.index("if (window_ == nullptr)")]
        self.assertNotIn("owner_window_,", create_call)
        self.assertIn("nullptr,\n            nullptr,\n            window_instance_", create_call)

    def test_overlay_create_window_has_style_fallback_logging(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("overlay_layered", text)
        self.assertIn("overlay_plain", text)
        self.assertIn("overlay_window_created:", text)
        self.assertIn("overlay_create_window_failed:", text)

    def test_overlay_has_responsive_scaling_and_larger_log_panel(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("kOverlayWidth = 900", text)
        self.assertIn("kOverlayHeight = 680", text)
        self.assertIn("MM_ANISOTROPIC", text)
        self.assertIn("ClientToDesignPoint", text)
        self.assertIn("HandleMouseWheel", text)
        self.assertIn("overlay_scale_percent_", text)
        self.assertIn("RECT{588, 282, 876, 584}", text)

    def test_overlay_has_exit_button_that_requests_shutdown(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("ExitButtonRect", text)
        self.assertIn('L"Exit Trainer"', text)
        self.assertIn("\\u9000\\u51fa\\u4fee\\u6539\\u5668", text)
        self.assertIn('OverlayActionRequest{"shutdown"', text)


if __name__ == "__main__":
    unittest.main()
