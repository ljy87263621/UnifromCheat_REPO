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
        self.assertIn("debug.resource.probe", commands)
        self.assertIn("debug.resource.writeProbe", commands)

    def test_schema_lists_current_runtime_error_codes(self) -> None:
        schema = json.loads(SCHEMA.read_text(encoding="utf-8"))
        codes = set(schema["$defs"]["response"]["properties"]["error"]["oneOf"][1]["properties"]["code"]["enum"])
        self.assertIn("hook_unresolved", codes)
        self.assertIn("resource_state_unresolved", codes)
        self.assertIn("debug_probe_unavailable", codes)


if __name__ == "__main__":
    unittest.main()
