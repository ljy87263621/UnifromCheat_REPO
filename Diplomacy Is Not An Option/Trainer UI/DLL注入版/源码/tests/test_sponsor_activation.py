from __future__ import annotations

import unittest
from pathlib import Path


SOURCE_ROOT = Path(__file__).resolve().parents[1]
ACTIVATION_CPP = (
    SOURCE_ROOT
    / "native"
    / "DiplomacyTrainerDll"
    / "src"
    / "sponsor_activation.cpp"
)
ACTIVATION_H = (
    SOURCE_ROOT
    / "native"
    / "DiplomacyTrainerDll"
    / "include"
    / "diplomacy"
    / "sponsor_activation.h"
)
RUNTIME_CPP = (
    SOURCE_ROOT
    / "native"
    / "DiplomacyTrainerDll"
    / "src"
    / "runtime_controller.cpp"
)
README = SOURCE_ROOT / "README.md"
LEGACY_KEYGEN = SOURCE_ROOT / "tools" / "sponsor_keygen.py"
LEGACY_KEYGEN_TEST = SOURCE_ROOT / "tests" / "test_sponsor_keygen.py"


class SponsorActivationTests(unittest.TestCase):
    def test_activation_supports_distinct_master_and_game_issuers(self) -> None:
        text = ACTIVATION_CPP.read_text(encoding="utf-8")
        self.assertIn('kMasterIssuer', text)
        self.assertIn('"master"', text)
        self.assertIn('"HeroAcademyTrainer"', text)
        self.assertIn('kGameIssuer', text)
        self.assertIn('"game"', text)
        self.assertIn('"DiplomacyTrainerDll"', text)
        self.assertIn('kMasterPublicKeyCoordinates', text)
        self.assertIn('kGamePublicKeyCoordinates', text)
        self.assertIn('FindIssuerForProductCode', text)
        self.assertIn('VerifySignature(payload_segment, signature, *issuer)', text)
        self.assertIn('kMachineCodeNamespace = "HeroAcademyTrainer/mac/v1"', text)
        self.assertIn('L"HeroAcademyTrainer"', text)
        self.assertIn('L"activation.key"', text)
        self.assertIn('L"DiplomacyTrainer"', text)
        self.assertIn('L"sponsor-game.key"', text)
        self.assertIn('machine_code = "HA-"', text)
        self.assertIn("BCryptVerifySignature", text)
        self.assertNotIn("PRIVATE KEY", text)

    def test_dno_is_verifier_only_and_uses_unified_keygen_for_issuance(self) -> None:
        readme = README.read_text(encoding="utf-8")
        self.assertFalse(LEGACY_KEYGEN.exists())
        self.assertFalse(LEGACY_KEYGEN_TEST.exists())
        self.assertIn("Unified Keygen", readme)
        self.assertIn("双公钥离线验证端", readme)

    def test_master_and_game_entitlements_are_loaded_without_overwriting_each_other(self) -> None:
        text = ACTIVATION_CPP.read_text(encoding="utf-8")
        current_state = text[text.index("SponsorActivationState SponsorActivation::GetCurrentState") :]
        self.assertIn("ReadActivationKey(kMasterIssuer", current_state)
        self.assertIn("ReadActivationKey(kGameIssuer", current_state)
        self.assertIn("if (master_state.active)", current_state)
        self.assertIn("if (game_state.active)", current_state)
        self.assertLess(current_state.index("if (master_state.active)"), current_state.index("if (game_state.active)"))

    def test_activation_validates_before_persisting_key(self) -> None:
        text = ACTIVATION_CPP.read_text(encoding="utf-8")
        activate = text[text.index("SponsorActivationState SponsorActivation::Activate") :]
        self.assertIn("VerifyActivationKey", activate)
        self.assertIn("if (!state.active)", activate)
        self.assertIn("WriteActivationKey", activate)
        self.assertIn("FindIssuerById(state.issuer)", activate)
        self.assertLess(activate.index("VerifyActivationKey"), activate.index("WriteActivationKey"))

    def test_unit_editor_is_gated_at_runtime_and_overlay_boundaries(self) -> None:
        header = ACTIVATION_H.read_text(encoding="utf-8")
        runtime = RUNTIME_CPP.read_text(encoding="utf-8")
        self.assertIn("class SponsorActivation", header)
        self.assertIn('command == "sponsor.status"', runtime)
        self.assertIn('command == "sponsor.activate"', runtime)
        self.assertIn("HasSponsorAccess()", runtime)
        self.assertIn('\\"issuer\\"', runtime)
        self.assertIn('"sponsor_required"', runtime)
        unit_current = runtime[runtime.index('if (command == "unit.current")') : runtime.index('if (command == "unit.set")')]
        self.assertIn("HasSponsorAccess()", unit_current)
        unit_set = runtime[runtime.index('if (command == "unit.set")') : runtime.index('if (command == "feature.verify")')]
        self.assertIn("HasSponsorAccess()", unit_set)


if __name__ == "__main__":
    unittest.main()
