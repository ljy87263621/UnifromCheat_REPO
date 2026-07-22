#pragma once

#include <string>
#include <string_view>

namespace diplomacy {

struct SponsorActivationState {
    std::string machine_code;
    bool active = false;
    std::string issuer;
    std::string message;
    std::string expires_at_utc;
};

// Accepts both the shared trainer entitlement and this game's dedicated entitlement.
class SponsorActivation {
public:
    SponsorActivationState GetCurrentState() const;
    SponsorActivationState Activate(std::string_view activation_key) const;
    std::string StatusJson() const;
};

}  // namespace diplomacy
