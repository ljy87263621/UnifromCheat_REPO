#include "diplomacy/feature_definition.h"

#include <sstream>

#include "diplomacy/generated/features.hpp"
#include "diplomacy/json_util.h"

namespace diplomacy {

std::string BuildDefinitionJson() {
    std::ostringstream out;
    out << "{\"process\":{\"name\":" << JsonString(generated::kProcessNameUtf8)
        << ",\"module\":" << JsonString(generated::kModuleName)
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
    out << "],\"localizationKeys\":[\"init\",\"wood\",\"stone\",\"iron\",\"researchInstant\"]}";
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
