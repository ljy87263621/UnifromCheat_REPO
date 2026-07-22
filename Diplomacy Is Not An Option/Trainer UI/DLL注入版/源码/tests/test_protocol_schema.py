from __future__ import annotations

import json
import unittest
from pathlib import Path


SCHEMA = Path(__file__).resolve().parents[1] / "ipc" / "protocol.schema.json"


class ProtocolSchemaTests(unittest.TestCase):
    def test_schema_lists_overlay_commands(self) -> None:
        schema = json.loads(SCHEMA.read_text(encoding="utf-8"))
        commands = set(schema["$defs"]["request"]["properties"]["command"]["enum"])
        self.assertIn("overlay.status", commands)
        self.assertIn("overlay.show", commands)
        self.assertIn("overlay.hide", commands)
        self.assertIn("overlay.toggle", commands)
        self.assertIn("feature.param.get", commands)
        self.assertIn("feature.param.set", commands)
        self.assertIn("feature.verify", commands)
        self.assertIn("feature.state", commands)
        self.assertIn("feature.set", commands)
        self.assertIn("hotkey.list", commands)
        self.assertIn("hotkey.set", commands)
        self.assertIn("hotkey.clear", commands)
        self.assertIn("hotkey.trigger", commands)
        self.assertIn("resource.batchWrite", commands)
        self.assertIn("debug.resource.probe", commands)
        self.assertIn("debug.resource.writeProbe", commands)
        self.assertIn("sponsor.status", commands)
        self.assertIn("sponsor.activate", commands)

    def test_schema_lists_current_runtime_error_codes(self) -> None:
        schema = json.loads(SCHEMA.read_text(encoding="utf-8"))
        codes = set(schema["$defs"]["response"]["properties"]["error"]["oneOf"][1]["properties"]["code"]["enum"])
        self.assertIn("hook_unresolved", codes)
        self.assertIn("resource_state_unresolved", codes)
        self.assertIn("managed_feature_unavailable", codes)
        self.assertIn("debug_probe_unavailable", codes)
        self.assertIn("hotkey_conflict", codes)
        self.assertIn("hotkey_unsupported", codes)
        self.assertIn("hotkey_registration_failed", codes)
        self.assertIn("sponsor_required", codes)
        self.assertIn("sponsor_activation_failed", codes)


if __name__ == "__main__":
    unittest.main()
