import json
from types import SimpleNamespace

import pytest

from dino_trainer.dll_injection import backend as dll_backend


def _response(payload=None):
    return {"ok": True, "payload": payload or {}}


def test_attach_starts_native_injector_loads_definition_and_hides_overlay(monkeypatch, tmp_path):
    injector = tmp_path / "DiplomacyTrainer.exe"
    runtime = tmp_path / "DiplomacyTrainer.dll"
    injector.touch()
    runtime.touch()
    commands = []

    monkeypatch.setattr(dll_backend, "_find_process_id", lambda _name: 2468)
    monkeypatch.setattr(
        dll_backend.subprocess,
        "run",
        lambda command, **_kwargs: SimpleNamespace(
            returncode=0,
            stdout=json.dumps({"ok": True, "pid": 2468, "pipe": r"\\.\pipe\DiplomacyTrainerDll.2468"}),
            stderr="",
        ),
    )

    def fake_pipe(_pipe, request):
        commands.append(request)
        if request["command"] == "definition":
            return _response({"features": {"research_instant": {}}})
        return _response()

    monkeypatch.setattr(dll_backend, "_pipe_request", fake_pipe)
    backend = dll_backend.DllInjectionBackend(injector, runtime)

    backend.attach()

    assert backend.pid == 2468
    assert backend.process == 2468
    assert backend.definition == {"features": {"research_instant": {}}}
    assert [request["command"] for request in commands] == ["definition", "overlay.hide"]


def test_status_maps_native_fields_and_resource_commands(monkeypatch, tmp_path):
    injector = tmp_path / "injector.exe"
    runtime = tmp_path / "runtime.dll"
    backend = dll_backend.DllInjectionBackend(injector, runtime)
    backend.pid = backend.process = 2468
    backend.pipe_name = r"\\.\pipe\DiplomacyTrainerDll.2468"
    requests = []

    def fake_pipe(_pipe, request):
        requests.append(request)
        command = request["command"]
        if command == "status":
            return _response(
                {
                    "module": "lib_burst_generated.dll",
                    "moduleBase": 1234,
                    "resolved": {"init": {"rva": 77, "matchCount": 1, "ambiguous": False, "selectionMethod": "aob"}},
                    "active": {"init": True, "research_instant": False},
                }
            )
        if command == "resource.read":
            return _response({"address": 4096, "value": 777})
        if command == "resource.write":
            return _response({"address": 4096})
        return _response()

    monkeypatch.setattr(dll_backend, "_pipe_request", fake_pipe)

    status = backend.status()
    assert status["module_base"] == 1234
    assert status["resolved"]["init"].rva == 77
    assert status["active"] == ["init"]
    assert backend.read_resource("wood") == (4096, 777)
    assert backend.write_resource("wood", 20) == 4096
    assert requests[-1]["payload"] == {"name": "wood", "value": 20}


def test_native_failure_and_detach_are_reported_without_leaving_attachment(monkeypatch, tmp_path):
    backend = dll_backend.DllInjectionBackend(tmp_path / "injector.exe", tmp_path / "runtime.dll")
    backend.pid = backend.process = 2468
    backend.pipe_name = r"\\.\pipe\DiplomacyTrainerDll.2468"
    requests = []

    def fake_pipe(_pipe, request):
        requests.append(request)
        if request["command"] == "definition":
            return {"ok": False, "error": {"message": "not licensed"}}
        return _response()

    monkeypatch.setattr(dll_backend, "_pipe_request", fake_pipe)
    with pytest.raises(RuntimeError, match="not licensed"):
        backend._command("definition")

    backend.detach()
    assert requests[-1]["command"] == "shutdown"
    assert requests[-1]["payload"] == {"restore": True}
    assert backend.pid is None
    assert backend.pipe_name is None
