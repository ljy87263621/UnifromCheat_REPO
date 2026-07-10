from __future__ import annotations

import unittest
from pathlib import Path


SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "verify-resource-hooks.ps1"


class VerifyResourceHooksScriptTests(unittest.TestCase):
    def test_script_keeps_phase_six_to_capture_hooks(self) -> None:
        text = SCRIPT.read_text(encoding="utf-8")
        self.assertIn("--verify-resource-hooks", text)
        self.assertIn("enabledHooks", text)
        self.assertIn("resourceResults", text)
        self.assertNotIn('"command":"resource.write"', text)
        self.assertNotIn("research_instant", text)
        self.assertIn("process_not_found", text)


if __name__ == "__main__":
    unittest.main()
