from __future__ import annotations

from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import argparse
import json
from typing import Any
from urllib.parse import urlparse

from ..common.features import (
    BRIDGE_HOOK_NAMES,
    FEATURE_SPECS,
    RESOURCE_NAMES,
    RESOURCE_STATE_BACKED_NAMES,
    RESOURCE_STATE_OFFSETS,
    RESOURCE_VALUE_PATHS,
    SDK_EXPANSION_FEATURES,
)
from .backend import ExternalTrainerBackend


class BridgeState:
    def __init__(self) -> None:
        self.backend = ExternalTrainerBackend()

    def close(self) -> None:
        self.backend.detach()


def _resolved_to_json(status: dict[str, Any]) -> dict[str, Any]:
    resolved = {}
    for name, item in status["resolved"].items():
        resolved[name] = {
            "rva": item.rva,
            "matchCount": item.match_count,
            "ambiguous": item.ambiguous,
            "selectionMethod": item.selection_method,
        }
    return {
        "pid": status["pid"],
        "module": status["module"],
        "moduleBase": status["module_base"],
        "resolved": resolved,
        "active": status["active"],
    }


def _definition_to_json() -> dict[str, Any]:
    hook_labels = {
        "init": ("init", "initDesc"),
        "wood": ("wood", "resourceCaptureDesc"),
        "stone": ("stone", "resourceCaptureDesc"),
        "iron": ("iron", "resourceCaptureDesc"),
        "research_instant": ("researchInstant", "researchInstantDesc"),
    }
    resources = []
    for name in RESOURCE_NAMES:
        if name in RESOURCE_STATE_BACKED_NAMES:
            resources.append(
                {
                    "id": name,
                    "labelKey": name,
                    "featureName": "resource_state",
                    "slots": (),
                    "dynamicOffset": RESOURCE_STATE_OFFSETS[name],
                    "constantOffset": 0,
                }
            )
            continue
        path = RESOURCE_VALUE_PATHS[name]
        resources.append(
            {
                "id": name,
                "labelKey": name,
                "featureName": path.feature_name,
                "slots": path.slots,
                "dynamicOffset": path.dynamic_offset,
                "constantOffset": path.constant_offset,
            }
        )
    return {
        "process": {
            "name": ExternalTrainerBackend.process_name,
            "module": ExternalTrainerBackend.module_name,
        },
        "hooks": [
            {
                "id": name,
                "labelKey": hook_labels[name][0],
                "descriptionKey": hook_labels[name][1],
                "rva": FEATURE_SPECS[name].rva_hint,
                "risk": "medium" if name == "research_instant" else "low",
            }
            for name in BRIDGE_HOOK_NAMES
        ],
        "resources": resources,
        "expansions": [
            {
                "id": feature.id,
                "labelKey": feature.label_key,
                "displayName": feature.display_name,
                "priority": feature.priority,
                "externalStatus": feature.external_status,
                "externalStrategy": feature.external_strategy,
                "internalStrategy": feature.internal_strategy,
                "sdkClues": feature.sdk_clues,
                "hookFeatureNames": feature.hook_feature_names,
            }
            for feature in SDK_EXPANSION_FEATURES
        ],
    }


class TrainerBridgeHandler(BaseHTTPRequestHandler):
    server_version = "DiplomacyTrainerBridge/0.1"

    @property
    def state(self) -> BridgeState:
        return self.server.state  # type: ignore[attr-defined]

    def do_OPTIONS(self) -> None:
        self._send_json({"ok": True})

    def do_GET(self) -> None:
        path = urlparse(self.path).path
        try:
            if path == "/health":
                self._send_json({"ok": True, "runtime": "python-bridge"})
            elif path == "/definition":
                self._send_json({"ok": True, "definition": _definition_to_json()})
            elif path == "/status":
                self._send_json({"ok": True, "status": _resolved_to_json(self.state.backend.status())})
            else:
                self._send_json({"ok": False, "error": f"unknown endpoint: {path}"}, status=404)
        except Exception as exc:
            self._send_json({"ok": False, "error": str(exc)}, status=500)

    def do_POST(self) -> None:
        path = urlparse(self.path).path
        payload = self._read_payload()
        try:
            if path == "/attach":
                self.state.backend.attach(pid=payload.get("pid"))
                self._send_json({"ok": True, "status": _resolved_to_json(self.state.backend.status())})
            elif path == "/detach":
                self.state.backend.detach()
                self._send_json({"ok": True, "status": _resolved_to_json(self.state.backend.status())})
            elif path == "/hook":
                name = str(payload["name"])
                enabled = bool(payload["enabled"])
                if enabled:
                    self.state.backend.enable_hook(name)
                else:
                    self.state.backend.disable_hook(name)
                self._send_json({"ok": True, "status": _resolved_to_json(self.state.backend.status())})
            elif path == "/resource/read":
                name = str(payload["name"])
                address, value = self.state.backend.read_resource(name)
                self._send_json({"ok": True, "name": name, "address": address, "value": value})
            elif path == "/resource/write":
                name = str(payload["name"])
                value = int(payload["value"])
                address = self.state.backend.write_resource(name, value)
                self._send_json({"ok": True, "name": name, "address": address, "value": value})
            else:
                self._send_json({"ok": False, "error": f"unknown endpoint: {path}"}, status=404)
        except Exception as exc:
            self._send_json({"ok": False, "error": str(exc)}, status=400)

    def log_message(self, format: str, *args: Any) -> None:
        return

    def _read_payload(self) -> dict[str, Any]:
        length = int(self.headers.get("Content-Length", "0") or "0")
        if length == 0:
            return {}
        raw = self.rfile.read(length)
        return json.loads(raw.decode("utf-8"))

    def _send_json(self, payload: dict[str, Any], status: int = 200) -> None:
        body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Access-Control-Allow-Origin", self.headers.get("Origin", "*"))
        self.send_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
        self.send_header("Access-Control-Allow-Headers", "Content-Type")
        self.end_headers()
        self.wfile.write(body)


class TrainerBridgeServer(ThreadingHTTPServer):
    def __init__(self, server_address: tuple[str, int]):
        super().__init__(server_address, TrainerBridgeHandler)
        self.state = BridgeState()

    def server_close(self) -> None:
        self.state.close()
        super().server_close()


def run_bridge(host: str = "127.0.0.1", port: int = 8765) -> None:
    server = TrainerBridgeServer((host, port))
    print(f"Diplomacy trainer bridge listening on http://{host}:{port}", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()


def main() -> int:
    parser = argparse.ArgumentParser(description="Local HTTP bridge for the Diplomacy trainer UI demo.")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8765)
    args = parser.parse_args()
    run_bridge(host=args.host, port=args.port)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
