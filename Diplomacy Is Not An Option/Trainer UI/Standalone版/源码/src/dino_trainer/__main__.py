from __future__ import annotations

import argparse
import json
from pathlib import Path

from .dll_injection.backend import DllInjectionBackend
from .ct_export import write_cheat_table


def _make_backend(backend_kind: str):
    if backend_kind == "dll-ipc":
        return DllInjectionBackend()
    from .standalone.backend import ExternalTrainerBackend

    return ExternalTrainerBackend()


def status_json(pid: int | None = None, backend_kind: str = "dll-ipc") -> str:
    backend = _make_backend(backend_kind)
    try:
        try:
            backend.attach(pid=pid)
        except RuntimeError as exc:
            return json.dumps(
                {
                    "ok": False,
                    "pid": pid,
                    "process": backend.process_name,
                    "error": str(exc),
                },
                ensure_ascii=False,
                indent=2,
            )
        status = backend.status()
        resolved = {
            name: {
                "rva": item.rva,
                "match_count": item.match_count,
                "ambiguous": item.ambiguous,
                "selection_method": item.selection_method,
            }
            for name, item in status["resolved"].items()
        }
        return json.dumps(
            {
                "pid": status["pid"],
                "module": status["module"],
                "module_base": status["module_base"],
                "resolved": resolved,
            },
            ensure_ascii=False,
            indent=2,
        )
    finally:
        backend.detach()


def main() -> int:
    parser = argparse.ArgumentParser(description="Standalone Diplomacy is Not an Option trainer.")
    parser.add_argument("--status", action="store_true", help="attach, resolve signatures, print JSON, and exit")
    parser.add_argument("--pid", type=int, default=None, help="target game PID")
    parser.add_argument(
        "--backend",
        choices=("dll-ipc", "external"),
        default="dll-ipc",
        help="runtime backend for the GUI; dll-ipc reuses the native DLL runtime",
    )
    parser.add_argument("--export-ct", type=Path, default=None, help="write the generated Cheat Engine table and exit")
    parser.add_argument("--bridge", action="store_true", help="start the local HTTP bridge for the Tauri UI demo")
    parser.add_argument("--bridge-port", type=int, default=8765, help="local HTTP bridge port")
    args = parser.parse_args()

    if args.bridge:
        from .standalone.bridge_api import run_bridge

        run_bridge(port=args.bridge_port)
        return 0

    if args.export_ct:
        write_cheat_table(args.export_ct)
        print(args.export_ct)
        return 0

    if args.status:
        print(status_json(pid=args.pid, backend_kind=args.backend))
        return 0
    from .standalone.gui import run_gui

    return run_gui(backend_kind=args.backend, pid=args.pid)


if __name__ == "__main__":
    raise SystemExit(main())
