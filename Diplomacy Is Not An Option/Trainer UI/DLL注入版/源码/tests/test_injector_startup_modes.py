from __future__ import annotations

import unittest
from pathlib import Path


INJECTOR = (
    Path(__file__).resolve().parents[1]
    / "native"
    / "DiplomacyTrainerInjector"
    / "src"
    / "main.cpp"
)


class InjectorStartupModeTests(unittest.TestCase):
    def test_shutdown_after_health_exits_before_one_click_startup(self) -> None:
        text = INJECTOR.read_text(encoding="utf-8")
        shutdown_branch = text[text.index("if (options->shutdown_after_health)") : text.index("if (options->verify_readonly)")]
        self.assertIn("PrintOk(options->pid, pipe_name, health_ok, shutdown_ok);", shutdown_branch)
        self.assertIn("return 0;", shutdown_branch)
        self.assertNotIn("oneclick-overlay-show", shutdown_branch)

    def test_one_click_startup_retries_transient_pipe_failures(self) -> None:
        text = INJECTOR.read_text(encoding="utf-8")
        one_click_branch = text[text.index("const auto health =") :]
        self.assertIn("SendStartupRequest", text)
        self.assertIn("SendStartupRequest(pipe_name, R\"({\"id\":\"oneclick-health\"", one_click_branch)
        self.assertIn("SendStartupRequest(pipe_name, R\"({\"id\":\"oneclick-resolve\"", one_click_branch)
        self.assertIn("SendStartupRequest(pipe_name, R\"({\"id\":\"oneclick-overlay-show\"", one_click_branch)

    def test_resource_hook_verification_reads_resource_state_backed_values(self) -> None:
        text = INJECTOR.read_text(encoding="utf-8")
        phase6 = text[text.index("int RunResourceHookVerification") : text.index("void PrintWriteFeatureResult")]
        self.assertIn('const std::vector<std::string> hooks{"init", "wood", "stone", "iron"};', phase6)
        self.assertIn('const std::vector<std::string> resources{"food", "wood", "stone", "iron", "soul", "coin"};', phase6)


if __name__ == "__main__":
    unittest.main()
