#include "diplomacy/feature_param_state.h"

#include <cstdint>
#include <sstream>

#include "diplomacy/json_util.h"

namespace diplomacy {

namespace {

std::string FormatDouble(double value) {
    std::ostringstream out;
    out.precision(8);
    out << value;
    return out.str();
}

bool IsConfirmedStatus(std::string_view status) {
    return status == "confirmed" || status == "runtime-ready";
}

}  // namespace

FeatureParamState::FeatureParamState() {
    for (const auto& definition : generated::kFeatureParamDefinitions) {
        values_[definition.id] = definition.default_value;
        managed_applied_[definition.id] = IsApplied(definition);
        managed_reasons_[definition.id] = AppliedReason(definition);
        managed_affected_[definition.id] = 0;
    }
}

FeatureParamSetResult FeatureParamState::Set(std::string_view id, double value) {
    const auto* definition = Find(id);
    if (definition == nullptr) {
        return {false, FeatureParamError::UnknownParam, {}, "unknown feature parameter", false};
    }
    if (value < definition->min_value || value > definition->max_value) {
        return {
            false,
            FeatureParamError::OutOfRange,
            {},
            std::string(definition->id) + " must be between " + FormatDouble(definition->min_value) + " and " + FormatDouble(definition->max_value) + definition->unit,
            false,
        };
    }

    values_[definition->id] = value;
    const bool applied = IsApplied(*definition);
    const std::string reason = AppliedReason(*definition);
    managed_applied_[definition->id] = applied;
    managed_reasons_[definition->id] = reason;
    managed_affected_[definition->id] = 0;
    return {
        true,
        FeatureParamError::None,
        ParamJson(*definition),
        std::string(definition->id) + " set to " + FormatDouble(value) + definition->unit + " (" + reason + ")",
        applied,
    };
}

void FeatureParamState::ApplyManagedResult(std::string_view id, std::string_view json) {
    const auto* definition = Find(id);
    if (definition == nullptr || json.empty()) {
        return;
    }
    const bool ok = ExtractJsonBool(json, "ok", true);
    const bool applied = ok && ExtractJsonBool(json, "applied", IsApplied(*definition));
    std::string reason = ExtractJsonString(json, "reason");
    if (!ok && reason.empty()) {
        reason = ExtractJsonString(json, "nativeStage");
    }
    if (reason.empty()) {
        reason = ok ? AppliedReason(*definition) : "managed_bridge_unavailable";
    }
    const auto affected = static_cast<int>(ExtractJsonInt(json, "affected", 0));
    managed_applied_[definition->id] = applied;
    managed_reasons_[definition->id] = reason;
    managed_affected_[definition->id] = affected;
}

std::string FeatureParamState::Get(std::string_view id) const {
    const auto* definition = Find(id);
    if (definition == nullptr) {
        return {};
    }
    return ParamJson(*definition);
}

std::string FeatureParamState::GetAll() const {
    std::ostringstream out;
    out << "{\"parameters\":[";
    for (std::size_t index = 0; index < generated::kFeatureParamDefinitions.size(); ++index) {
        if (index != 0) {
            out << ',';
        }
        out << ParamJson(generated::kFeatureParamDefinitions[index]);
    }
    out << "]}";
    return out.str();
}

std::string FeatureParamState::StatusJson() const {
    std::ostringstream out;
    out << '{';
    for (std::size_t index = 0; index < generated::kFeatureParamDefinitions.size(); ++index) {
        const auto& definition = generated::kFeatureParamDefinitions[index];
        if (index != 0) {
            out << ',';
        }
        out << JsonString(definition.id)
            << ":{\"value\":" << FormatDouble(Value(definition.id))
            << ",\"unit\":" << JsonString(definition.unit)
            << ",\"status\":" << JsonString(definition.status)
            << ",\"applied\":" << (IsApplied(definition) ? "true" : "false")
            << ",\"runtimeApplied\":" << (managed_applied_.contains(definition.id) && managed_applied_.at(definition.id) ? "true" : "false")
            << ",\"reason\":" << JsonString(AppliedReason(definition))
            << ",\"runtimeReason\":" << JsonString(managed_reasons_.contains(definition.id) ? managed_reasons_.at(definition.id) : AppliedReason(definition))
            << ",\"affected\":" << (managed_affected_.contains(definition.id) ? managed_affected_.at(definition.id) : 0)
            << '}';
    }
    out << '}';
    return out.str();
}

double FeatureParamState::Value(std::string_view id) const {
    const auto value = values_.find(std::string(id));
    if (value != values_.end()) {
        return value->second;
    }
    const auto* definition = Find(id);
    return definition == nullptr ? 0.0 : definition->default_value;
}

const generated::FeatureParamDefinition* FeatureParamState::Find(std::string_view id) const {
    for (const auto& definition : generated::kFeatureParamDefinitions) {
        if (id == definition.id) {
            return &definition;
        }
    }
    return nullptr;
}

std::string FeatureParamState::ParamJson(const generated::FeatureParamDefinition& definition) const {
    std::ostringstream out;
    out << "{\"id\":" << JsonString(definition.id)
        << ",\"featureId\":" << JsonString(definition.feature_id)
        << ",\"labelKey\":" << JsonString(definition.label_key)
        << ",\"valueType\":" << JsonString(definition.value_type)
        << ",\"control\":" << JsonString(definition.control)
        << ",\"value\":" << FormatDouble(Value(definition.id))
        << ",\"default\":" << FormatDouble(definition.default_value)
        << ",\"range\":{\"min\":" << FormatDouble(definition.min_value)
        << ",\"max\":" << FormatDouble(definition.max_value)
        << ",\"step\":" << FormatDouble(definition.step)
        << "},\"unit\":" << JsonString(definition.unit)
        << ",\"status\":" << JsonString(definition.status)
        << ",\"allowedValues\":[";
    for (std::size_t index = 0; index < definition.allowed_value_count; ++index) {
        if (index != 0) {
            out << ',';
        }
        out << FormatDouble(definition.allowed_values[index]);
    }
    out << "],\"applied\":" << (IsApplied(definition) ? "true" : "false")
        << ",\"runtimeApplied\":" << (managed_applied_.contains(definition.id) && managed_applied_.at(definition.id) ? "true" : "false")
        << ",\"reason\":" << JsonString(AppliedReason(definition))
        << ",\"runtimeReason\":" << JsonString(managed_reasons_.contains(definition.id) ? managed_reasons_.at(definition.id) : AppliedReason(definition))
        << ",\"affected\":" << (managed_affected_.contains(definition.id) ? managed_affected_.at(definition.id) : 0)
        << ",\"appliedWhen\":" << JsonString(definition.applied_when)
        << ",\"description\":" << JsonString(definition.description)
        << '}';
    return out.str();
}

std::string FeatureParamState::AppliedReason(const generated::FeatureParamDefinition& definition) const {
    const std::string_view status = definition.status;
    if (IsConfirmedStatus(status)) {
        return "applied";
    }
    if (status == "needs-signature") {
        return "signature_required";
    }
    if (status == "experimental") {
        return "experimental_signature_required";
    }
    if (status == "blocked") {
        return "blocked";
    }
    return std::string(status);
}

bool FeatureParamState::IsApplied(const generated::FeatureParamDefinition& definition) const {
    return IsConfirmedStatus(definition.status);
}

}  // namespace diplomacy
