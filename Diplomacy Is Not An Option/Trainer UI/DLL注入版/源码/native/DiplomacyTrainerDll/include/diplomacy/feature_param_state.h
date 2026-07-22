#pragma once

#include <map>
#include <string>
#include <string_view>

#include "diplomacy/generated/features.hpp"

namespace diplomacy {

enum class FeatureParamError {
    None,
    UnknownParam,
    OutOfRange,
};

struct FeatureParamSetResult {
    bool ok = false;
    FeatureParamError error = FeatureParamError::None;
    std::string payload;
    std::string message;
    bool applied = false;
};

class FeatureParamState {
public:
    FeatureParamState();

    FeatureParamSetResult Set(std::string_view id, double value);
    void ApplyManagedResult(std::string_view id, std::string_view json);
    std::string Get(std::string_view id) const;
    std::string GetAll() const;
    std::string StatusJson() const;
    double Value(std::string_view id) const;

private:
    const generated::FeatureParamDefinition* Find(std::string_view id) const;
    std::string ParamJson(const generated::FeatureParamDefinition& definition) const;
    std::string AppliedReason(const generated::FeatureParamDefinition& definition) const;
    bool IsApplied(const generated::FeatureParamDefinition& definition) const;

    std::map<std::string, double> values_;
    std::map<std::string, bool> managed_applied_;
    std::map<std::string, std::string> managed_reasons_;
    std::map<std::string, int> managed_affected_;
};

}  // namespace diplomacy
