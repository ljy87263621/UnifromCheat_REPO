from __future__ import annotations

import unittest
from pathlib import Path


SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "verify-readonly.ps1"


class VerifyReadonlyScriptTests(unittest.TestCase):
    def test_script_keeps_phase_five_readonly(self) -> None:
        text = SCRIPT.read_text(encoding="utf-8")
        self.assertIn("--verify-readonly", text)
        self.assertIn("verifiedCommands", text)
        self.assertIn("requiredResolved", text)
        self.assertNotIn("hook.set", text)
        self.assertNotIn("resource.write", text)
        self.assertIn("process_not_found", text)


if __name__ == "__main__":
    unittest.main()
