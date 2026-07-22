#include <cassert>
#include <iostream>
#include <string>

#include "diplomacy/feature_param_state.h"

int main() {
    diplomacy::FeatureParamState state;

    const std::string all = state.GetAll();
    assert(all.find(R"("resource_gain_multiplier")") != std::string::npos);
    assert(all.find(R"("research_speed_multiplier")") != std::string::npos);
    assert(all.find(R"("resource_capacity_multiplier")") != std::string::npos);
    assert(all.find(R"("control":"slider-input")") != std::string::npos);
    assert(all.find(R"("status":"runtime-ready")") != std::string::npos);
    assert(all.find(R"("allowedValues":[1,2,5,10])") != std::string::npos);
    assert(state.Value("resource_gain_multiplier") == 1.0);
    assert(state.Value("resource_capacity_multiplier") == 1.0);

    const auto set = state.Set("resource_gain_multiplier", 5.0);
    assert(set.ok);
    assert(set.applied);
    assert(set.payload.find(R"("value":5)") != std::string::npos);
    assert(set.payload.find(R"("reason":"applied")") != std::string::npos);
    assert(state.Value("resource_gain_multiplier") == 5.0);

    const std::string status = state.StatusJson();
    assert(status.find(R"("resource_gain_multiplier":{"value":5)") != std::string::npos);
    assert(status.find(R"("resource_capacity_multiplier":{"value":1)") != std::string::npos);
    assert(status.find(R"("applied":true)") != std::string::npos);

    const auto min_set = state.Set("research_speed_multiplier", 1.0);
    assert(min_set.ok);
    assert(state.Value("research_speed_multiplier") == 1.0);

    const auto max_set = state.Set("resource_capacity_multiplier", 10.0);
    assert(max_set.ok);
    assert(state.Value("resource_capacity_multiplier") == 10.0);

    const auto out_of_range = state.Set("resource_gain_multiplier", 25.0);
    assert(!out_of_range.ok);
    assert(out_of_range.error == diplomacy::FeatureParamError::OutOfRange);
    assert(state.Value("resource_gain_multiplier") == 5.0);

    const auto unknown = state.Set("unknown", 2.0);
    assert(!unknown.ok);
    assert(unknown.error == diplomacy::FeatureParamError::UnknownParam);
    assert(state.Get("unknown").empty());
    assert(state.Value("unknown") == 0.0);

    std::cout << "feature param tests passed\n";
    return 0;
}
