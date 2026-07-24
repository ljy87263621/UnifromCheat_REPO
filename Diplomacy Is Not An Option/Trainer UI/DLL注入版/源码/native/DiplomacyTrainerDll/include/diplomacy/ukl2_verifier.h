#pragma once

#include <string_view>

#include "diplomacy/sponsor_activation.h"

namespace diplomacy {

// UKL2 is intentionally a verifier-only consumer path.  It accepts the
// complete public Root -> Management -> Seller -> Customer envelope and never
// creates or stores delegated credentials.
bool IsUkl2ActivationKey(std::string_view activation_key);
SponsorActivationState VerifyUkl2ActivationKey(
    std::string_view machine_code,
    std::string_view activation_key);

}  // namespace diplomacy
