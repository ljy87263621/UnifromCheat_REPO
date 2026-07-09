"""DLL injection runtime boundary.

This package is reserved for the injected DLL implementation. The current
Python codebase can build and drive the Standalone runtime; injected DLL code
should reuse common manifests, feature metadata, localization keys, and UI
models from `dino_trainer.common`.
"""

from .backend import DllInjectionBackend

__all__ = ["DllInjectionBackend"]
