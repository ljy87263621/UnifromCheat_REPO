from __future__ import annotations

import json
import threading
from urllib import request

from dino_trainer.standalone import bridge_api


class _Resolved:
    rva = 0x1234
    match_count = 2
    ambiguous = True
    selection_method = "candidate_index:0"


class FakeBackend:
    process_name = "Game.exe"
    module_name = "burst.dll"

    def __init__(self):
        self.closed = False
        self.active = set()
        self.attached = False

    def attach(self, pid=None):
        self.attached = True

    def detach(self):
        self.attached = False
        self.active.clear()

    def status(self):
        return {
            "pid": 2468 if self.attached else None,
            "module": r"C:\Game\burst.dll" if self.attached else None,
            "module_base": 0x100000 if self.attached else None,
            "resolved": {"init": _Resolved()} if self.attached else {},
            "active": sorted(self.active),
        }

    def enable_hook(self, name):
        self.active.add(name)

    def disable_hook(self, name):
        self.active.discard(name)

    def read_resource(self, name):
        return 0x200000, 456

    def write_resource(self, name, value):
        return 0x300000


def _json(method: str, url: str, payload=None):
    data = None if payload is None else json.dumps(payload).encode("utf-8")
    req = request.Request(url, data=data, method=method, headers={"Content-Type": "application/json"})
    with request.urlopen(req, timeout=5) as response:
        return json.loads(response.read().decode("utf-8"))


def test_definition_json_exposes_process_hooks_and_resources(monkeypatch):
    monkeypatch.setattr(bridge_api, "ExternalTrainerBackend", FakeBackend)

    definition = bridge_api._definition_to_json()

    assert definition["process"] == {"name": "Game.exe", "module": "burst.dll"}
    assert [hook["id"] for hook in definition["hooks"]] == ["init", "wood", "stone", "iron", "research_instant"]
    assert {resource["id"] for resource in definition["resources"]} == {"food", "wood", "stone", "iron", "crystal", "coin"}
    assert [feature["id"] for feature in definition["expansions"][:6]] == [
        "instant_build",
        "resource_gain_multiplier",
        "free_build_train",
        "research_speed_multiplier",
        "resource_capacity_multiplier",
        "instant_train",
    ]
    assert definition["expansions"][0]["externalStatus"] == "experimental"


def test_bridge_server_handles_status_hook_and_resource_requests(monkeypatch):
    monkeypatch.setattr(bridge_api, "ExternalTrainerBackend", FakeBackend)
    server = bridge_api.TrainerBridgeServer(("127.0.0.1", 0))
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    base = f"http://127.0.0.1:{server.server_port}"
    try:
        assert _json("GET", f"{base}/health")["runtime"] == "python-bridge"

        attach = _json("POST", f"{base}/attach", {})
        assert attach["status"]["pid"] == 2468

        hook = _json("POST", f"{base}/hook", {"name": "init", "enabled": True})
        assert hook["status"]["active"] == ["init"]

        read = _json("POST", f"{base}/resource/read", {"name": "food"})
        assert read["address"] == 0x200000
        assert read["value"] == 456

        write = _json("POST", f"{base}/resource/write", {"name": "food", "value": 999})
        assert write["address"] == 0x300000

        detach = _json("POST", f"{base}/detach", {})
        assert detach["status"]["pid"] is None
    finally:
        server.shutdown()
        server.server_close()
        thread.join(timeout=5)
