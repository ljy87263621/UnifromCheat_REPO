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
OVERLAY_H = (
    Path(__file__).resolve().parents[1]
    / "native"
    / "DiplomacyTrainerDll"
    / "include"
    / "diplomacy"
    / "overlay_controller.h"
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

    def test_overlay_has_scrollable_waterfall_layout(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("kOverlayWidth = 900", text)
        self.assertIn("kOverlayHeight = 680", text)
        self.assertIn("kMaxOverlayScalePercent = 300", text)
        self.assertIn("MM_ANISOTROPIC", text)
        self.assertIn("ClientToDesignPoint", text)
        self.assertIn("ContentViewportRect", text)
        self.assertIn("ScrollTrackRect", text)
        self.assertIn("DrawScrollbar", text)
        self.assertIn("OverlayContentHeight", text)
        self.assertIn("overlay_scroll_offset_", text)

    def test_overlay_uses_larger_readable_fonts_and_section_spacing(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn('MakeFont(L"Bahnschrift SemiBold", 29', text)
        self.assertIn('MakeFont(L"Microsoft YaHei UI", 20', text)
        self.assertIn('MakeFont(L"Microsoft YaHei UI", 15', text)
        self.assertIn('MakeFont(L"Consolas", 15', text)
        self.assertIn("return collapsed ? 52 : 362;", text)
        self.assertIn("return collapsed ? 52 : 244;", text)
        self.assertIn("ExpansionInterfaceOrder().size()", text)

    def test_overlay_uses_corner_drag_resize_instead_of_mousewheel_zoom(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("HandleMouseWheel", text)
        self.assertIn("HandleMouseMove", text)
        self.assertIn("HandleMouseUp", text)
        self.assertIn("ResizeGripRect", text)
        self.assertIn("DrawResizeGrip", text)
        self.assertIn("resizing_overlay_", text)
        self.assertIn("overlay_scale_percent_", text)
        mousewheel = text[text.index("void OverlayController::HandleMouseWheel") : text.index("void OverlayController::HandleKeyDown")]
        self.assertNotIn("ResizeOverlayOnThread", mousewheel)

    def test_overlay_can_drag_main_panel_and_resize_scroll_unit_editor(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        header = OVERLAY_H.read_text(encoding="utf-8")
        self.assertIn("OverlayDragRect", text)
        self.assertIn("OverlayHitTest", text)
        self.assertIn("HTCAPTION", text)
        self.assertIn("case WM_NCHITTEST:", text)
        self.assertIn("WS_OVERLAPPEDWINDOW", text)
        self.assertIn("WM_GETMINMAXINFO", text)
        self.assertIn("kUnitEditorMinWidth = 640", text)
        self.assertIn("kUnitEditorMinHeight = 480", text)
        self.assertIn("UnitEditorRowsViewportRect", text)
        self.assertIn("DrawUnitEditorScrollbar", text)
        self.assertIn("HandleUnitEditorMouseWheel", text)
        self.assertIn("HandleUnitEditorKeyDown", text)
        self.assertIn("unit_editor_scroll_offset_", header)
        self.assertNotIn("std::min<int>(11", text)

    def test_unit_editor_uses_localized_responsive_layout(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("UnitFieldLabel", text)
        self.assertIn("UnitReasonLabel", text)
        self.assertIn("UnitEditorSummary", text)
        self.assertIn("UnitEditorWindowTitle", text)
        self.assertIn("\\u5f53\\u524d\\u751f\\u547d", text)
        self.assertIn("\\u7d22\\u654c\\u8303\\u56f4", text)
        self.assertIn("UnitEditorScalePercent", text)
        self.assertIn("ScaleUnitEditorMetric", text)
        self.assertIn("font_size(28)", text)
        self.assertIn("font_size(18)", text)
        self.assertIn("UnitEditorRowHeight(width, height)", text)
        self.assertIn("SetWindowTextW(unit_editor_window_, UnitEditorWindowTitle", text)

    def test_overlay_gates_unit_editor_with_sponsor_unlock_window(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        header = OVERLAY_H.read_text(encoding="utf-8")
        self.assertIn("SponsorUnlockWindowTitle", text)
        self.assertIn("CreateSponsorUnlockWindow", text)
        self.assertIn("PaintSponsorUnlock", text)
        self.assertIn("RefreshSponsorState", text)
        self.assertIn('OverlayActionRequest{"sponsor.activate"', text)
        self.assertIn("SponsorMachineCodeRect", text)
        self.assertIn("SetClipboardData(CF_UNICODETEXT", text)
        self.assertIn("sponsor_unlock_window_", header)
        self.assertIn("sponsor_active_", header)
        open_unit = text[text.index("void OverlayController::OpenUnitEditorOnThread") : text.index("void OverlayController::CloseUnitEditorOnThread")]
        self.assertIn("RefreshSponsorState", open_unit)
        self.assertIn("OpenSponsorUnlockOnThread", open_unit)

    def test_overlay_sections_can_collapse(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("resources_collapsed_", text)
        self.assertIn("parameters_collapsed_", text)
        self.assertIn("experimental_collapsed_", text)
        header = OVERLAY_H.read_text(encoding="utf-8")
        self.assertIn("bool resources_collapsed_ = true;", header)
        self.assertIn("bool parameters_collapsed_ = false;", header)
        self.assertIn("bool experimental_collapsed_ = true;", header)
        self.assertIn("SectionToggleRect", text)
        self.assertIn("DrawSectionTitleWithToggle", text)
        self.assertIn('L"Show"', text)
        self.assertIn('L"Hide"', text)
        self.assertIn('"Multipliers collapsed."', text)
        self.assertIn('"Experimental hooks collapsed."', text)

    def test_overlay_renders_multiplier_parameters_as_slider_inputs(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("ParameterOrder", text)
        self.assertIn("ParameterSliderRect", text)
        self.assertIn("ParameterInputRect", text)
        self.assertIn('OverlayActionRequest{"feature.param.set"', text)
        self.assertIn("resource_gain_multiplier", text)
        self.assertIn("research_speed_multiplier", text)
        self.assertIn("resource_capacity_multiplier", text)

    def test_overlay_reserves_locked_extension_interfaces(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("ExpansionInterfaceOrder", text)
        self.assertIn("ExperimentalSectionRect", text)
        self.assertIn("ExpansionSlotRect", text)
        self.assertIn("DrawExpansionSlot", text)
        self.assertIn("resource_gain_multiplier", text)
        self.assertIn("research_speed_multiplier", text)
        self.assertIn("resource_capacity_multiplier", text)
        self.assertIn("instant_build", text)
        self.assertIn("instant_train", text)
        self.assertIn("free_build_train", text)
        self.assertIn('L"signature gate"', text)
        self.assertIn("runtime-ready", text)
        order = text[text.index("std::vector<std::string> ExpansionInterfaceOrder()") : text.index("bool IsManagedExpansionInterface")]
        self.assertIn('std::string_view(expansion.id) == "sandbox_mode"', order)
        self.assertIn("continue;", order)
        self.assertIn("generated::kExpansionDefinitions", order)

    def test_overlay_turns_semantic_ecs_extensions_into_managed_toggles(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("ManagedFeatures:", text)
        self.assertIn("managed_features", text)
        self.assertIn("IsManagedExpansionInterface", text)
        self.assertIn("ManagedExpansionStateLabel", text)
        self.assertIn("FindExpansionIndexAtSlot", text)
        self.assertIn('OverlayActionRequest{"feature.toggle"', text)
        self.assertIn("locked behind signature gate", text)
        self.assertIn("managed_auto_sandbox_cheat_proxy", text)
        managed = text[text.index("bool IsManagedExpansionInterface") : text.index("std::wstring ManagedExpansionStateLabel")]
        self.assertNotIn("sandbox_mode", managed)

    def test_overlay_uses_configurable_hotkey_bindings(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("ConfigureHotkeys", text)
        self.assertIn("registered_hotkey_actions_", text)
        self.assertIn("RegisterHotKey(window_, binding.registration_id", text)
        self.assertIn('OverlayActionRequest{"hotkey.trigger"', text)
        self.assertIn("HotkeySummary()", text)

    def test_overlay_compacts_noisy_parameter_logs(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("CompactLogMessage", text)
        self.assertIn("param inactive:", text)
        self.assertIn("LogColor", text)

    def test_overlay_has_exit_button_that_requests_shutdown(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("ExitButtonRect", text)
        self.assertIn('L"Exit Trainer"', text)
        self.assertIn("\\u9000\\u51fa\\u4fee\\u6539\\u5668", text)
        self.assertIn('OverlayActionRequest{"shutdown"', text)

    def test_overlay_has_explicit_resource_batch_apply(self) -> None:
        text = OVERLAY_CPP.read_text(encoding="utf-8")
        self.assertIn("ResourceBatchApplyRect", text)
        self.assertIn('L"Apply all"', text)
        self.assertIn("\\u5168\\u90e8\\u5199\\u5165", text)
        self.assertIn("ApplyResourceBatchValues", text)
        self.assertIn('"resource.batchWrite"', text)
        self.assertIn("StateActive(view.resources, name)", text)


if __name__ == "__main__":
    unittest.main()
