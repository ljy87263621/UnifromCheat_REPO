#pragma once

#include <string>
#include <string_view>

namespace diplomacy {

enum class SponsorProductKind {
    kMasterShared,
    kGameSpecific,
};

enum class SponsorActivationScope {
    kAllTrainers,
    kSingleTrainer,
};

// Trusted consumer-side mapping from the Unified Keygen product registry.
struct SponsorProductPolicy {
    std::string_view product_code;
    std::string_view issuer_id;
    SponsorProductKind kind;
    SponsorActivationScope activation_scope;
};

const SponsorProductPolicy* FindSponsorProductPolicy(std::string_view product_code);
bool IsSponsorProductForIssuer(std::string_view product_code, std::string_view issuer_id);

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
