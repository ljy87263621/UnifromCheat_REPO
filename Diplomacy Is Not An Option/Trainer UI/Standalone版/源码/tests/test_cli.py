from pathlib import Path

from dino_trainer import __main__ as cli


class _Resolved:
    rva = 0x111
    match_count = 1
    ambiguous = False
    selection_method = "test"


class FakeBackend:
    detached = False

    def attach(self, pid=None):
        self.pid = pid or 99

    def status(self):
        return {
            "pid": self.pid,
            "module": "burst.dll",
            "module_base": 0x1000,
            "resolved": {"init": _Resolved()},
        }

    def detach(self):
        self.detached = True


class FailingBackend:
    process_name = "Game.exe"

    def attach(self, pid=None):
        raise RuntimeError("Game.exe is not running")

    def detach(self):
        self.detached = True


def test_status_json_attaches_serializes_and_detaches(monkeypatch):
    monkeypatch.setattr(cli, "_make_backend", lambda _kind: FakeBackend())

    output = cli.status_json(pid=123)

    assert '"pid": 123' in output
    assert '"rva": 273' in output
    assert '"selection_method": "test"' in output


def test_status_json_reports_attach_error_as_json(monkeypatch):
    monkeypatch.setattr(cli, "_make_backend", lambda _kind: FailingBackend())

    output = cli.status_json(pid=123)

    assert '"ok": false' in output
    assert '"pid": 123' in output
    assert '"error": "Game.exe is not running"' in output


def test_main_exports_ct_and_exits(monkeypatch, tmp_path, capsys):
    output = tmp_path / "trainer.CT"

    def fake_write(path: Path):
        path.write_text("ct", encoding="utf-8")

    monkeypatch.setattr(cli, "write_cheat_table", fake_write)
    monkeypatch.setattr("sys.argv", ["dino_trainer", "--export-ct", str(output)])

    assert cli.main() == 0
    assert output.read_text(encoding="utf-8") == "ct"
    assert str(output) in capsys.readouterr().out


def test_main_status_branch_prints_json(monkeypatch, capsys):
    monkeypatch.setattr(cli, "_make_backend", lambda _kind: FakeBackend())
    monkeypatch.setattr("sys.argv", ["dino_trainer", "--status", "--pid", "321"])

    assert cli.main() == 0
    assert '"pid": 321' in capsys.readouterr().out


def test_main_bridge_branch_delegates_to_runner(monkeypatch):
    calls = []

    def fake_run_bridge(port: int):
        calls.append(port)

    import dino_trainer.standalone.bridge_api as bridge_api

    monkeypatch.setattr(bridge_api, "run_bridge", fake_run_bridge)
    monkeypatch.setattr("sys.argv", ["dino_trainer", "--bridge", "--bridge-port", "9999"])

    assert cli.main() == 0
    assert calls == [9999]
