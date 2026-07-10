from __future__ import annotations

import unittest
from pathlib import Path


SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "verify-write-features.ps1"


class VerifyWriteFeaturesScriptTests(unittest.TestCase):
    def test_script_marks_phase_seven_write_features(self) -> None:
        text = SCRIPT.read_text(encoding="utf-8")
        self.assertIn("--verify-write-features", text)
        self.assertIn("write_features_live", text)
        self.assertIn("research_instant", text)
        self.assertIn("resourceWrite", text)
        self.assertNotIn("userConfirmed", text)
        self.assertIn("process_not_found", text)


if __name__ == "__main__":
    unittest.main()
