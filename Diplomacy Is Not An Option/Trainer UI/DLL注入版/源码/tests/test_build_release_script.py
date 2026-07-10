from __future__ import annotations

import json
import unittest
from pathlib import Path


SOURCE_ROOT = Path(__file__).resolve().parents[1]
SCRIPT = SOURCE_ROOT / "scripts" / "build-release.ps1"
PRESETS = SOURCE_ROOT / "CMakePresets.json"


class BuildReleaseScriptTests(unittest.TestCase):
    def test_script_stays_inside_dll_artifacts(self) -> None:
        text = SCRIPT.read_text(encoding="utf-8")
        self.assertIn("构建产物", text)
        self.assertIn("Assert-UnderPath $artifactRoot $artifactRootBase", text)
        self.assertIn("_cmake_dino_dll_release_src", text)
        self.assertIn("_cmake_dino_dll_release_build", text)
        self.assertNotIn("Standalone版", text)

    def test_script_builds_release_package_and_reports(self) -> None:
        text = SCRIPT.read_text(encoding="utf-8")
        self.assertIn("CMAKE_BUILD_TYPE=Release", text)
        self.assertIn("$ReleaseVersion", text)
        self.assertIn("$versionTag", text)
        self.assertIn("DiplomacyTrainerDll-$versionTag.zip", text)
        self.assertIn("DiplomacyTrainer.dll", text)
        self.assertIn("DiplomacyTrainerInjector.exe", text)
        self.assertIn("managed-bridge-build", text)
        self.assertIn("DiplomacyTrainerManagedBridgeRuntime.dll", text)
        self.assertIn("DiplomacyTrainerManagedBridge.dll", text)
        self.assertIn("feature_manifest.json", text)
        self.assertIn("protocol.schema.json", text)
        self.assertIn("USAGE.md", text)
        self.assertIn("release-verification.json", text)
        self.assertIn("python-coverage.json", text)
        self.assertIn("DiplomacyTrainer.exe", text)
        self.assertIn("one-click", text)
        self.assertNotIn("Start-DiplomacyTrainer.ps1", text)
        self.assertNotIn("[int]$Pid", text)

    def test_cmake_presets_define_release_build(self) -> None:
        data = json.loads(PRESETS.read_text(encoding="utf-8"))
        configure = {preset["name"]: preset for preset in data["configurePresets"]}
        self.assertIn("mingw-release", configure)
        self.assertEqual("Release", configure["mingw-release"]["cacheVariables"]["CMAKE_BUILD_TYPE"])
        build = {preset["name"]: preset for preset in data["buildPresets"]}
        self.assertEqual("mingw-release", build["mingw-release"]["configurePreset"])


if __name__ == "__main__":
    unittest.main()
