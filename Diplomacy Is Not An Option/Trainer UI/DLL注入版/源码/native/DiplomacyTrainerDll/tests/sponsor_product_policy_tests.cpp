#include <cstdlib>
#include <iostream>
#include <string_view>

#include "diplomacy/sponsor_activation.h"
#include "diplomacy/ukl2_verifier.h"

namespace {

void Expect(bool condition, std::string_view message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

}  // namespace

int main() {
    const diplomacy::SponsorProductPolicy* universal =
        diplomacy::FindSponsorProductPolicy("HeroAcademyTrainer");
    Expect(universal != nullptr, "universal product is accepted");
    Expect(universal->kind == diplomacy::SponsorProductKind::kMasterShared,
        "universal product keeps the shared classification");
    Expect(universal->activation_scope == diplomacy::SponsorActivationScope::kAllTrainers,
        "universal product is available to all compatible trainers");
    Expect(diplomacy::IsSponsorProductForIssuer("HeroAcademyTrainer", "master"),
        "universal product selects the master key");

    const diplomacy::SponsorProductPolicy* dno =
        diplomacy::FindSponsorProductPolicy("DiplomacyTrainerDll");
    Expect(dno != nullptr, "DNO product is accepted");
    Expect(dno->kind == diplomacy::SponsorProductKind::kGameSpecific,
        "DNO product is game-specific");
    Expect(dno->activation_scope == diplomacy::SponsorActivationScope::kSingleTrainer,
        "DNO product is limited to this trainer");
    Expect(diplomacy::IsSponsorProductForIssuer("DiplomacyTrainerDll", "game"),
        "DNO product selects the DNO key");

    Expect(diplomacy::FindSponsorProductPolicy("HeroAcademyTrainerGame") == nullptr,
        "another game-specific product is rejected");
    Expect(!diplomacy::IsSponsorProductForIssuer("DiplomacyTrainerDll", "master"),
        "DNO product rejects the universal key");
    Expect(!diplomacy::IsSponsorProductForIssuer("HeroAcademyTrainer", "game"),
        "universal product rejects the DNO key");

    // Product routing is shared by legacy cards and UKL2 customer licenses.
    Expect(diplomacy::IsUkl2ActivationKey("UKL2"), "UKL2 marker is recognized");
    Expect(diplomacy::IsUkl2ActivationKey("UKL2.payload.signature"),
        "UKL2 envelope marker is recognized");
    Expect(!diplomacy::IsUkl2ActivationKey("UKL3.payload.signature"),
        "unknown envelope marker is not treated as UKL2");
    const diplomacy::SponsorActivationState malformed =
        diplomacy::VerifyUkl2ActivationKey("HA-00000000000000000000", "UKL2");
    Expect(!malformed.active, "malformed UKL2 is rejected");
    Expect(malformed.message == "Sponsor key format is invalid",
        "malformed UKL2 reports a format failure");
    const diplomacy::SponsorActivationState wrong_signature =
        diplomacy::VerifyUkl2ActivationKey(
            "HA-00000000000000000000",
            "UKL2.AA.AA.AA.AA.AA.AA");
    Expect(!wrong_signature.active, "wrong UKL2 signature is rejected");
    return EXIT_SUCCESS;
}
