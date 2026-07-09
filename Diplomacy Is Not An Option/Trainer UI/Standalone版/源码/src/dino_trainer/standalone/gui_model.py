from __future__ import annotations

from dataclasses import dataclass
from datetime import datetime
from enum import StrEnum
from pathlib import PureWindowsPath
from typing import Any

from ..common.features import RESOURCE_CAPTURE_HOOK_NAMES, RESOURCE_NAMES


RESOURCE_CAPTURE_HOOK_KEYS = RESOURCE_CAPTURE_HOOK_NAMES


class ConnectionState(StrEnum):
    DETACHED = "detached"
    SCANNING = "scanning"
    ATTACHED = "attached"
    FAILED = "failed"


class AdapterMode(StrEnum):
    BACKEND = "backend"
    MOCK = "mock"


class ResourceStatus(StrEnum):
    IDLE = "idle"
    READY = "ready"
    STALE = "stale"


@dataclass
class ProcessViewState:
    name: str = "Diplomacy is Not an Option.exe"
    pid: int | None = None
    module: str = "lib_burst_generated.dll"
    base: str = "0x00000000"


@dataclass
class HookViewState:
    id: str
    label_key: str
    description_key: str
    rva: str
    risk: str = "low"
    active: bool = False
    match_count: int | None = None
    ambiguous: bool = False
    selection_method: str = ""


@dataclass
class ResourceViewState:
    id: str
    label_key: str
    value: int = 9999
    address: str = "0x00000000"
    status: ResourceStatus = ResourceStatus.IDLE


@dataclass
class LogEntry:
    time: str
    level: str
    message: str


def format_address(value: int | None) -> str:
    if not value:
        return "0x00000000"
    return f"0x{int(value):X}"


def _module_name(path: str | None, fallback: str) -> str:
    if not path:
        return fallback
    return PureWindowsPath(path).name


class TrainerGuiModel:
    def __init__(self, max_logs: int = 120) -> None:
        self.max_logs = max_logs
        self.connection_state = ConnectionState.DETACHED
        self.adapter_mode = AdapterMode.BACKEND
        self.process = ProcessViewState()
        self.hooks: dict[str, HookViewState] = {
            "init": HookViewState("init", "resourceInit", "resourceInitDesc", "0x26B149"),
            "wood": HookViewState("wood", "wood", "resourceCaptureDesc", "0x1BE8C6"),
            "stone": HookViewState("stone", "stone", "resourceCaptureDesc", "0x1BE9A3"),
            "iron": HookViewState("iron", "iron", "resourceCaptureDesc", "0x26B069"),
            "research_read": HookViewState(
                "research_read",
                "researchRead",
                "researchReadDesc",
                "0x6D9D1F",
            ),
            "research_instant": HookViewState(
                "research_instant",
                "researchInstant",
                "researchInstantDesc",
                "0x6D9D1F",
                risk="medium",
            ),
        }
        self.resources: dict[str, ResourceViewState] = {
            name: ResourceViewState(name, name) for name in RESOURCE_NAMES
        }
        self.logs: list[LogEntry] = []

    @property
    def active_hook_count(self) -> int:
        return sum(1 for hook in self.hooks.values() if hook.active)

    @property
    def ready_resource_count(self) -> int:
        return sum(1 for resource in self.resources.values() if resource.status == ResourceStatus.READY)

    @property
    def research_instant_active(self) -> bool:
        hook = self.hooks.get("research_instant")
        return bool(hook and hook.active)

    @property
    def resource_capture_progress(self) -> str:
        active = sum(1 for key in RESOURCE_CAPTURE_HOOK_KEYS if key in self.hooks and self.hooks[key].active)
        return f"{active}/{len(RESOURCE_CAPTURE_HOOK_KEYS)}"

    @property
    def resource_capture_active(self) -> bool:
        return self.resource_capture_progress == f"{len(RESOURCE_CAPTURE_HOOK_KEYS)}/{len(RESOURCE_CAPTURE_HOOK_KEYS)}"

    def sync_definition(self, definition: dict[str, Any]) -> None:
        process = definition.get("process", {})
        self.process.name = str(process.get("name") or self.process.name)
        self.process.module = str(process.get("module") or self.process.module)

        previous_hooks = self.hooks
        hooks: dict[str, HookViewState] = {}
        for item in definition.get("hooks", ()):
            hook_id = str(item["id"])
            previous = previous_hooks.get(hook_id)
            hooks[hook_id] = HookViewState(
                id=hook_id,
                label_key=str(item.get("labelKey", hook_id)),
                description_key=str(item.get("descriptionKey", f"{hook_id}Desc")),
                rva=format_address(item.get("rva")),
                risk=str(item.get("risk", "low")),
                active=previous.active if previous else False,
                match_count=previous.match_count if previous else None,
                ambiguous=previous.ambiguous if previous else False,
                selection_method=previous.selection_method if previous else "",
            )
        if hooks:
            self.hooks = hooks

        previous_resources = self.resources
        resources: dict[str, ResourceViewState] = {}
        for item in definition.get("resources", ()):
            resource_id = str(item["id"])
            previous = previous_resources.get(resource_id)
            resources[resource_id] = ResourceViewState(
                id=resource_id,
                label_key=str(item.get("labelKey", resource_id)),
                value=previous.value if previous else 9999,
                address=previous.address if previous else "0x00000000",
                status=previous.status if previous else ResourceStatus.IDLE,
            )
        if resources:
            self.resources = resources

    def sync_status(self, status: dict[str, Any]) -> None:
        pid = status.get("pid")
        self.process.pid = int(pid) if pid else None
        self.process.module = _module_name(status.get("module"), self.process.module)
        self.process.base = format_address(status.get("module_base"))
        self.connection_state = ConnectionState.ATTACHED if self.process.pid else ConnectionState.DETACHED

        active = set(status.get("active", ()))
        for hook in self.hooks.values():
            hook.active = hook.id in active

        for name, item in status.get("resolved", {}).items():
            hook = self.hooks.get(str(name))
            if hook is None:
                continue
            hook.rva = format_address(getattr(item, "rva", None))
            hook.match_count = getattr(item, "match_count", None)
            hook.ambiguous = bool(getattr(item, "ambiguous", False))
            hook.selection_method = str(getattr(item, "selection_method", ""))

    def set_failed(self) -> None:
        self.connection_state = ConnectionState.FAILED

    def reset_detached(self) -> None:
        self.connection_state = ConnectionState.DETACHED
        self.process.pid = None
        self.process.base = "0x00000000"
        for hook in self.hooks.values():
            hook.active = False
        for resource in self.resources.values():
            resource.status = ResourceStatus.IDLE
            resource.address = "0x00000000"

    def update_resource(self, resource_id: str, address: int | None, value: int) -> None:
        resource = self.resources[resource_id]
        resource.address = format_address(address)
        resource.value = int(value)
        resource.status = ResourceStatus.READY

    def mark_resource_stale(self, resource_id: str) -> None:
        self.resources[resource_id].status = ResourceStatus.STALE

    def add_log(self, level: str, message: str) -> None:
        entry = LogEntry(datetime.now().strftime("%H:%M:%S"), level, message)
        self.logs.insert(0, entry)
        del self.logs[self.max_logs :]

    def clear_logs(self) -> None:
        self.logs.clear()
