#include "diplomacy/feature_definition.h"

#include <sstream>

#include "diplomacy/embedded_bridge.h"
#include "diplomacy/generated/features.hpp"
#include "diplomacy/json_util.h"

namespace diplomacy {

std::string BuildDefinitionJson() {
    std::ostringstream out;
    out << "{\"process\":{\"name\":" << JsonString(generated::kProcessNameUtf8)
        << ",\"module\":" << JsonString(generated::kModuleName)
        << "},\"runtime\":{\"version\":" << JsonString(generated::kRuntimeVersion)
        << ",\"packageMode\":\"minimal_embedded_bridge\""
        << ",\"bridge\":" << EmbeddedManagedBridgeStatusJson()
        << "},\"hooks\":[";
    for (std::size_t index = 0; index < generated::kHookDefinitions.size(); ++index) {
        const auto& hook = generated::kHookDefinitions[index];
        if (index != 0) {
            out << ',';
        }
        out << "{\"id\":" << JsonString(hook.id)
            << ",\"labelKey\":" << JsonString(hook.label_key)
            << ",\"descriptionKey\":" << JsonString(hook.description_key)
            << ",\"rva\":" << hook.rva
            << ",\"risk\":" << JsonString(hook.risk)
            << '}';
    }
    out << "],\"resources\":[";
    for (std::size_t index = 0; index < generated::kResourceDefinitions.size(); ++index) {
        const auto& resource = generated::kResourceDefinitions[index];
        if (index != 0) {
            out << ',';
        }
        out << "{\"id\":" << JsonString(resource.id)
            << ",\"labelKey\":" << JsonString(resource.label_key)
            << ",\"featureName\":" << JsonString(resource.feature_name)
            << ",\"slots\":[";
        for (std::size_t slot_index = 0; slot_index < resource.slot_count; ++slot_index) {
            if (slot_index != 0) {
                out << ',';
            }
            out << JsonString(resource.slots[slot_index]);
        }
        out << "],\"dynamicOffset\":" << resource.dynamic_offset
            << ",\"constantOffset\":" << resource.constant_offset
            << '}';
    }
    out << "],\"expansions\":[";
    for (std::size_t index = 0; index < generated::kExpansionDefinitions.size(); ++index) {
        const auto& expansion = generated::kExpansionDefinitions[index];
        if (index != 0) {
            out << ',';
        }
        out << "{\"id\":" << JsonString(expansion.id)
            << ",\"labelKey\":" << JsonString(expansion.label_key)
            << ",\"displayName\":" << JsonString(expansion.display_name)
            << ",\"priority\":" << expansion.priority
            << ",\"status\":" << JsonString(expansion.status)
            << ",\"externalStatus\":" << JsonString(expansion.external_status)
            << ",\"externalStrategy\":" << JsonString(expansion.external_strategy)
            << ",\"internalStrategy\":" << JsonString(expansion.internal_strategy)
            << ",\"sdkClues\":[";
        for (std::size_t clue_index = 0; clue_index < expansion.sdk_clue_count; ++clue_index) {
            if (clue_index != 0) {
                out << ',';
            }
            out << JsonString(expansion.sdk_clues[clue_index]);
        }
        out << "],\"hookFeatureNames\":[";
        for (std::size_t hook_index = 0; hook_index < expansion.hook_feature_name_count; ++hook_index) {
            if (hook_index != 0) {
                out << ',';
            }
            out << JsonString(expansion.hook_feature_names[hook_index]);
        }
        out << "],\"verificationNotes\":[";
        for (std::size_t note_index = 0; note_index < expansion.verification_note_count; ++note_index) {
            if (note_index != 0) {
                out << ',';
            }
            out << JsonString(expansion.verification_notes[note_index]);
        }
        out << "]}";
    }
    out << "],\"parameters\":[";
    for (std::size_t index = 0; index < generated::kFeatureParamDefinitions.size(); ++index) {
        const auto& parameter = generated::kFeatureParamDefinitions[index];
        if (index != 0) {
            out << ',';
        }
        out << "{\"id\":" << JsonString(parameter.id)
            << ",\"featureId\":" << JsonString(parameter.feature_id)
            << ",\"labelKey\":" << JsonString(parameter.label_key)
            << ",\"valueType\":" << JsonString(parameter.value_type)
            << ",\"control\":" << JsonString(parameter.control)
            << ",\"default\":" << parameter.default_value
            << ",\"range\":{\"min\":" << parameter.min_value
            << ",\"max\":" << parameter.max_value
            << ",\"step\":" << parameter.step
            << "},\"unit\":" << JsonString(parameter.unit)
            << ",\"status\":" << JsonString(parameter.status)
            << ",\"allowedValues\":[";
        for (std::size_t value_index = 0; value_index < parameter.allowed_value_count; ++value_index) {
            if (value_index != 0) {
                out << ',';
            }
            out << parameter.allowed_values[value_index];
        }
        out << "],\"appliedWhen\":" << JsonString(parameter.applied_when)
            << ",\"description\":" << JsonString(parameter.description)
            << '}';
    }
    out << "],\"hotkeys\":[";
    for (std::size_t index = 0; index < generated::kHotkeyDefinitions.size(); ++index) {
        const auto& hotkey = generated::kHotkeyDefinitions[index];
        if (index != 0) {
            out << ',';
        }
        out << "{\"id\":" << JsonString(hotkey.id)
            << ",\"labelKey\":" << JsonString(hotkey.label_key)
            << ",\"displayName\":" << JsonString(hotkey.display_name)
            << ",\"defaultBinding\":" << JsonString(hotkey.default_binding)
            << ",\"global\":" << (hotkey.global ? "true" : "false")
            << ",\"editable\":" << (hotkey.editable ? "true" : "false")
            << ",\"status\":" << JsonString(hotkey.status)
            << ",\"command\":" << JsonString(hotkey.command)
            << ",\"target\":" << JsonString(hotkey.target)
            << ",\"value\":" << hotkey.value
            << '}';
    }
    out << "],\"localizationKeys\":[\"init\",\"wood\",\"stone\",\"iron\",\"researchInstant\",\"resourceGainMultiplier\",\"researchSpeedMultiplier\",\"resourceCapacityMultiplier\",\"overlayToggle\"]}";
    return out.str();
}

std::string BuildInactiveHookMapJson() {
    std::ostringstream out;
    out << '{';
    for (std::size_t index = 0; index < generated::kHookDefinitions.size(); ++index) {
        if (index != 0) {
            out << ',';
        }
        out << JsonString(generated::kHookDefinitions[index].id) << ":false";
    }
    out << '}';
    return out.str();
}

}  // namespace diplomacy
