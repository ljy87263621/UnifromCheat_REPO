from __future__ import annotations

import importlib.util
import unittest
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
                "crystal",
                "coin",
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
            ["food", "wood", "stone", "iron", "crystal", "coin"],
            [resource["id"] for resource in manifest["resources"]],
        )
        self.assertEqual(
            [
                "instant_build",
                "resource_gain_multiplier",
                "free_build_train",
                "research_speed_multiplier",
                "resource_capacity_multiplier",
                "instant_train",
            ],
            [feature["id"] for feature in manifest["expansions"][:6]],
        )
        self.assertEqual("internal-first", manifest["expansions"][-1]["externalStatus"])

    def test_generated_header_uses_static_feature_data(self) -> None:
        exporter = _load_exporter()
        header = exporter.build_header(exporter.build_manifest())
        self.assertIn("inline constexpr std::array<FeatureSpec, 9> kFeatureSpecs", header)
        self.assertIn("FeatureKind::InstantResearch", header)
        self.assertIn("kPipePrefix", header)


if __name__ == "__main__":
    unittest.main()
