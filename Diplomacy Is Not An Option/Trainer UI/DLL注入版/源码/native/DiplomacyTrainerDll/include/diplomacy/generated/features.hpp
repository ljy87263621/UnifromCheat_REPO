#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace diplomacy::generated {

inline constexpr const wchar_t* kProcessName = L"Diplomacy is Not an Option.exe";
inline constexpr const char* kProcessNameUtf8 = "Diplomacy is Not an Option.exe";
inline constexpr const char* kModuleName = "lib_burst_generated.dll";
inline constexpr const wchar_t* kPipePrefix = L"\\\\.\\pipe\\DiplomacyTrainerDll.";
inline constexpr const char* kRuntimeVersion = "0.3.4";

enum class FeatureKind {
    Capture,
    InstantResearch,
    ForceXmm0Float,
    ForceFloatStore,
    ForceBool,
};

struct FeatureSpec {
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
};

struct HookDefinition {
    const char* id;
    const char* label_key;
    const char* description_key;
    std::uint32_t rva;
    const char* risk;
};

struct ResourceDefinition {
    const char* id;
    const char* label_key;
    const char* feature_name;
    std::array<const char*, 4> slots;
    std::size_t slot_count;
    std::uint32_t dynamic_offset;
    std::uint32_t constant_offset;
};

struct ExpansionDefinition {
    const char* id;
    const char* label_key;
    const char* display_name;
    int priority;
    const char* status;
    const char* external_status;
    const char* external_strategy;
    const char* internal_strategy;
    std::array<const char*, 8> sdk_clues;
    std::size_t sdk_clue_count;
    std::array<const char*, 4> hook_feature_names;
    std::size_t hook_feature_name_count;
    std::array<const char*, 6> verification_notes;
    std::size_t verification_note_count;
};

struct FeatureParamDefinition {
    const char* id;
    const char* feature_id;
    const char* label_key;
    const char* value_type;
    const char* control;
    double default_value;
    double min_value;
    double max_value;
    double step;
    const char* unit;
    const char* status;
    std::array<double, 8> allowed_values;
    std::size_t allowed_value_count;
    const char* applied_when;
    const char* description;
};

struct HotkeyDefinition {
    const char* id;
    const char* label_key;
    const char* display_name;
    const char* default_binding;
    bool global;
    bool editable;
    const char* status;
    const char* command;
    const char* target;
    double value;
};

inline constexpr std::array<FeatureSpec, 7> kFeatureSpecs = {
    FeatureSpec{"food", "Food capture", FeatureKind::Capture, 0x26B149u, "45 2B 54 13 44", "0F AF D0 41 01 D2 49 63 D2 66 41 0F 3A 16 D2 03 45 2B 54 13 44 48 63 51 40 4C 8B 81 E0 00 00 00 4D 8B 58 08 4D 8B 40 10 49 8B 3C D3 48 C1 E2 04", 0x26B139u, 16u, 5u, { "r11", "rdx", "", "" }, 2u, false, false, -1, false, 0.0, false, false},
    FeatureSpec{"wood", "Wood capture", FeatureKind::Capture, 0x1BE8C6u, "44 8B 6C 10 44", "41 7C 45 0F B7 C0 41 0F AF D0 44 01 CA 48 63 D2 44 8B 6C 10 44 48 63 41 18 48 8B 91 80 00 00 00 4C 8B 42 08 4C 8B 52 10 4D 8B 0C C0 48 C1 E0 04", 0x1BE8B6u, 16u, 5u, { "rax", "rdx", "", "" }, 2u, true, true, 0, false, 0.0, false, false},
    FeatureSpec{"stone", "Stone capture", FeatureKind::Capture, 0x1BE9A3u, "44 8B 64 02 44", "00 00 45 0F B7 C9 45 0F AF C1 41 01 C0 49 63 C0 44 8B 64 02 44 48 63 41 20 48 8B 91 A0 00 00 00 4C 8B 42 08 48 8B 52 10 4D 8B 14 C0 48 C1 E0 04", 0x1BE993u, 16u, 5u, { "rdx", "rax", "", "" }, 2u, true, true, 0, false, 0.0, false, false},
    FeatureSpec{"iron", "Iron capture", FeatureKind::Capture, 0x26B069u, "45 2B 4C 12 44", "0F AF C8 41 01 D1 49 63 D1 66 41 0F 3A 16 D1 02 45 2B 4C 12 44 48 63 51 28 4C 8B 81 C0 00 00 00 4D 8B 50 08 4D 8B 40 10 49 8B 34 D2 48 C1 E2 04", 0x26B059u, 16u, 5u, { "r10", "rdx", "", "" }, 2u, false, false, -1, false, 0.0, false, false},
    FeatureSpec{"init", "Init", FeatureKind::Capture, 0x26B149u, "45 2B 54 13 44", "0F AF D0 41 01 D2 49 63 D2 66 41 0F 3A 16 D2 03 45 2B 54 13 44 48 63 51 40 4C 8B 81 E0 00 00 00 4D 8B 58 08 4D 8B 40 10 49 8B 3C D3 48 C1 E2 04", 0x26B139u, 16u, 5u, { "r11", "rdx", "", "" }, 2u, false, false, -1, false, 0.0, false, false},
    FeatureSpec{"research_read", "Research progress capture", FeatureKind::Capture, 0x6D9D1Fu, "F3 41 0F 11 06", "0F 10 00 F3 0F 59 06 F3 0F 5E C1 F3 41 0F 58 06 F3 41 0F 11 06 48 8B BE 90 00 00 00 44 0F B6 BE 88 00 00 00 45 84 FF 0F 85 B4 00 00 00 48 8B 46", 0x6D9D0Fu, 16u, 5u, { "r14", "", "", "" }, 1u, true, true, 0, false, 0.0, false, false},
    FeatureSpec{"research_instant", "Instant research", FeatureKind::InstantResearch, 0x6D9D1Fu, "F3 41 0F 11 06", "0F 10 00 F3 0F 59 06 F3 0F 5E C1 F3 41 0F 58 06 F3 41 0F 11 06 48 8B BE 90 00 00 00 44 0F B6 BE 88 00 00 00 45 84 FF 0F 85 B4 00 00 00 48 8B 46", 0x6D9D0Fu, 16u, 5u, { "", "", "", "" }, 0u, true, true, 0, false, 0.0, false, false}
};

inline constexpr std::array<HookDefinition, 5> kHookDefinitions = {
    HookDefinition{"init", "init", "initDesc", 0x26B149u, "low"},
    HookDefinition{"wood", "wood", "resourceCaptureDesc", 0x1BE8C6u, "low"},
    HookDefinition{"stone", "stone", "resourceCaptureDesc", 0x1BE9A3u, "low"},
    HookDefinition{"iron", "iron", "resourceCaptureDesc", 0x26B069u, "low"},
    HookDefinition{"research_instant", "researchInstant", "researchInstantDesc", 0x6D9D1Fu, "medium"}
};

inline constexpr std::array<ResourceDefinition, 6> kResourceDefinitions = {
    ResourceDefinition{"food", "food", "init", { "r11", "rdx", "", "" }, 2u, 0x44u, 0x0u},
    ResourceDefinition{"wood", "wood", "wood", { "rax", "rdx", "", "" }, 2u, 0x44u, 0x0u},
    ResourceDefinition{"stone", "stone", "stone", { "rdx", "rax", "", "" }, 2u, 0x44u, 0x0u},
    ResourceDefinition{"iron", "iron", "iron", { "r10", "rdx", "", "" }, 2u, 0x44u, 0x0u},
    ResourceDefinition{"soul", "soul", "resource_state", { "", "", "", "" }, 0u, 0x18u, 0x0u},
    ResourceDefinition{"coin", "coin", "resource_state", { "", "", "", "" }, 0u, 0x14u, 0x0u}
};

inline constexpr std::array<ExpansionDefinition, 11> kExpansionDefinitions = {
    ExpansionDefinition{"sandbox_mode", "sandboxMode", "Sandbox mode", 0, "experimental", "experimental", "managed_sandbox_mode_bridge", "Managed bridge temporarily sets missionConfiguration.type to Sandbox, creates a minimal sandboxOverride when absent, and restores both on shutdown.", { "Components.SingletonComponents.CurrentSettingsSingleton", "ScriptableObjectDefinitions.MissionConfiguration.MissionType.Sandbox", "ScriptableObjectDefinitions.ConfigOverrides.SandboxOverride", "ScriptableObjectDefinitions.ConfigOverrides.SandboxCheats", "", "", "", "" }, 4u, { "sandbox_mode", "", "", "" }, 1u, { "Managed bridge path temporarily changes CurrentSettingsSingleton.missionConfiguration.type to Sandbox on the game main thread.", "If sandboxOverride is missing, the bridge creates a minimal runtime SandboxOverride so SandboxCheats can be read by game systems.", "The original mission type and sandboxOverride are captured and restored by sandbox_mode off or shutdown.", "Overlay does not expose sandbox_mode as a standalone card; native sandbox cheat toggles use this path only while active and restore it when the last one is disabled.", "Responses expose trainerOverride so callers can distinguish game Sandbox state from trainer overrides.", "" }, 5u},
    ExpansionDefinition{"instant_build", "instantBuild", "Instant build", 1, "experimental", "experimental", "managed_auto_sandbox_cheat_proxy", "Managed bridge temporarily changes MissionType to Sandbox, writes SandboxCheats.immediateConstruction, applies the construction ECS proxy, and restores when no managed sandbox cheat remains.", { "Systems.ConstructionSystems.ConstructionSystem", "BuildConstructionJob", "Components.RawComponents.ConstructionTime", "", "", "", "", "" }, 3u, { "instant_build", "", "", "" }, 1u, { "Managed bridge auto-enters MissionType.Sandbox, writes SandboxCheats.immediateConstruction, then proxies the native effect on ConstructionWorkCollector.", "The bridge captures/restores missionConfiguration.type and sandboxOverride when the last managed sandbox cheat is disabled.", "Verify ConstructionWorkCollector reaches completion and building becomes usable.", "", "", "" }, 3u},
    ExpansionDefinition{"resource_gain_multiplier", "resourceGainMultiplier", "Resource gain multiplier", 2, "runtime-ready", "runtime-ready", "managed_semantic_ecs_param_bridge", "Managed bridge tracks resource snapshots and writes positive-delta compensation during feature.tick.", { "CalculateResourceChanges", "ApplyResourceChanges", "ResourceProduceJob", "Components.WorkerCatchResource", "", "", "", "" }, 4u, { "", "", "", "" }, 0u, { "Managed bridge captures resource snapshots and compensates only positive deltas during feature.tick.", "Verify building/training/research costs and negative deltas are not multiplied.", "Cross-check worker delivery and production gains against the displayed resource values.", "", "", "" }, 3u},
    ExpansionDefinition{"free_build_train", "freeBuildTrain", "Free build / train", 3, "experimental", "experimental", "managed_auto_sandbox_cheat_proxy", "Managed bridge temporarily changes MissionType to Sandbox, writes SandboxCheats.freeConstructionAndTrain, applies zero-cost PriceBase proxy blobs, and restores originals.", { "PrepareEnoughFreeSpaceResourceJob", "CheckEnoughFreeSpaceResourceJob", "ScriptableObjectDefinitions.Structs.BuildResourcesCoefficients", "", "", "", "", "" }, 3u, { "free_build_train", "", "", "" }, 1u, { "Managed bridge auto-enters MissionType.Sandbox, writes SandboxCheats.freeConstructionAndTrain, then proxies price effects through PriceBase blobs.", "Turning the feature off or shutting down must restore sandboxOverride and every captured PriceBase blob reference.", "Verify ResourcesChangeTracker.Enough, SpentCurrent, BuildResourcesCoefficients, and ArmyTrainingSystem stay in sync.", "Do not publish if UI says affordable but click execution still fails.", "", "" }, 4u},
    ExpansionDefinition{"research_speed_multiplier", "researchSpeedMultiplier", "Research speed multiplier", 4, "runtime-ready", "runtime-ready", "managed_semantic_ecs_param_bridge", "Managed bridge writes ResearchContainerSingleton.Container.ResearchSpeed and restores the original value when reset.", { "Systems.ResearchSystem", "UpdateResearchSpeedJob", "Components.RawComponents.ResearchComponents.ResearchProgressData", "", "", "", "", "" }, 3u, { "", "", "", "" }, 0u, { "Managed bridge writes ResearchContainerSingleton.Container.ResearchSpeed from the game main thread.", "Resetting the multiplier to 1x must restore the original research speed value.", "Verify completeResearches is updated and unlocked tech is usable, not just progress UI.", "", "", "" }, 3u},
    ExpansionDefinition{"resource_capacity_multiplier", "resourceCapacityMultiplier", "Resource capacity multiplier", 5, "runtime-ready", "runtime-ready", "managed_semantic_ecs_param_bridge", "Managed bridge replaces StorageBase capacity blobs with scaled runtime blobs and restores originals when reset.", { "Systems.GameStateSystems.ResourceState", "UpdateResourceStorages", "Utility.InterfacesStorage.IResourceStorage", "", "", "", "", "" }, 3u, { "", "", "", "" }, 0u, { "Managed bridge backs up StorageBase blobs and scales capacity fields on per-entity replacement blobs.", "Resetting the multiplier to 1x must restore every captured StorageBase blob reference.", "Verify storage UI, actual storage acceptance, and overflow checks agree.", "", "", "" }, 3u},
    ExpansionDefinition{"instant_train", "instantTrain", "Instant train", 6, "experimental", "experimental", "managed_auto_sandbox_cheat_proxy", "Managed bridge temporarily changes MissionType to Sandbox, writes SandboxCheats.immediateTrain, applies the training ECS proxy, and restores when no managed sandbox cheat remains.", { "Systems.GameStateSystems.TrainItemState", "Systems.GameStateSystems.UpdateSelectedTrainersJob", "Components.Commands.BuildingCommands.SelfProducerPauseCommand", "", "", "", "", "" }, 3u, { "instant_train", "", "", "" }, 1u, { "Managed bridge auto-enters MissionType.Sandbox, writes SandboxCheats.immediateTrain, then proxies training completion through UnitTrainingProcess.", "Verify unit entity spawns and queue state clears, not just progress bar.", "", "", "", "" }, 2u},
    ExpansionDefinition{"army_population_limit", "armyPopulationLimit", "Army and population limit", 7, "needs-signature", "needs-signature", "patch_limit_update_jobs", "Patch UpdateArmyLimitJob and MaxPopulationCheatCommand handling in injected runtime.", { "Systems.GameStateSystems.UpdateArmyLimitJob", "Components.RawComponents.MaxPopulationCheatCommand", "Systems.PeoplePopulationSystem", "", "", "", "", "" }, 3u, { "", "", "", "" }, 0u, { "CE/Burst: locate UpdateArmyLimitJob and related population limit writes.", "Verify actual recruit/resident checks use the patched limit.", "", "", "", "" }, 2u},
    ExpansionDefinition{"food_consumption_multiplier", "foodConsumptionMultiplier", "Food consumption multiplier", 8, "needs-signature", "needs-signature", "patch_food_consumption_jobs", "Patch ProcessCitizensToHungryJob or food-consuming modifiers in injected runtime.", { "ProcessCitizensToHungryJob", "ProcessHungryCitizensJob", "Components.RawComponents.BuildingFoodConsumingModifiersCalculateTask", "", "", "", "", "" }, 3u, { "", "", "", "" }, 0u, { "CE/Burst: locate FoodConsumingSystem.ProcessHungryCitizensJob consumption delta.", "Only reduce consumption; do not skip hunger/death event accounting.", "", "", "", "" }, 2u},
    ExpansionDefinition{"fast_repair", "fastRepair", "Fast repair", 9, "needs-signature", "needs-signature", "patch_repair_progress_job", "Patch AutoRepair_Per_Building_Job or BuildingRepairCommand handling in injected runtime.", { "AutoRepair_Per_Building_Job", "Components.Commands.BuildingRepairCommand", "Components.RawComponents.UIComponents.GameStateUpdateGlobalRepair", "", "", "", "", "" }, 3u, { "", "", "", "" }, 0u, { "CE/Burst: locate AutoRepairTrackSystem.AutoRepair_Per_Building_Job progress delta.", "Verify repair command state and resource costs remain coherent.", "", "", "", "" }, 2u},
    ExpansionDefinition{"friendly_invincible", "friendlyInvincible", "Friendly invincible", 10, "internal-first", "internal-first", "not_recommended_until_faction_filter_is_verified", "Patch health or damage jobs after filtering Citizen and player-owned building entities.", { "Components.Citizen", "Components.RawComponents.UIComponents.GameStateUpdateHealth", "Systems.GameStateSystems.SelectedUnitsState", "", "", "", "", "" }, 3u, { "", "", "", "" }, 0u, { "Needs entity ownership/faction filter before any damage prevention patch.", "Prefer managed/BepInEx-style semantic hook over a broad damage AOB patch.", "", "", "", "" }, 2u}
};

inline constexpr std::array<FeatureParamDefinition, 3> kFeatureParamDefinitions = {
    FeatureParamDefinition{"resource_gain_multiplier", "resource_gain_multiplier", "resourceGainMultiplier", "float", "slider-input", 1, 1, 10, 1, "x", "runtime-ready", { 1, 2, 5, 10, 0, 0, 0, 0 }, 4u, "managed-semantic-ecs-tick", "Managed bridge compensates positive ECS resource deltas during feature.tick; costs and negative deltas are left unchanged."},
    FeatureParamDefinition{"research_speed_multiplier", "research_speed_multiplier", "researchSpeedMultiplier", "float", "slider-input", 1, 1, 10, 1, "x", "runtime-ready", { 1, 2, 5, 10, 0, 0, 0, 0 }, 4u, "managed-semantic-ecs", "Managed bridge writes ResearchContainerSingleton.Container.ResearchSpeed and restores the original value when reset."},
    FeatureParamDefinition{"resource_capacity_multiplier", "resource_capacity_multiplier", "resourceCapacityMultiplier", "float", "slider-input", 1, 1, 10, 1, "x", "runtime-ready", { 1, 2, 5, 10, 0, 0, 0, 0 }, 4u, "managed-semantic-ecs", "Managed bridge backs up StorageBase blobs, scales capacity fields, and restores originals when reset."}
};

inline constexpr std::array<HotkeyDefinition, 12> kHotkeyDefinitions = {
    HotkeyDefinition{"overlay.toggle", "overlayToggle", "Toggle overlay", "F10", true, true, "confirmed", "overlay.toggle", "", 0},
    HotkeyDefinition{"overlay.show", "overlayShow", "Show overlay", "", true, true, "confirmed", "overlay.show", "", 0},
    HotkeyDefinition{"overlay.hide", "overlayHide", "Hide overlay", "", true, true, "confirmed", "overlay.hide", "", 0},
    HotkeyDefinition{"section.resources.toggle", "sectionResourcesToggle", "Collapse resources", "", false, true, "confirmed", "section.toggle", "resources", 0},
    HotkeyDefinition{"section.parameters.toggle", "sectionParametersToggle", "Collapse multipliers", "", false, true, "confirmed", "section.toggle", "parameters", 0},
    HotkeyDefinition{"section.experimental.toggle", "sectionExperimentalToggle", "Collapse experimental", "", false, true, "confirmed", "section.toggle", "experimental", 0},
    HotkeyDefinition{"hook.research_instant.toggle", "researchInstantHotkey", "Toggle instant research", "", true, true, "confirmed", "hook.toggle", "research_instant", 0},
    HotkeyDefinition{"feature.instant_build.toggle", "instantBuildHotkey", "Toggle instant build", "", true, true, "experimental", "feature.toggle", "instant_build", 0},
    HotkeyDefinition{"feature.instant_train.toggle", "instantTrainHotkey", "Toggle instant train", "", true, true, "experimental", "feature.toggle", "instant_train", 0},
    HotkeyDefinition{"feature.free_build_train.toggle", "freeBuildTrainHotkey", "Toggle free build/train", "", true, true, "experimental", "feature.toggle", "free_build_train", 0},
    HotkeyDefinition{"param.resource_gain_multiplier.2x", "resourceGain2xHotkey", "Resource gain 2x", "", true, true, "runtime-ready", "feature.param.set", "resource_gain_multiplier", 2},
    HotkeyDefinition{"param.research_speed_multiplier.2x", "researchSpeed2xHotkey", "Research speed 2x", "", true, true, "runtime-ready", "feature.param.set", "research_speed_multiplier", 2}
};

}  // namespace diplomacy::generated
