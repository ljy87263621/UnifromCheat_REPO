from __future__ import annotations

import importlib.util
import io
import json
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path


SCRIPT_PATH = Path(__file__).resolve().parents[1] / "tools" / "export_feature_manifest.py"


def _load_exporter():
    spec = importlib.util.spec_from_file_location("export_feature_manifest", SCRIPT_PATH)
    if spec is None or spec.loader is None:
        raise RuntimeError(f"cannot load {SCRIPT_PATH}")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class ManifestExportTests(unittest.TestCase):
    def test_manifest_contains_confirmed_signatures_and_bridge_hooks(self) -> None:
        exporter = _load_exporter()
        manifest = exporter.build_manifest()

        self.assertEqual(
            {
                "food",
                "wood",
                "stone",
                "iron",
                "init",
                "research_read",
                "research_instant",
            },
            {feature["name"] for feature in manifest["features"]},
        )
        self.assertEqual(
            ["init", "wood", "stone", "iron", "research_instant"],
            [hook["id"] for hook in manifest["hooks"]],
        )
        self.assertEqual(
            ["food", "wood", "stone", "iron", "soul", "coin"],
            [resource["id"] for resource in manifest["resources"]],
        )
        resources = {resource["id"]: resource for resource in manifest["resources"]}
        self.assertNotIn("crystal", resources)
        self.assertEqual("resource_state", resources["soul"]["featureName"])
        self.assertEqual([], resources["soul"]["slots"])
        self.assertEqual(0x18, resources["soul"]["dynamicOffset"])
        self.assertEqual("resource_state", resources["coin"]["featureName"])
        self.assertEqual([], resources["coin"]["slots"])
        self.assertEqual(0x14, resources["coin"]["dynamicOffset"])
        self.assertEqual(
            ["resource_gain_multiplier", "research_speed_multiplier", "resource_capacity_multiplier"],
            [parameter["id"] for parameter in manifest["parameters"]],
        )
        resource_multiplier = manifest["parameters"][0]
        self.assertEqual("slider-input", resource_multiplier["control"])
        self.assertEqual(1.0, resource_multiplier["default"])
        self.assertEqual(10.0, resource_multiplier["max"])
        self.assertEqual("x", resource_multiplier["unit"])
        self.assertEqual("runtime-ready", resource_multiplier["status"])
        self.assertEqual(
            [
                "sandbox_mode",
                "instant_build",
                "resource_gain_multiplier",
                "free_build_train",
                "research_speed_multiplier",
                "resource_capacity_multiplier",
            ],
            [feature["id"] for feature in manifest["expansions"][:6]],
        )
        expansions = {feature["id"]: feature for feature in manifest["expansions"]}
        self.assertEqual("experimental", expansions["sandbox_mode"]["status"])
        self.assertEqual("managed_sandbox_mode_bridge", expansions["sandbox_mode"]["externalStrategy"])
        self.assertFalse(expansions["sandbox_mode"]["uiVisible"])
        self.assertIn("missionConfiguration.type to Sandbox", expansions["sandbox_mode"]["internalStrategy"])
        self.assertEqual("runtime-ready", expansions["resource_gain_multiplier"]["status"])
        self.assertEqual("experimental", expansions["instant_build"]["status"])
        self.assertEqual("managed_auto_sandbox_cheat_proxy", expansions["instant_build"]["externalStrategy"])
        self.assertIn("SandboxCheats.immediateConstruction", expansions["instant_build"]["internalStrategy"])
        self.assertIn("temporarily changes MissionType to Sandbox", expansions["instant_build"]["internalStrategy"])
        self.assertEqual("managed_auto_sandbox_cheat_proxy", expansions["instant_train"]["externalStrategy"])
        self.assertEqual("managed_auto_sandbox_cheat_proxy", expansions["free_build_train"]["externalStrategy"])
        self.assertEqual("managed_semantic_ecs_param_bridge", expansions["resource_gain_multiplier"]["externalStrategy"])
        self.assertEqual(["resource_gain_multiplier"], [p["featureId"] for p in expansions["resource_gain_multiplier"]["parameters"]])
        self.assertIn("verificationNotes", expansions["research_speed_multiplier"])
        self.assertTrue(any("SandboxCheats.immediateTrain" in note for note in expansions["instant_train"]["verificationNotes"]))
        self.assertTrue(any("UnitTrainingProcess" in note for note in expansions["instant_train"]["verificationNotes"]))
        self.assertTrue(any("trainerOverride" in note for note in expansions["sandbox_mode"]["verificationNotes"]))
        self.assertEqual("internal-first", manifest["expansions"][-1]["externalStatus"])
        hotkeys = {hotkey["id"]: hotkey for hotkey in manifest["hotkeys"]}
        self.assertEqual("F10", hotkeys["overlay.toggle"]["defaultBinding"])
        self.assertEqual("feature.toggle", hotkeys["feature.instant_build.toggle"]["command"])
        self.assertEqual("instant_build", hotkeys["feature.instant_build.toggle"]["target"])
        self.assertEqual("feature.param.set", hotkeys["param.resource_gain_multiplier.2x"]["command"])
        self.assertEqual(2.0, hotkeys["param.resource_gain_multiplier.2x"]["value"])

    def test_generated_header_uses_static_feature_data(self) -> None:
        exporter = _load_exporter()
        header = exporter.build_header(exporter.build_manifest())
        self.assertIn("inline constexpr std::array<FeatureSpec, 7> kFeatureSpecs", header)
        self.assertIn("inline constexpr std::array<HookDefinition, 5> kHookDefinitions", header)
        self.assertIn("inline constexpr std::array<ExpansionDefinition, 11> kExpansionDefinitions", header)
        self.assertIn("inline constexpr std::array<FeatureParamDefinition, 3> kFeatureParamDefinitions", header)
        self.assertIn("inline constexpr std::array<HotkeyDefinition, 12> kHotkeyDefinitions", header)
        self.assertNotIn('HookDefinition{"crystal"', header)
        self.assertNotIn('HookDefinition{"coin"', header)
        self.assertIn('ResourceDefinition{"soul", "soul", "resource_state", { "", "", "", "" }, 0u, 0x18u, 0x0u}', header)
        self.assertIn('ResourceDefinition{"coin", "coin", "resource_state", { "", "", "", "" }, 0u, 0x14u, 0x0u}', header)
        self.assertIn('FeatureParamDefinition{"resource_gain_multiplier"', header)
        self.assertIn("managed_auto_sandbox_cheat_proxy", header)
        self.assertIn("managed_semantic_ecs_param_bridge", header)
        self.assertIn("managed_sandbox_mode_bridge", header)
        self.assertIn("missionConfiguration.type to Sandbox", header)
        self.assertIn("SandboxCheats.immediateTrain", header)
        self.assertIn("UnitTrainingProcess", header)
        self.assertIn('"slider-input"', header)
        self.assertIn("FeatureKind::InstantResearch", header)
        self.assertIn("kPipePrefix", header)
        self.assertIn('HotkeyDefinition{"overlay.toggle"', header)
        self.assertIn('"F10"', header)

    def test_main_writes_manifest_and_header_to_configured_paths(self) -> None:
        exporter = _load_exporter()
        with tempfile.TemporaryDirectory() as temp_dir:
            output_root = Path(temp_dir)
            exporter.MANIFEST_PATH = output_root / "manifest" / "feature_manifest.json"
            exporter.HEADER_PATH = output_root / "include" / "features.hpp"

            stdout = io.StringIO()
            with redirect_stdout(stdout):
                exit_code = exporter.main()

            self.assertEqual(0, exit_code)
            self.assertTrue(exporter.MANIFEST_PATH.exists())
            self.assertTrue(exporter.HEADER_PATH.exists())
            manifest = json.loads(exporter.MANIFEST_PATH.read_text(encoding="utf-8"))
            self.assertEqual("dll", manifest["runtime"])
            self.assertIn("resource_gain_multiplier", exporter.HEADER_PATH.read_text(encoding="utf-8"))
            self.assertIn(str(exporter.MANIFEST_PATH), stdout.getvalue())


if __name__ == "__main__":
    unittest.main()
