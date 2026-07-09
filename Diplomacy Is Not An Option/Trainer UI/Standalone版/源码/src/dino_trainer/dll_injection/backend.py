from __future__ import annotations

from dataclasses import dataclass


@dataclass(frozen=True)
class DllInjectionBackend:
    """Placeholder boundary for the future injected DLL runtime."""

    loader_type: str = "dll_injection"

    def attach(self) -> None:
        raise NotImplementedError("DLL injection runtime is not implemented in the Python prototype")
