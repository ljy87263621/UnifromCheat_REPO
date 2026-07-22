from __future__ import annotations

import json
import sys
from pathlib import Path
from typing import Any


SOURCE_ROOT = Path(__file__).resolve().parents[3] / "Standalone版" / "源码"
OUTPUT_ROOT = Path(__file__).resolve().parents[1]
MANIFEST_PATH = OUTPUT_ROOT / "ipc" / "feature_manifest.json"
HEADER_PATH = (
    OUTPUT_ROOT
    / "native"
    / "DiplomacyTrainerDll"
    / "include"
    / "diplomacy"
    / "generated"
    / "features.hpp"
)
DLL_EXCLUDED_SIGNATURE_NAMES = {"crystal", "coin"}
DLL_RESOURCE_NAMES = ("food", "wood", "stone", "iron", "soul", "coin")
RESOURCE_STATE_FEATURE_NAME = "resource_state"
PARAMETER_DEFINITIONS: dict[str, dict[str, Any]] = {
    "resource_gain_multiplier": {
        "labelKey": "resourceGainMultiplier",
        "valueType": "float",
        "control": "slider-input",
        "default": 1.0,
        "min": 1.0,
        "max": 10.0,
        "step": 1.0,
        "unit": "x",
        "status": "runtime-ready",
        "allowedValues": [1.0, 2.0, 5.0, 10.0],
        "appliedWhen": "managed-semantic-ecs-tick",
        "description": "Managed bridge compensates positive ECS resource deltas during feature.tick; costs and negative deltas are left unchanged.",
    },
    "research_speed_multiplier": {
        "labelKey": "researchSpeedMultiplier",
        "valueType": "float",
        "control": "slider-input",
        "default": 1.0,
        "min": 1.0,
        "max": 10.0,
        "step": 1.0,
        "unit": "x",
        "status": "runtime-ready",
        "allowedValues": [1.0, 2.0, 5.0, 10.0],
        "appliedWhen": "managed-semantic-ecs",
        "description": "Managed bridge writes ResearchContainerSingleton.Container.ResearchSpeed and restores the original value when reset.",
    },
    "resource_capacity_multiplier": {
        "labelKey": "resourceCapacityMultiplier",
        "valueType": "float",
        "control": "slider-input",
        "default": 1.0,
        "min": 1.0,
        "max": 10.0,
        "step": 1.0,
        "unit": "x",
        "status": "runtime-ready",
        "allowedValues": [1.0, 2.0, 5.0, 10.0],
        "appliedWhen": "managed-semantic-ecs",
        "description": "Managed bridge backs up StorageBase blobs, scales capacity fields, and restores originals when reset.",
    },
}
HOTKEY_DEFINITIONS: list[dict[str, Any]] = [
    {
        "id": "overlay.toggle",
        "labelKey": "overlayToggle",
        "displayName": "Toggle overlay",
        "defaultBinding": "F10",
        "global": True,
        "editable": True,
        "status": "confirmed",
        "command": "overlay.toggle",
        "target": "",
        "value": 0.0,
    },
    {
        "id": "overlay.show",
        "labelKey": "overlayShow",
        "displayName": "Show overlay",
        "defaultBinding": "",
        "global": True,
        "editable": True,
        "status": "confirmed",
        "command": "overlay.show",
        "target": "",
        "value": 0.0,
    },
    {
        "id": "overlay.hide",
        "labelKey": "overlayHide",
        "displayName": "Hide overlay",
        "defaultBinding": "",
        "global": True,
        "editable": True,
        "status": "confirmed",
        "command": "overlay.hide",
        "target": "",
        "value": 0.0,
    },
    {
        "id": "section.resources.toggle",
        "labelKey": "sectionResourcesToggle",
        "displayName": "Collapse resources",
        "defaultBinding": "",
        "global": False,
        "editable": True,
        "status": "confirmed",
        "command": "section.toggle",
        "target": "resources",
        "value": 0.0,
    },
    {
        "id": "section.parameters.toggle",
        "labelKey": "sectionParametersToggle",
        "displayName": "Collapse multipliers",
        "defaultBinding": "",
        "global": False,
        "editable": True,
        "status": "confirmed",
        "command": "section.toggle",
        "target": "parameters",
        "value": 0.0,
    },
    {
        "id": "section.experimental.toggle",
        "labelKey": "sectionExperimentalToggle",
        "displayName": "Collapse experimental",
        "defaultBinding": "",
        "global": False,
        "editable": True,
        "status": "confirmed",
        "command": "section.toggle",
        "target": "experimental",
        "value": 0.0,
    },
    {
        "id": "hook.research_instant.toggle",
        "labelKey": "researchInstantHotkey",
        "displayName": "Toggle instant research",
        "defaultBinding": "",
        "global": True,
        "editable": True,
        "status": "confirmed",
        "command": "hook.toggle",
        "target": "research_instant",
        "value": 0.0,
    },
    {
        "id": "feature.instant_build.toggle",
        "labelKey": "instantBuildHotkey",
        "displayName": "Toggle instant build",
        "defaultBinding": "",
        "global": True,
        "editable": True,
        "status": "experimental",
        "command": "feature.toggle",
        "target": "instant_build",
        "value": 0.0,
    },
    {
        "id": "feature.instant_train.toggle",
        "labelKey": "instantTrainHotkey",
        "displayName": "Toggle instant train",
        "defaultBinding": "",
        "global": True,
        "editable": True,
        "status": "experimental",
        "command": "feature.toggle",
        "target": "instant_train",
        "value": 0.0,
    },
    {
        "id": "feature.free_build_train.toggle",
        "labelKey": "freeBuildTrainHotkey",
        "displayName": "Toggle free build/train",
        "defaultBinding": "",
        "global": True,
        "editable": True,
        "status": "experimental",
        "command": "feature.toggle",
        "target": "free_build_train",
        "value": 0.0,
    },
    {
        "id": "param.resource_gain_multiplier.2x",
        "labelKey": "resourceGain2xHotkey",
        "displayName": "Resource gain 2x",
        "defaultBinding": "",
        "global": True,
        "editable": True,
        "status": "runtime-ready",
        "command": "feature.param.set",
        "target": "resource_gain_multiplier",
        "value": 2.0,
    },
    {
        "id": "param.research_speed_multiplier.2x",
        "labelKey": "researchSpeed2xHotkey",
        "displayName": "Research speed 2x",
        "defaultBinding": "",
        "global": True,
        "editable": True,
        "status": "runtime-ready",
        "command": "feature.param.set",
        "target": "research_speed_multiplier",
        "value": 2.0,
    },
]
EXPANSION_VERIFICATION_NOTES: dict[str, list[str]] = {
    "instant_build": [
        "Managed bridge auto-enters MissionType.Sandbox, writes SandboxCheats.immediateConstruction, then proxies the native effect on ConstructionWorkCollector.",
        "The bridge captures/restores missionConfiguration.type and sandboxOverride when the last managed sandbox cheat is disabled.",
        "Verify ConstructionWorkCollector reaches completion and building becomes usable.",
    ],
    "resource_gain_multiplier": [
        "Managed bridge captures resource snapshots and compensates only positive deltas during feature.tick.",
        "Verify building/training/research costs and negative deltas are not multiplied.",
        "Cross-check worker delivery and production gains against the displayed resource values.",
    ],
    "free_build_train": [
        "Managed bridge auto-enters MissionType.Sandbox, writes SandboxCheats.freeConstructionAndTrain, then proxies price effects through PriceBase blobs.",
        "Turning the feature off or shutting down must restore sandboxOverride and every captured PriceBase blob reference.",
        "Verify ResourcesChangeTracker.Enough, SpentCurrent, BuildResourcesCoefficients, and ArmyTrainingSystem stay in sync.",
        "Do not publish if UI says affordable but click execution still fails.",
    ],
    "research_speed_multiplier": [
        "Managed bridge writes ResearchContainerSingleton.Container.ResearchSpeed from the game main thread.",
        "Resetting the multiplier to 1x must restore the original research speed value.",
        "Verify completeResearches is updated and unlocked tech is usable, not just progress UI.",
    ],
    "resource_capacity_multiplier": [
        "Managed bridge backs up StorageBase blobs and scales capacity fields on per-entity replacement blobs.",
        "Resetting the multiplier to 1x must restore every captured StorageBase blob reference.",
        "Verify storage UI, actual storage acceptance, and overflow checks agree.",
    ],
    "instant_train": [
        "Managed bridge auto-enters MissionType.Sandbox, writes SandboxCheats.immediateTrain, then proxies training completion through UnitTrainingProcess.",
        "Verify unit entity spawns and queue state clears, not just progress bar.",
    ],
    "sandbox_mode": [
        "Managed bridge path temporarily changes CurrentSettingsSingleton.missionConfiguration.type to Sandbox on the game main thread.",
        "If sandboxOverride is missing, the bridge creates a minimal runtime SandboxOverride so SandboxCheats can be read by game systems.",
        "The original mission type and sandboxOverride are captured and restored by sandbox_mode off or shutdown.",
        "Overlay does not expose sandbox_mode as a standalone card; native sandbox cheat toggles use this path only while active and restore it when the last one is disabled.",
        "Responses expose trainerOverride so callers can distinguish game Sandbox state from trainer overrides.",
    ],
    "army_population_limit": [
        "CE/Burst: locate UpdateArmyLimitJob and related population limit writes.",
        "Verify actual recruit/resident checks use the patched limit.",
    ],
    "food_consumption_multiplier": [
        "CE/Burst: locate FoodConsumingSystem.ProcessHungryCitizensJob consumption delta.",
        "Only reduce consumption; do not skip hunger/death event accounting.",
    ],
    "fast_repair": [
        "CE/Burst: locate AutoRepairTrackSystem.AutoRepair_Per_Building_Job progress delta.",
        "Verify repair command state and resource costs remain coherent.",
    ],
    "friendly_invincible": [
        "Needs entity ownership/faction filter before any damage prevention patch.",
        "Prefer managed/BepInEx-style semantic hook over a broad damage AOB patch.",
    ],
}

MANAGED_RUNTIME_FEATURES: dict[str, dict[str, str]] = {
    "sandbox_mode": {
        "status": "experimental",
        "externalStatus": "experimental",
        "externalStrategy": "managed_sandbox_mode_bridge",
        "internalStrategy": "Managed bridge temporarily sets missionConfiguration.type to Sandbox, creates a minimal sandboxOverride when absent, and restores both on shutdown.",
    },
    "instant_build": {
        "status": "experimental",
        "externalStatus": "experimental",
        "externalStrategy": "managed_auto_sandbox_cheat_proxy",
        "internalStrategy": "Managed bridge temporarily changes MissionType to Sandbox, writes SandboxCheats.immediateConstruction, applies the construction ECS proxy, and restores when no managed sandbox cheat remains.",
    },
    "instant_train": {
        "status": "experimental",
        "externalStatus": "experimental",
        "externalStrategy": "managed_auto_sandbox_cheat_proxy",
        "internalStrategy": "Managed bridge temporarily changes MissionType to Sandbox, writes SandboxCheats.immediateTrain, applies the training ECS proxy, and restores when no managed sandbox cheat remains.",
    },
    "free_build_train": {
        "status": "experimental",
        "externalStatus": "experimental",
        "externalStrategy": "managed_auto_sandbox_cheat_proxy",
        "internalStrategy": "Managed bridge temporarily changes MissionType to Sandbox, writes SandboxCheats.freeConstructionAndTrain, applies zero-cost PriceBase proxy blobs, and restores originals.",
    },
    "resource_gain_multiplier": {
        "status": "runtime-ready",
        "externalStatus": "runtime-ready",
        "externalStrategy": "managed_semantic_ecs_param_bridge",
        "internalStrategy": "Managed bridge tracks resource snapshots and writes positive-delta compensation during feature.tick.",
    },
    "research_speed_multiplier": {
        "status": "runtime-ready",
        "externalStatus": "runtime-ready",
        "externalStrategy": "managed_semantic_ecs_param_bridge",
        "internalStrategy": "Managed bridge writes ResearchContainerSingleton.Container.ResearchSpeed and restores the original value when reset.",
    },
    "resource_capacity_multiplier": {
        "status": "runtime-ready",
        "externalStatus": "runtime-ready",
        "externalStrategy": "managed_semantic_ecs_param_bridge",
        "internalStrategy": "Managed bridge replaces StorageBase capacity blobs with scaled runtime blobs and restores originals when reset.",
    },
}

EXTRA_DLL_EXPANSIONS: list[dict[str, Any]] = [
    {
        "id": "sandbox_mode",
        "labelKey": "sandboxMode",
        "displayName": "Sandbox mode",
        "priority": 0,
        "status": "experimental",
        "externalStatus": "experimental",
        "externalStrategy": "managed_sandbox_mode_bridge",
        "internalStrategy": "Managed bridge temporarily sets missionConfiguration.type to Sandbox, creates a minimal sandboxOverride when absent, and restores both on shutdown.",
        "uiVisible": False,
        "sdkClues": [
            "Components.SingletonComponents.CurrentSettingsSingleton",
            "ScriptableObjectDefinitions.MissionConfiguration.MissionType.Sandbox",
            "ScriptableObjectDefinitions.ConfigOverrides.SandboxOverride",
            "ScriptableObjectDefinitions.ConfigOverrides.SandboxCheats",
        ],
        "hookFeatureNames": ["sandbox_mode"],
        "parameters": [],
        "verificationNotes": EXPANSION_VERIFICATION_NOTES["sandbox_mode"],
    }
]


def _load_features_module() -> Any:
    sys.path.insert(0, str(SOURCE_ROOT / "src"))
    from dino_trainer.common import features

    return features


def _hex_bytes(data: bytes) -> str:
    return " ".join(f"{byte:02X}" for byte in data)


def _feature_to_json(spec: Any) -> dict[str, Any]:
    return {
        "name": spec.name,
        "label": spec.label,
        "kind": spec.kind,
        "rva_hint": spec.rva_hint,
        "original": _hex_bytes(spec.original),
        "signature": spec.signature,
        "signature_start_rva": spec.signature_start_rva,
        "anchor_offset": spec.anchor_offset,
        "overwrite_len": spec.overwrite_len,
        "capture_registers": list(spec.capture_registers),
        "allow_ambiguous": spec.allow_ambiguous,
        "candidate_index": spec.candidate_index,
        "patch_float": spec.patch_float,
        "patch_bool": spec.patch_bool,
    }


def _resources_to_json(features: Any) -> list[dict[str, Any]]:
    resources = []
    for name in DLL_RESOURCE_NAMES:
        if name in {"soul", "coin"}:
            offset_key = "crystal" if name == "soul" else name
            resources.append(
                {
                    "id": name,
                    "labelKey": name,
                    "featureName": RESOURCE_STATE_FEATURE_NAME,
                    "slots": [],
                    "dynamicOffset": features.RESOURCE_STATE_OFFSETS[offset_key],
                    "constantOffset": 0,
                }
            )
            continue

        path = features.RESOURCE_VALUE_PATHS[name]
        resources.append(
            {
                "id": name,
                "labelKey": name,
                "featureName": path.feature_name,
                "slots": list(path.slots),
                "dynamicOffset": path.dynamic_offset,
                "constantOffset": path.constant_offset,
            }
        )
    return resources


def _hooks_to_json(features: Any) -> list[dict[str, Any]]:
    hook_labels = {
        "init": ("init", "initDesc"),
        "wood": ("wood", "resourceCaptureDesc"),
        "stone": ("stone", "resourceCaptureDesc"),
        "iron": ("iron", "resourceCaptureDesc"),
        "research_instant": ("researchInstant", "researchInstantDesc"),
    }
    hook_names = list(features.BRIDGE_HOOK_NAMES)

    hooks = []
    for name in hook_names:
        spec = features.FEATURE_SPECS[name]
        label_key, description_key = hook_labels[name]
        hooks.append(
            {
                "id": name,
                "labelKey": label_key,
                "descriptionKey": description_key,
                "rva": spec.rva_hint,
                "risk": "medium" if name == "research_instant" else "low",
            }
        )
    return hooks


def _expansions_to_json(features: Any) -> list[dict[str, Any]]:
    expansions = list(EXTRA_DLL_EXPANSIONS)
    for feature in features.SDK_EXPANSION_FEATURES:
        parameter_definition = PARAMETER_DEFINITIONS.get(feature.id)
        parameter = (
            {
                "id": feature.id,
                "featureId": feature.id,
                **parameter_definition,
            }
            if parameter_definition is not None
            else None
        )
        row = {
            "id": feature.id,
            "labelKey": feature.label_key,
            "displayName": feature.display_name,
            "priority": feature.priority,
            "status": feature.external_status,
            "externalStatus": feature.external_status,
            "externalStrategy": feature.external_strategy,
            "internalStrategy": feature.internal_strategy,
            "sdkClues": list(feature.sdk_clues),
            "hookFeatureNames": list(feature.hook_feature_names),
            "parameters": [parameter] if parameter is not None else [],
            "verificationNotes": EXPANSION_VERIFICATION_NOTES.get(feature.id, []),
        }
        row.update(MANAGED_RUNTIME_FEATURES.get(feature.id, {}))
        expansions.append(row)
    return expansions


def _parameters_to_json() -> list[dict[str, Any]]:
    params = []
    for feature_id, definition in PARAMETER_DEFINITIONS.items():
        params.append(
            {
                "id": feature_id,
                "featureId": feature_id,
                **definition,
            }
        )
    return params


def build_manifest() -> dict[str, Any]:
    features = _load_features_module()
    feature_names = [name for name in features.CONFIRMED_SIGNATURE_NAMES if name not in DLL_EXCLUDED_SIGNATURE_NAMES]
    return {
        "schemaVersion": 1,
        "source": "../Standalone版/源码/src/dino_trainer/common/features.py",
        "runtime": "dll",
        "process": {
            "name": "Diplomacy is Not an Option.exe",
            "module": "lib_burst_generated.dll",
        },
        "pipePrefix": r"\\.\pipe\DiplomacyTrainerDll.",
        "features": [_feature_to_json(features.FEATURE_SPECS[name]) for name in feature_names],
        "hooks": _hooks_to_json(features),
        "resources": _resources_to_json(features),
        "expansions": _expansions_to_json(features),
        "parameters": _parameters_to_json(),
        "hotkeys": HOTKEY_DEFINITIONS,
    }


def _cpp_string(value: str) -> str:
    return json.dumps(value, ensure_ascii=True)


def _cpp_wstring(value: str) -> str:
    return "L" + json.dumps(value, ensure_ascii=True)


def _kind_name(kind: str) -> str:
    mapping = {
        "capture": "FeatureKind::Capture",
        "instant_research": "FeatureKind::InstantResearch",
        "force_xmm0_float": "FeatureKind::ForceXmm0Float",
        "force_float_store": "FeatureKind::ForceFloatStore",
        "force_bool": "FeatureKind::ForceBool",
    }
    return mapping[kind]


def _array_literal(values: list[str], width: int = 4) -> str:
    padded = values + [""] * (width - len(values))
    return "{ " + ", ".join(_cpp_string(value) for value in padded[:width]) + " }"


def _number_array_literal(values: list[float], width: int = 8) -> str:
    padded = values + [0.0] * (width - len(values))
    return "{ " + ", ".join(f"{float(value):.6g}" for value in padded[:width]) + " }"


def _bool_literal(value: bool) -> str:
    return "true" if value else "false"


def build_header(manifest: dict[str, Any]) -> str:
    feature_rows = []
    for feature in manifest["features"]:
        has_candidate = feature["candidate_index"] is not None
        has_patch_float = feature["patch_float"] is not None
        has_patch_bool = feature["patch_bool"] is not None
        feature_rows.append(
            "    FeatureSpec{"
            f"{_cpp_string(feature['name'])}, "
            f"{_cpp_string(feature['label'])}, "
            f"{_kind_name(feature['kind'])}, "
            f"0x{feature['rva_hint']:X}u, "
            f"{_cpp_string(feature['original'])}, "
            f"{_cpp_string(feature['signature'])}, "
            f"0x{feature['signature_start_rva']:X}u, "
            f"{feature['anchor_offset']}u, "
            f"{feature['overwrite_len']}u, "
            f"{_array_literal(feature['capture_registers'])}, "
            f"{len(feature['capture_registers'])}u, "
            f"{str(feature['allow_ambiguous']).lower()}, "
            f"{str(has_candidate).lower()}, "
            f"{feature['candidate_index'] if has_candidate else -1}, "
            f"{str(has_patch_float).lower()}, "
            f"{feature['patch_float'] if has_patch_float else 0.0}, "
            f"{str(has_patch_bool).lower()}, "
            f"{str(feature['patch_bool']).lower() if has_patch_bool else 'false'}"
            "}"
        )

    hook_rows = []
    for hook in manifest["hooks"]:
        hook_rows.append(
            "    HookDefinition{"
            f"{_cpp_string(hook['id'])}, "
            f"{_cpp_string(hook['labelKey'])}, "
            f"{_cpp_string(hook['descriptionKey'])}, "
            f"0x{hook['rva']:X}u, "
            f"{_cpp_string(hook['risk'])}"
            "}"
        )

    resource_rows = []
    for resource in manifest["resources"]:
        resource_rows.append(
            "    ResourceDefinition{"
            f"{_cpp_string(resource['id'])}, "
            f"{_cpp_string(resource['labelKey'])}, "
            f"{_cpp_string(resource['featureName'])}, "
            f"{_array_literal(resource['slots'])}, "
            f"{len(resource['slots'])}u, "
            f"0x{resource['dynamicOffset']:X}u, "
            f"0x{resource['constantOffset']:X}u"
            "}"
        )

    expansion_rows = []
    for feature in manifest["expansions"]:
        expansion_rows.append(
            "    ExpansionDefinition{"
            f"{_cpp_string(feature['id'])}, "
            f"{_cpp_string(feature['labelKey'])}, "
            f"{_cpp_string(feature['displayName'])}, "
            f"{feature['priority']}, "
            f"{_cpp_string(feature['status'])}, "
            f"{_cpp_string(feature['externalStatus'])}, "
            f"{_cpp_string(feature['externalStrategy'])}, "
            f"{_cpp_string(feature['internalStrategy'])}, "
            f"{_array_literal(feature['sdkClues'], 8)}, "
            f"{len(feature['sdkClues'])}u, "
            f"{_array_literal(feature['hookFeatureNames'], 4)}, "
            f"{len(feature['hookFeatureNames'])}u, "
            f"{_array_literal(feature['verificationNotes'], 6)}, "
            f"{len(feature['verificationNotes'])}u"
            "}"
        )

    parameter_rows = []
    for parameter in manifest["parameters"]:
        parameter_rows.append(
            "    FeatureParamDefinition{"
            f"{_cpp_string(parameter['id'])}, "
            f"{_cpp_string(parameter['featureId'])}, "
            f"{_cpp_string(parameter['labelKey'])}, "
            f"{_cpp_string(parameter['valueType'])}, "
            f"{_cpp_string(parameter['control'])}, "
            f"{float(parameter['default']):.6g}, "
            f"{float(parameter['min']):.6g}, "
            f"{float(parameter['max']):.6g}, "
            f"{float(parameter['step']):.6g}, "
            f"{_cpp_string(parameter['unit'])}, "
            f"{_cpp_string(parameter['status'])}, "
            f"{_number_array_literal(parameter['allowedValues'])}, "
            f"{len(parameter['allowedValues'])}u, "
            f"{_cpp_string(parameter['appliedWhen'])}, "
            f"{_cpp_string(parameter['description'])}"
            "}"
        )

    hotkey_rows = []
    for hotkey in manifest["hotkeys"]:
        hotkey_rows.append(
            "    HotkeyDefinition{"
            f"{_cpp_string(hotkey['id'])}, "
            f"{_cpp_string(hotkey['labelKey'])}, "
            f"{_cpp_string(hotkey['displayName'])}, "
            f"{_cpp_string(hotkey['defaultBinding'])}, "
            f"{_bool_literal(hotkey['global'])}, "
            f"{_bool_literal(hotkey['editable'])}, "
            f"{_cpp_string(hotkey['status'])}, "
            f"{_cpp_string(hotkey['command'])}, "
            f"{_cpp_string(hotkey['target'])}, "
            f"{float(hotkey['value']):.6g}"
            "}"
        )

    return f"""#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace diplomacy::generated {{

inline constexpr const wchar_t* kProcessName = {_cpp_wstring(manifest['process']['name'])};
inline constexpr const char* kProcessNameUtf8 = {_cpp_string(manifest['process']['name'])};
inline constexpr const char* kModuleName = {_cpp_string(manifest['process']['module'])};
inline constexpr const wchar_t* kPipePrefix = L"\\\\\\\\.\\\\pipe\\\\DiplomacyTrainerDll.";
inline constexpr const char* kRuntimeVersion = "0.3.4";

enum class FeatureKind {{
    Capture,
    InstantResearch,
    ForceXmm0Float,
    ForceFloatStore,
    ForceBool,
}};

struct FeatureSpec {{
    const char* name;
    const char* label;
    FeatureKind kind;
    std::uint32_t rva_hint;
    const char* original_hex;
    const char* signature;
    std::uint32_t signature_start_rva;
    std::uint32_t anchor_offset;
    std::uint32_t overwrite_len;
    std::array<const char*, 4> capture_registers;
    std::size_t capture_register_count;
    bool allow_ambiguous;
    bool has_candidate_index;
    int candidate_index;
    bool has_patch_float;
    double patch_float;
    bool has_patch_bool;
    bool patch_bool;
}};

struct HookDefinition {{
    const char* id;
    const char* label_key;
    const char* description_key;
    std::uint32_t rva;
    const char* risk;
}};

struct ResourceDefinition {{
    const char* id;
    const char* label_key;
    const char* feature_name;
    std::array<const char*, 4> slots;
    std::size_t slot_count;
    std::uint32_t dynamic_offset;
    std::uint32_t constant_offset;
}};

struct ExpansionDefinition {{
    const char* id;
    const char* label_key;
    const char* display_name;
    int priority;
    const char* status;
    const char* external_status;
    const char* external_strategy;
    const char* internal_strategy;
    std::array<const char*, 8> sdk_clues;
    std::size_t sdk_clue_count;
    std::array<const char*, 4> hook_feature_names;
    std::size_t hook_feature_name_count;
    std::array<const char*, 6> verification_notes;
    std::size_t verification_note_count;
}};

struct FeatureParamDefinition {{
    const char* id;
    const char* feature_id;
    const char* label_key;
    const char* value_type;
    const char* control;
    double default_value;
    double min_value;
    double max_value;
    double step;
    const char* unit;
    const char* status;
    std::array<double, 8> allowed_values;
    std::size_t allowed_value_count;
    const char* applied_when;
    const char* description;
}};

struct HotkeyDefinition {{
    const char* id;
    const char* label_key;
    const char* display_name;
    const char* default_binding;
    bool global;
    bool editable;
    const char* status;
    const char* command;
    const char* target;
    double value;
}};

inline constexpr std::array<FeatureSpec, {len(feature_rows)}> kFeatureSpecs = {{
{",\n".join(feature_rows)}
}};

inline constexpr std::array<HookDefinition, {len(hook_rows)}> kHookDefinitions = {{
{",\n".join(hook_rows)}
}};

inline constexpr std::array<ResourceDefinition, {len(resource_rows)}> kResourceDefinitions = {{
{",\n".join(resource_rows)}
}};

inline constexpr std::array<ExpansionDefinition, {len(expansion_rows)}> kExpansionDefinitions = {{
{",\n".join(expansion_rows)}
}};

inline constexpr std::array<FeatureParamDefinition, {len(parameter_rows)}> kFeatureParamDefinitions = {{
{",\n".join(parameter_rows)}
}};

inline constexpr std::array<HotkeyDefinition, {len(hotkey_rows)}> kHotkeyDefinitions = {{
{",\n".join(hotkey_rows)}
}};

}}  // namespace diplomacy::generated
"""


def main() -> int:
    manifest = build_manifest()
    MANIFEST_PATH.parent.mkdir(parents=True, exist_ok=True)
    HEADER_PATH.parent.mkdir(parents=True, exist_ok=True)
    MANIFEST_PATH.write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8",
    )
    HEADER_PATH.write_text(build_header(manifest), encoding="utf-8")
    print(f"wrote {MANIFEST_PATH}")
    print(f"wrote {HEADER_PATH}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
