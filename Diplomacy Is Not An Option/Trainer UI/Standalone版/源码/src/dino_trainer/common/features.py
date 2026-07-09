from __future__ import annotations

from dataclasses import dataclass


@dataclass(frozen=True)
class FeatureSpec:
    name: str
    label: str
    rva_hint: int
    original: bytes
    signature: str
    signature_start_rva: int
    anchor_offset: int
    overwrite_len: int
    capture_registers: tuple[str, ...] = ()
    kind: str = "capture"
    allow_ambiguous: bool = False
    candidate_index: int | None = None
    patch_float: float | None = None
    patch_bool: bool | None = None


@dataclass(frozen=True)
class ValuePath:
    feature_name: str
    slots: tuple[str, ...] = ()
    dynamic_offset: int = 0
    constant_offset: int = 0


@dataclass(frozen=True)
class SdkExpansionFeature:
    id: str
    label_key: str
    display_name: str
    priority: int
    external_status: str
    external_strategy: str
    internal_strategy: str
    sdk_clues: tuple[str, ...]
    hook_feature_names: tuple[str, ...] = ()


FOOD_SIGNATURE = (
    "0F AF D0 41 01 D2 49 63 D2 66 41 0F 3A 16 D2 03 "
    "45 2B 54 13 44 48 63 51 40 4C 8B 81 E0 00 00 00 "
    "4D 8B 58 08 4D 8B 40 10 49 8B 3C D3 48 C1 E2 04"
)
WOOD_SIGNATURE = (
    "41 7C 45 0F B7 C0 41 0F AF D0 44 01 CA 48 63 D2 "
    "44 8B 6C 10 44 48 63 41 18 48 8B 91 80 00 00 00 "
    "4C 8B 42 08 4C 8B 52 10 4D 8B 0C C0 48 C1 E0 04"
)
STONE_SIGNATURE = (
    "00 00 45 0F B7 C9 45 0F AF C1 41 01 C0 49 63 C0 "
    "44 8B 64 02 44 48 63 41 20 48 8B 91 A0 00 00 00 "
    "4C 8B 42 08 48 8B 52 10 4D 8B 14 C0 48 C1 E0 04"
)
IRON_SIGNATURE = (
    "0F AF C8 41 01 D1 49 63 D1 66 41 0F 3A 16 D1 02 "
    "45 2B 4C 12 44 48 63 51 28 4C 8B 81 C0 00 00 00 "
    "4D 8B 50 08 4D 8B 40 10 49 8B 34 D2 48 C1 E2 04"
)
RESOURCE_WIDE_SIGNATURE = (
    "40 66 41 0F 6E C9 66 0F 3A 22 CA 01 66 0F FE C1 "
    "66 0F D6 44 18 44 89 74 18 4C 5B 5F 5E 41 5C 41 "
    "5E 41 5F 5D C3 55 41 57 41 56 41 54 56 57 53 48"
)
RESEARCH_SIGNATURE = (
    "0F 10 00 F3 0F 59 06 F3 0F 5E C1 F3 41 0F 58 06 "
    "F3 41 0F 11 06 48 8B BE 90 00 00 00 44 0F B6 BE "
    "88 00 00 00 45 84 FF 0F 85 B4 00 00 00 48 8B 46"
)
INSTANT_BUILD_SIGNATURE = (
    "48 8B ?? ?? ?? ?? ?? 48 85 ?? 0F 84 ?? ?? ?? ?? F3 0F ?? ?? ?? ?? ?? ??"
)
INSTANT_TRAIN_SIGNATURE = (
    "F3 0F ?? ?? ?? ?? ?? ?? F3 0F ?? ?? ?? ?? ?? ?? 0F 2F ??"
)
FREE_BUILD_TRAIN_SIGNATURE = (
    "0F B6 ?? ?? ?? ?? ?? 84 C0 0F 84 ?? ?? ?? ?? 0F B6 ?? ?? ?? ?? ??"
)
MOVE_SPEED_SIGNATURE = (
    "F3 0F 10 ?? ?? ?? ?? ?? F3 0F 59 ?? ?? ?? ?? ?? F3 0F 11 ?? ?? ?? ?? ??"
)


FEATURE_SPECS = {
    "food": FeatureSpec(
        name="food",
        label="Food capture",
        rva_hint=0x26B149,
        original=bytes.fromhex("45 2B 54 13 44"),
        signature=FOOD_SIGNATURE,
        signature_start_rva=0x26B139,
        anchor_offset=16,
        overwrite_len=5,
        capture_registers=("r11", "rdx"),
    ),
    "wood": FeatureSpec(
        name="wood",
        label="Wood capture",
        rva_hint=0x1BE8C6,
        original=bytes.fromhex("44 8B 6C 10 44"),
        signature=WOOD_SIGNATURE,
        signature_start_rva=0x1BE8B6,
        anchor_offset=16,
        overwrite_len=5,
        capture_registers=("rax", "rdx"),
        allow_ambiguous=True,
        candidate_index=0,
    ),
    "stone": FeatureSpec(
        name="stone",
        label="Stone capture",
        rva_hint=0x1BE9A3,
        original=bytes.fromhex("44 8B 64 02 44"),
        signature=STONE_SIGNATURE,
        signature_start_rva=0x1BE993,
        anchor_offset=16,
        overwrite_len=5,
        capture_registers=("rdx", "rax"),
        allow_ambiguous=True,
        candidate_index=0,
    ),
    "iron": FeatureSpec(
        name="iron",
        label="Iron capture",
        rva_hint=0x26B069,
        original=bytes.fromhex("45 2B 4C 12 44"),
        signature=IRON_SIGNATURE,
        signature_start_rva=0x26B059,
        anchor_offset=16,
        overwrite_len=5,
        capture_registers=("r10", "rdx"),
    ),
    "crystal": FeatureSpec(
        name="crystal",
        label="Crystal capture",
        rva_hint=0x20CF0B,
        original=bytes.fromhex("66 0F D6 44 18 44"),
        signature=RESOURCE_WIDE_SIGNATURE,
        signature_start_rva=0x20CEFB,
        anchor_offset=16,
        overwrite_len=6,
        capture_registers=("rax", "rbx"),
        allow_ambiguous=True,
        candidate_index=0,
    ),
    "coin": FeatureSpec(
        name="coin",
        label="Coin capture",
        rva_hint=0x22960B,
        original=bytes.fromhex("66 0F D6 44 18 44"),
        signature=RESOURCE_WIDE_SIGNATURE,
        signature_start_rva=0x2295FB,
        anchor_offset=16,
        overwrite_len=6,
        capture_registers=("rax", "rbx"),
        allow_ambiguous=True,
        candidate_index=3,
    ),
    "init": FeatureSpec(
        name="init",
        label="Init",
        rva_hint=0x26B149,
        original=bytes.fromhex("45 2B 54 13 44"),
        signature=FOOD_SIGNATURE,
        signature_start_rva=0x26B139,
        anchor_offset=16,
        overwrite_len=5,
        capture_registers=("r11", "rdx"),
    ),
    "research_read": FeatureSpec(
        name="research_read",
        label="Research progress capture",
        rva_hint=0x6D9D1F,
        original=bytes.fromhex("F3 41 0F 11 06"),
        signature=RESEARCH_SIGNATURE,
        signature_start_rva=0x6D9D0F,
        anchor_offset=16,
        overwrite_len=5,
        capture_registers=("r14",),
        allow_ambiguous=True,
        candidate_index=0,
    ),
    "research_instant": FeatureSpec(
        name="research_instant",
        label="Instant research",
        rva_hint=0x6D9D1F,
        original=bytes.fromhex("F3 41 0F 11 06"),
        signature=RESEARCH_SIGNATURE,
        signature_start_rva=0x6D9D0F,
        anchor_offset=16,
        overwrite_len=5,
        kind="instant_research",
        allow_ambiguous=True,
        candidate_index=0,
    ),
    "instant_build": FeatureSpec(
        name="instant_build",
        label="Instant Build",
        rva_hint=0,
        original=bytes.fromhex("F3 0F 11 00"),
        signature=INSTANT_BUILD_SIGNATURE,
        signature_start_rva=0,
        anchor_offset=0,
        overwrite_len=5,
        kind="force_xmm0_float",
        allow_ambiguous=True,
        patch_float=1.0,
    ),
    "instant_train": FeatureSpec(
        name="instant_train",
        label="Instant Train",
        rva_hint=0,
        original=bytes.fromhex("F3 0F 11 00"),
        signature=INSTANT_TRAIN_SIGNATURE,
        signature_start_rva=0,
        anchor_offset=0,
        overwrite_len=5,
        kind="force_float_store",
        allow_ambiguous=True,
        patch_float=0.0,
    ),
    "free_build_train": FeatureSpec(
        name="free_build_train",
        label="Free Build / Train",
        rva_hint=0,
        original=bytes.fromhex("84 C0 0F 84"),
        signature=FREE_BUILD_TRAIN_SIGNATURE,
        signature_start_rva=0,
        anchor_offset=7,
        overwrite_len=6,
        kind="force_bool",
        allow_ambiguous=True,
        patch_bool=True,
    ),
    "citizen_move_speed": FeatureSpec(
        name="citizen_move_speed",
        label="Citizen Move Speed",
        rva_hint=0,
        original=bytes.fromhex("F3 0F 59 C0"),
        signature=MOVE_SPEED_SIGNATURE,
        signature_start_rva=0,
        anchor_offset=0,
        overwrite_len=5,
        kind="force_xmm0_float",
        allow_ambiguous=True,
        patch_float=2.0,
    ),
}


RESOURCE_CAPTURE_HOOK_NAMES = (
    "init",
    "wood",
    "stone",
    "iron",
)

BRIDGE_HOOK_NAMES = (
    "init",
    "wood",
    "stone",
    "iron",
    "research_instant",
)

TRAINER_FEATURE_NAMES = (
    "wood",
    "stone",
    "iron",
    "init",
    "research_instant",
    "instant_build",
    "instant_train",
    "free_build_train",
    "citizen_move_speed",
)

EXPERIMENTAL_HOOK_NAMES = (
    "instant_build",
    "free_build_train",
    "instant_train",
)

RESOLVABLE_FEATURE_NAMES = (
    "wood",
    "stone",
    "iron",
    "init",
    "research_instant",
)

CONFIRMED_SIGNATURE_NAMES = (
    "food",
    "wood",
    "stone",
    "iron",
    "crystal",
    "coin",
    "init",
    "research_read",
    "research_instant",
)


RESOURCE_VALUE_PATHS = {
    "food": ValuePath("init", ("r11", "rdx"), dynamic_offset=0x44),
    "wood": ValuePath("wood", ("rax", "rdx"), dynamic_offset=0x44),
    "stone": ValuePath("stone", ("rdx", "rax"), dynamic_offset=0x44),
    "iron": ValuePath("iron", ("r10", "rdx"), dynamic_offset=0x44),
    "crystal": ValuePath("crystal", ("rax", "rbx"), dynamic_offset=0x44),
    "coin": ValuePath("coin", ("rax", "rbx"), dynamic_offset=0x44),
}

RESOURCE_NAMES = ("food", "wood", "stone", "iron", "crystal", "coin")

RESOURCE_STATE_OFFSETS = {
    "food": 0x00,
    "wood": 0x08,
    "stone": 0x0C,
    "iron": 0x10,
    "coin": 0x14,
    "crystal": 0x18,
}

RESOURCE_STATE_BACKED_NAMES = ("crystal", "coin")


SDK_EXPANSION_FEATURES = (
    SdkExpansionFeature(
        id="instant_build",
        label_key="instantBuild",
        display_name="Instant build",
        priority=1,
        external_status="experimental",
        external_strategy="confirm_burst_signature_then_force_progress_store",
        internal_strategy="Patch ConstructionSystem BuildConstructionJob or ConstructionTime in injected runtime.",
        sdk_clues=(
            "Systems.ConstructionSystems.ConstructionSystem",
            "BuildConstructionJob",
            "Components.RawComponents.ConstructionTime",
        ),
        hook_feature_names=("instant_build",),
    ),
    SdkExpansionFeature(
        id="resource_gain_multiplier",
        label_key="resourceGainMultiplier",
        display_name="Resource gain multiplier",
        priority=2,
        external_status="needs-signature",
        external_strategy="hook_resource_delta",
        internal_strategy="Patch ApplyResourceChanges or ResourceProduceJob and multiply positive deltas before commit.",
        sdk_clues=(
            "CalculateResourceChanges",
            "ApplyResourceChanges",
            "ResourceProduceJob",
            "Components.WorkerCatchResource",
        ),
    ),
    SdkExpansionFeature(
        id="free_build_train",
        label_key="freeBuildTrain",
        display_name="Free build / train",
        priority=3,
        external_status="experimental",
        external_strategy="confirm_resource_check_signature_then_force_bool",
        internal_strategy="Patch CheckEnoughFreeSpaceResourceJob or construction/train cost checks in injected runtime.",
        sdk_clues=(
            "PrepareEnoughFreeSpaceResourceJob",
            "CheckEnoughFreeSpaceResourceJob",
            "ScriptableObjectDefinitions.Structs.BuildResourcesCoefficients",
        ),
        hook_feature_names=("free_build_train",),
    ),
    SdkExpansionFeature(
        id="research_speed_multiplier",
        label_key="researchSpeedMultiplier",
        display_name="Research speed multiplier",
        priority=4,
        external_status="needs-signature",
        external_strategy="hook_research_progress_delta",
        internal_strategy="Patch UpdateResearchSpeedJob or ResearchProgressData in injected runtime.",
        sdk_clues=(
            "Systems.ResearchSystem",
            "UpdateResearchSpeedJob",
            "Components.RawComponents.ResearchComponents.ResearchProgressData",
        ),
    ),
    SdkExpansionFeature(
        id="resource_capacity_multiplier",
        label_key="resourceCapacityMultiplier",
        display_name="Resource capacity multiplier",
        priority=5,
        external_status="needs-signature",
        external_strategy="patch_resource_storage_capacity",
        internal_strategy="Patch UpdateResourceStorages or ResourceState capacity writes in injected runtime.",
        sdk_clues=(
            "Systems.GameStateSystems.ResourceState",
            "UpdateResourceStorages",
            "Utility.InterfacesStorage.IResourceStorage",
        ),
    ),
    SdkExpansionFeature(
        id="instant_train",
        label_key="instantTrain",
        display_name="Instant train",
        priority=6,
        external_status="experimental",
        external_strategy="confirm_training_progress_signature_then_force_store",
        internal_strategy="Patch TrainItemState or trainer progress jobs in injected runtime.",
        sdk_clues=(
            "Systems.GameStateSystems.TrainItemState",
            "Systems.GameStateSystems.UpdateSelectedTrainersJob",
            "Components.Commands.BuildingCommands.SelfProducerPauseCommand",
        ),
        hook_feature_names=("instant_train",),
    ),
    SdkExpansionFeature(
        id="army_population_limit",
        label_key="armyPopulationLimit",
        display_name="Army and population limit",
        priority=7,
        external_status="needs-signature",
        external_strategy="patch_limit_update_jobs",
        internal_strategy="Patch UpdateArmyLimitJob and MaxPopulationCheatCommand handling in injected runtime.",
        sdk_clues=(
            "Systems.GameStateSystems.UpdateArmyLimitJob",
            "Components.RawComponents.MaxPopulationCheatCommand",
            "Systems.PeoplePopulationSystem",
        ),
    ),
    SdkExpansionFeature(
        id="food_consumption_multiplier",
        label_key="foodConsumptionMultiplier",
        display_name="Food consumption multiplier",
        priority=8,
        external_status="needs-signature",
        external_strategy="patch_food_consumption_jobs",
        internal_strategy="Patch ProcessCitizensToHungryJob or food-consuming modifiers in injected runtime.",
        sdk_clues=(
            "ProcessCitizensToHungryJob",
            "ProcessHungryCitizensJob",
            "Components.RawComponents.BuildingFoodConsumingModifiersCalculateTask",
        ),
    ),
    SdkExpansionFeature(
        id="fast_repair",
        label_key="fastRepair",
        display_name="Fast repair",
        priority=9,
        external_status="needs-signature",
        external_strategy="patch_repair_progress_job",
        internal_strategy="Patch AutoRepair_Per_Building_Job or BuildingRepairCommand handling in injected runtime.",
        sdk_clues=(
            "AutoRepair_Per_Building_Job",
            "Components.Commands.BuildingRepairCommand",
            "Components.RawComponents.UIComponents.GameStateUpdateGlobalRepair",
        ),
    ),
    SdkExpansionFeature(
        id="friendly_invincible",
        label_key="friendlyInvincible",
        display_name="Friendly invincible",
        priority=10,
        external_status="internal-first",
        external_strategy="not_recommended_until_faction_filter_is_verified",
        internal_strategy="Patch health or damage jobs after filtering Citizen and player-owned building entities.",
        sdk_clues=(
            "Components.Citizen",
            "Components.RawComponents.UIComponents.GameStateUpdateHealth",
            "Systems.GameStateSystems.SelectedUnitsState",
        ),
    ),
)

SDK_EXPANSION_FEATURE_IDS = tuple(feature.id for feature in SDK_EXPANSION_FEATURES)
