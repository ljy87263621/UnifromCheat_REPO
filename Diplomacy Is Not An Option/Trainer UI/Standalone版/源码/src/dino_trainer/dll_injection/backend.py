from __future__ import annotations

from dataclasses import dataclass
import ctypes
import csv
from io import StringIO
import json
import os
from pathlib import Path
import subprocess
from typing import Any

@dataclass(frozen=True)
class ResolvedFeature:
    rva: int
    match_count: int
    ambiguous: bool
    selection_method: str


def _default_release_dir() -> Path:
    # Keep the adapter tied to the checked-in DNO release layout.
    return Path(__file__).resolve().parents[5] / "DLL注入版" / "构建产物" / "release" / "v0.3.4"


def _find_process_id(process_name: str) -> int | None:
    """Find the target with Windows' built-in tasklist, without the legacy psutil dependency."""
    completed = subprocess.run(
        ["tasklist", "/FI", f"IMAGENAME eq {process_name}", "/FO", "CSV", "/NH"],
        capture_output=True,
        text=True,
        check=False,
    )
    if completed.returncode != 0:
        return None
    for row in csv.reader(StringIO(completed.stdout)):
        if len(row) >= 2 and row[0].casefold() == process_name.casefold():
            try:
                return int(row[1])
            except ValueError:
                return None
    return None


def _pipe_request(pipe_name: str, request: dict[str, Any]) -> dict[str, Any]:
    """Send one JSON-line request to the DLL's one-request-per-connection pipe."""
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    create_file = kernel32.CreateFileW
    create_file.argtypes = (ctypes.c_wchar_p, ctypes.c_ulong, ctypes.c_ulong, ctypes.c_void_p, ctypes.c_ulong, ctypes.c_ulong, ctypes.c_void_p)
    create_file.restype = ctypes.c_void_p
    write_file = kernel32.WriteFile
    write_file.argtypes = (ctypes.c_void_p, ctypes.c_void_p, ctypes.c_ulong, ctypes.POINTER(ctypes.c_ulong), ctypes.c_void_p)
    write_file.restype = ctypes.c_bool
    read_file = kernel32.ReadFile
    read_file.argtypes = (ctypes.c_void_p, ctypes.c_void_p, ctypes.c_ulong, ctypes.POINTER(ctypes.c_ulong), ctypes.c_void_p)
    read_file.restype = ctypes.c_bool
    close_handle = kernel32.CloseHandle
    close_handle.argtypes = (ctypes.c_void_p,)
    close_handle.restype = ctypes.c_bool

    handle = create_file(
        pipe_name,
        0xC0000000,  # GENERIC_READ | GENERIC_WRITE
        0,
        None,
        3,  # OPEN_EXISTING
        0,
        None,
    )
    invalid = ctypes.c_void_p(-1).value
    if handle == invalid:
        error = ctypes.get_last_error()
        raise OSError(error, f"could not open DLL IPC pipe {pipe_name!r}")

    try:
        encoded = (json.dumps(request, separators=(",", ":")) + "\n").encode("utf-8")
        written = ctypes.c_ulong(0)
        if not write_file(handle, encoded, len(encoded), ctypes.byref(written), None):
            raise ctypes.WinError(ctypes.get_last_error())
        buffer = ctypes.create_string_buffer(65536)
        read = ctypes.c_ulong(0)
        if not read_file(handle, buffer, len(buffer) - 1, ctypes.byref(read), None):
            raise ctypes.WinError(ctypes.get_last_error())
        raw = buffer.raw[: read.value].decode("utf-8").strip()
        if not raw:
            raise RuntimeError("DLL IPC returned an empty response")
        response = json.loads(raw)
        if not isinstance(response, dict):
            raise RuntimeError("DLL IPC returned a non-object response")
        return response
    finally:
        close_handle(handle)


class DllInjectionBackend:
    """Standalone control surface backed by the tested native DLL runtime."""

    process_name = "Diplomacy is Not an Option.exe"
    module_name = "lib_burst_generated.dll"
    supports_raw_research_write = False

    def __init__(self, injector_path: str | Path | None = None, dll_path: str | Path | None = None):
        release = _default_release_dir()
        self.injector_path = Path(injector_path or os.environ.get("DINO_TRAINER_INJECTOR", release / "DiplomacyTrainer.exe"))
        self.dll_path = Path(dll_path or os.environ.get("DINO_TRAINER_DLL", release / "DiplomacyTrainer.dll"))
        self.pid: int | None = None
        self.pipe_name: str | None = None
        self.process: int | None = None
        self.definition: dict[str, Any] = {}

    def attach(self, pid: int | None = None) -> None:
        target_pid = pid or _find_process_id(self.process_name)
        if target_pid is None:
            raise RuntimeError(f"{self.process_name} is not running")
        if not self.injector_path.is_file():
            raise RuntimeError(f"DLL injector not found: {self.injector_path}")
        if not self.dll_path.is_file():
            raise RuntimeError(f"DLL runtime not found: {self.dll_path}")
        self.detach()
        command = [str(self.injector_path), "--pid", str(target_pid), "--dll", str(self.dll_path)]
        try:
            completed = subprocess.run(command, capture_output=True, text=True, timeout=15, check=False)
        except OSError as exc:
            raise RuntimeError(f"could not start DLL injector: {exc}") from exc
        if completed.returncode != 0:
            detail = (completed.stdout or completed.stderr).strip()
            raise RuntimeError(detail or f"DLL injector exited with {completed.returncode}")
        try:
            result = json.loads(completed.stdout)
        except json.JSONDecodeError as exc:
            raise RuntimeError("DLL injector returned invalid JSON") from exc
        if not result.get("ok"):
            raise RuntimeError(result.get("error", {}).get("message", "DLL injection failed"))
        self.pid = int(result.get("pid", target_pid))
        self.process = self.pid
        self.pipe_name = str(result.get("pipe") or rf"\\.\pipe\DiplomacyTrainerDll.{self.pid}")
        self.definition = self._command("definition").get("payload") or {}
        self._command("overlay.hide")

    def detach(self) -> None:
        if self.pipe_name:
            try:
                self._command("shutdown", {"restore": True})
            except Exception:
                pass
        self.pid = None
        self.process = None
        self.pipe_name = None
        self.definition = {}

    def _command(self, command: str, payload: dict[str, Any] | None = None) -> dict[str, Any]:
        if not self.pipe_name:
            raise RuntimeError("DLL runtime is not attached")
        response = _pipe_request(
            self.pipe_name,
            {"id": f"standalone-{command}", "command": command, "payload": payload or {}},
        )
        if not response.get("ok"):
            error = response.get("error") or {}
            raise RuntimeError(error.get("message") or error.get("code") or f"DLL command {command} failed")
        return response

    def status(self) -> dict[str, Any]:
        if not self.pipe_name:
            return {
                "pid": None,
                "module": None,
                "module_base": None,
                "resolved": {},
                "active": [],
            }
        payload = self._command("status").get("payload") or {}
        resolved = {
            name: ResolvedFeature(
                rva=int(item.get("rva", 0)),
                match_count=int(item.get("matchCount", 0)),
                ambiguous=bool(item.get("ambiguous", False)),
                selection_method=str(item.get("selectionMethod", "")),
            )
            for name, item in (payload.get("resolved") or {}).items()
        }
        active_map = payload.get("active") or {}
        active = [name for name, enabled in active_map.items() if enabled]
        return {
            "pid": self.pid,
            "module": payload.get("module"),
            "module_base": payload.get("moduleBase"),
            "resolved": resolved,
            "active": active,
        }

    def enable_hook(self, name: str) -> None:
        self._command("hook.set", {"name": name, "enabled": True, "userConfirmed": True})

    def disable_hook(self, name: str) -> None:
        self._command("hook.set", {"name": name, "enabled": False, "userConfirmed": True})

    def read_resource(self, name: str) -> tuple[int, int]:
        payload = self._command("resource.read", {"name": name}).get("payload") or {}
        return int(payload["address"]), int(payload["value"])

    def write_resource(self, name: str, value: int) -> int:
        payload = self._command("resource.write", {"name": name, "value": int(value)}).get("payload") or {}
        return int(payload["address"])

    def read_hook_slots(self, feature_name: str) -> dict[str, int]:
        raise RuntimeError(f"DLL runtime does not expose raw hook slots ({feature_name})")

    def write_float(self, address: int, value: float) -> None:
        raise RuntimeError("DLL runtime owns research writes; raw external writes are unavailable")
