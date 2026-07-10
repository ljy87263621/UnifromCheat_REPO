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
    expansions = []
    for feature in features.SDK_EXPANSION_FEATURES:
        expansions.append(
            {
                "id": feature.id,
                "labelKey": feature.label_key,
                "displayName": feature.display_name,
                "priority": feature.priority,
                "externalStatus": feature.external_status,
                "externalStrategy": feature.external_strategy,
                "internalStrategy": feature.internal_strategy,
                "sdkClues": list(feature.sdk_clues),
                "hookFeatureNames": list(feature.hook_feature_names),
            }
        )
    return expansions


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

    return f"""#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace diplomacy::generated {{

inline constexpr const wchar_t* kProcessName = {_cpp_wstring(manifest['process']['name'])};
inline constexpr const char* kProcessNameUtf8 = {_cpp_string(manifest['process']['name'])};
inline constexpr const char* kModuleName = {_cpp_string(manifest['process']['module'])};
inline constexpr const wchar_t* kPipePrefix = L"\\\\\\\\.\\\\pipe\\\\DiplomacyTrainerDll.";
inline constexpr const char* kRuntimeVersion = "0.1.0";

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

inline constexpr std::array<FeatureSpec, {len(feature_rows)}> kFeatureSpecs = {{
{",\n".join(feature_rows)}
}};

inline constexpr std::array<HookDefinition, {len(hook_rows)}> kHookDefinitions = {{
{",\n".join(hook_rows)}
}};

inline constexpr std::array<ResourceDefinition, {len(resource_rows)}> kResourceDefinitions = {{
{",\n".join(resource_rows)}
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
