from __future__ import annotations

import ctypes
import sys
from ctypes import wintypes
from dataclasses import dataclass
from pathlib import Path

import psutil


if sys.platform == "win32":
    kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
    ntdll = ctypes.WinDLL("ntdll", use_last_error=True)
    kernel32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel32.OpenProcess.restype = wintypes.HANDLE
    kernel32.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel32.CloseHandle.restype = wintypes.BOOL
    kernel32.ReadProcessMemory.argtypes = [
        wintypes.HANDLE,
        wintypes.LPCVOID,
        wintypes.LPVOID,
        ctypes.c_size_t,
        ctypes.POINTER(ctypes.c_size_t),
    ]
    kernel32.ReadProcessMemory.restype = wintypes.BOOL
    kernel32.WriteProcessMemory.argtypes = [
        wintypes.HANDLE,
        wintypes.LPVOID,
        wintypes.LPCVOID,
        ctypes.c_size_t,
        ctypes.POINTER(ctypes.c_size_t),
    ]
    kernel32.WriteProcessMemory.restype = wintypes.BOOL
    kernel32.VirtualProtectEx.argtypes = [
        wintypes.HANDLE,
        wintypes.LPVOID,
        ctypes.c_size_t,
        wintypes.DWORD,
        ctypes.POINTER(wintypes.DWORD),
    ]
    kernel32.VirtualProtectEx.restype = wintypes.BOOL
    kernel32.VirtualAllocEx.argtypes = [wintypes.HANDLE, wintypes.LPVOID, ctypes.c_size_t, wintypes.DWORD, wintypes.DWORD]
    kernel32.VirtualAllocEx.restype = wintypes.LPVOID
    kernel32.VirtualFreeEx.argtypes = [wintypes.HANDLE, wintypes.LPVOID, ctypes.c_size_t, wintypes.DWORD]
    kernel32.VirtualFreeEx.restype = wintypes.BOOL
    kernel32.VirtualQueryEx.argtypes = [wintypes.HANDLE, wintypes.LPCVOID, wintypes.LPVOID, ctypes.c_size_t]
    kernel32.VirtualQueryEx.restype = ctypes.c_size_t
    kernel32.CreateToolhelp32Snapshot.argtypes = [wintypes.DWORD, wintypes.DWORD]
    kernel32.CreateToolhelp32Snapshot.restype = wintypes.HANDLE
    ntdll.NtSuspendProcess.argtypes = [wintypes.HANDLE]
    ntdll.NtSuspendProcess.restype = wintypes.LONG
    ntdll.NtResumeProcess.argtypes = [wintypes.HANDLE]
    ntdll.NtResumeProcess.restype = wintypes.LONG
else:
    kernel32 = None
    ntdll = None


PROCESS_QUERY_INFORMATION = 0x0400
PROCESS_VM_OPERATION = 0x0008
PROCESS_VM_READ = 0x0010
PROCESS_VM_WRITE = 0x0020
PROCESS_SUSPEND_RESUME = 0x0800
PROCESS_ACCESS = PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_SUSPEND_RESUME

TH32CS_SNAPMODULE = 0x00000008
TH32CS_SNAPMODULE32 = 0x00000010
INVALID_HANDLE_VALUE = ctypes.c_void_p(-1).value
MAX_PATH = 260

MEM_COMMIT = 0x1000
MEM_RESERVE = 0x2000
MEM_RELEASE = 0x8000
MEM_PRIVATE = 0x20000
PAGE_NOACCESS = 0x01
PAGE_READWRITE = 0x04
PAGE_GUARD = 0x100
PAGE_EXECUTE_READWRITE = 0x40


class MODULEENTRY32W(ctypes.Structure):
    _fields_ = [
        ("dwSize", wintypes.DWORD),
        ("th32ModuleID", wintypes.DWORD),
        ("th32ProcessID", wintypes.DWORD),
        ("GlblcntUsage", wintypes.DWORD),
        ("ProccntUsage", wintypes.DWORD),
        ("modBaseAddr", ctypes.POINTER(ctypes.c_ubyte)),
        ("modBaseSize", wintypes.DWORD),
        ("hModule", wintypes.HMODULE),
        ("szModule", wintypes.WCHAR * 256),
        ("szExePath", wintypes.WCHAR * MAX_PATH),
    ]


class MEMORY_BASIC_INFORMATION(ctypes.Structure):
    _fields_ = [
        ("BaseAddress", wintypes.LPVOID),
        ("AllocationBase", wintypes.LPVOID),
        ("AllocationProtect", wintypes.DWORD),
        ("RegionSize", ctypes.c_size_t),
        ("State", wintypes.DWORD),
        ("Protect", wintypes.DWORD),
        ("Type", wintypes.DWORD),
    ]


@dataclass(frozen=True)
class MemoryRegion:
    base: int
    size: int
    protect: int
    type: int


if sys.platform == "win32":
    kernel32.Module32FirstW.argtypes = [wintypes.HANDLE, ctypes.POINTER(MODULEENTRY32W)]
    kernel32.Module32FirstW.restype = wintypes.BOOL
    kernel32.Module32NextW.argtypes = [wintypes.HANDLE, ctypes.POINTER(MODULEENTRY32W)]
    kernel32.Module32NextW.restype = wintypes.BOOL


@dataclass(frozen=True)
class ModuleInfo:
    name: str
    path: Path
    base: int
    size: int


def _require_windows() -> None:
    if sys.platform != "win32":
        raise RuntimeError("Windows process memory backend is only available on Windows")


def _raise_last_error() -> None:
    raise ctypes.WinError(ctypes.get_last_error())


def find_process_id(process_name: str) -> int | None:
    for process in psutil.process_iter(["pid", "name"]):
        if (process.info.get("name") or "").casefold() == process_name.casefold():
            return int(process.info["pid"])
    return None


def list_modules(pid: int) -> list[ModuleInfo]:
    _require_windows()
    snapshot = kernel32.CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid)
    if snapshot == INVALID_HANDLE_VALUE:
        _raise_last_error()
    try:
        entry = MODULEENTRY32W()
        entry.dwSize = ctypes.sizeof(MODULEENTRY32W)
        modules: list[ModuleInfo] = []
        if not kernel32.Module32FirstW(snapshot, ctypes.byref(entry)):
            return modules
        while True:
            modules.append(
                ModuleInfo(
                    name=entry.szModule,
                    path=Path(entry.szExePath),
                    base=ctypes.addressof(entry.modBaseAddr.contents),
                    size=int(entry.modBaseSize),
                )
            )
            if not kernel32.Module32NextW(snapshot, ctypes.byref(entry)):
                break
        return modules
    finally:
        kernel32.CloseHandle(snapshot)


def find_module(pid: int, module_name: str) -> ModuleInfo | None:
    for module in list_modules(pid):
        if module.name.casefold() == module_name.casefold():
            return module
    return None


class WinProcess:
    def __init__(self, pid: int):
        _require_windows()
        self.pid = pid
        self.handle = kernel32.OpenProcess(PROCESS_ACCESS, False, pid)
        if not self.handle:
            _raise_last_error()

    def close(self) -> None:
        if self.handle:
            kernel32.CloseHandle(self.handle)
            self.handle = None

    def __enter__(self) -> "WinProcess":
        return self

    def __exit__(self, *_exc) -> None:
        self.close()

    def read(self, address: int, size: int) -> bytes:
        buffer = (ctypes.c_ubyte * size)()
        read = ctypes.c_size_t()
        ok = kernel32.ReadProcessMemory(self.handle, ctypes.c_void_p(address), buffer, size, ctypes.byref(read))
        if not ok:
            _raise_last_error()
        return bytes(buffer[: read.value])

    def readable_private_regions(self, low: int = 0, high: int = 0x0000800000000000) -> list[MemoryRegion]:
        regions: list[MemoryRegion] = []
        address = low
        info = MEMORY_BASIC_INFORMATION()
        while address < high:
            result = kernel32.VirtualQueryEx(self.handle, ctypes.c_void_p(address), ctypes.byref(info), ctypes.sizeof(info))
            if not result:
                break
            base = int(info.BaseAddress or 0)
            size = int(info.RegionSize or 0)
            protect = int(info.Protect)
            region_type = int(info.Type)
            if (
                info.State == MEM_COMMIT
                and region_type == MEM_PRIVATE
                and not (protect & PAGE_NOACCESS)
                and not (protect & PAGE_GUARD)
                and size > 0
            ):
                regions.append(MemoryRegion(base, size, protect, region_type))
            next_address = base + size
            if next_address <= address:
                break
            address = next_address
        return regions

    def write(self, address: int, data: bytes) -> None:
        written = ctypes.c_size_t()
        buffer = (ctypes.c_ubyte * len(data)).from_buffer_copy(data)
        ok = kernel32.WriteProcessMemory(self.handle, ctypes.c_void_p(address), buffer, len(data), ctypes.byref(written))
        if not ok or written.value != len(data):
            _raise_last_error()

    def protect(self, address: int, size: int, protection: int) -> int:
        old = wintypes.DWORD()
        ok = kernel32.VirtualProtectEx(self.handle, ctypes.c_void_p(address), size, protection, ctypes.byref(old))
        if not ok:
            _raise_last_error()
        return int(old.value)

    def alloc_near(self, target_address: int, size: int = 0x1000) -> int:
        granularity = 0x10000
        base = target_address & ~(granularity - 1)
        max_distance = 0x70000000
        for delta in range(0, max_distance, granularity):
            for sign in (1, -1):
                candidate = base + (sign * delta)
                if candidate <= 0:
                    continue
                address = kernel32.VirtualAllocEx(
                    self.handle,
                    ctypes.c_void_p(candidate),
                    size,
                    MEM_COMMIT | MEM_RESERVE,
                    PAGE_EXECUTE_READWRITE,
                )
                if address:
                    return int(address)
        raise RuntimeError("could not allocate executable memory near target address")

    def free(self, address: int) -> None:
        if address:
            kernel32.VirtualFreeEx(self.handle, ctypes.c_void_p(address), 0, MEM_RELEASE)

    def suspend(self) -> None:
        if hasattr(ntdll, "NtSuspendProcess"):
            ntdll.NtSuspendProcess(self.handle)

    def resume(self) -> None:
        if hasattr(ntdll, "NtResumeProcess"):
            ntdll.NtResumeProcess(self.handle)
