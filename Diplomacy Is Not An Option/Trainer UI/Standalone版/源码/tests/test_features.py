from dino_trainer.features import (
    BRIDGE_HOOK_NAMES,
    EXPERIMENTAL_HOOK_NAMES,
    FEATURE_SPECS,
    RESOURCE_CAPTURE_HOOK_NAMES,
    RESOURCE_VALUE_PATHS,
    RESOLVABLE_FEATURE_NAMES,
    SDK_EXPANSION_FEATURE_IDS,
    SDK_EXPANSION_FEATURES,
    TRAINER_FEATURE_NAMES,
)


def test_current_feature_specs_cover_ct_offsets():
    assert FEATURE_SPECS["food"].rva_hint == 0x26B149
    assert FEATURE_SPECS["wood"].rva_hint == 0x1BE8C6
    assert FEATURE_SPECS["stone"].rva_hint == 0x1BE9A3
    assert FEATURE_SPECS["iron"].rva_hint == 0x26B069
    assert FEATURE_SPECS["crystal"].rva_hint == 0x20CF0B
    assert FEATURE_SPECS["coin"].rva_hint == 0x22960B
    assert FEATURE_SPECS["init"].rva_hint == 0x26B149
    assert FEATURE_SPECS["research_read"].rva_hint == 0x6D9D1F
    assert FEATURE_SPECS["research_instant"].rva_hint == 0x6D9D1F
    assert FEATURE_SPECS["instant_build"].kind == "force_xmm0_float"
    assert FEATURE_SPECS["instant_train"].kind == "force_float_store"
    assert FEATURE_SPECS["free_build_train"].kind == "force_bool"
    assert FEATURE_SPECS["citizen_move_speed"].kind == "force_xmm0_float"


def test_public_trainer_features_include_new_hooks():
    assert BRIDGE_HOOK_NAMES == ("init", "wood", "stone", "iron", "research_instant")
    assert RESOURCE_CAPTURE_HOOK_NAMES == ("init", "wood", "stone", "iron")
    assert TRAINER_FEATURE_NAMES == (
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
    assert RESOLVABLE_FEATURE_NAMES == (
        "wood",
        "stone",
        "iron",
        "init",
        "research_instant",
    )
    assert "unified" not in FEATURE_SPECS
    assert FEATURE_SPECS["init"].label == "Init"


def test_sdk_expansion_catalog_tracks_ten_candidate_features():
    assert SDK_EXPANSION_FEATURE_IDS == (
        "instant_build",
        "resource_gain_multiplier",
        "free_build_train",
        "research_speed_multiplier",
        "resource_capacity_multiplier",
        "instant_train",
        "army_population_limit",
        "food_consumption_multiplier",
        "fast_repair",
        "friendly_invincible",
    )

    phase_one = {feature.id: feature for feature in SDK_EXPANSION_FEATURES[:6]}
    assert phase_one["instant_build"].external_status == "experimental"
    assert phase_one["resource_gain_multiplier"].external_strategy == "hook_resource_delta"
    assert phase_one["free_build_train"].hook_feature_names == ("free_build_train",)
    assert phase_one["research_speed_multiplier"].internal_strategy == "Patch UpdateResearchSpeedJob or ResearchProgressData in injected runtime."
    assert phase_one["resource_capacity_multiplier"].sdk_clues == (
        "Systems.GameStateSystems.ResourceState",
        "UpdateResourceStorages",
        "Utility.InterfacesStorage.IResourceStorage",
    )
    assert phase_one["instant_train"].hook_feature_names == ("instant_train",)


def test_experimental_hook_names_stay_out_of_default_resolver_surface():
    assert EXPERIMENTAL_HOOK_NAMES == ("instant_build", "free_build_train", "instant_train")
    assert set(EXPERIMENTAL_HOOK_NAMES) <= set(TRAINER_FEATURE_NAMES)
    assert set(EXPERIMENTAL_HOOK_NAMES).isdisjoint(RESOLVABLE_FEATURE_NAMES)


def test_ambiguous_burst_clone_specs_keep_rva_hints():
    assert FEATURE_SPECS["wood"].candidate_index == 0
    assert FEATURE_SPECS["stone"].candidate_index == 0
    assert FEATURE_SPECS["crystal"].allow_ambiguous is True
    assert FEATURE_SPECS["crystal"].candidate_index == 0
    assert FEATURE_SPECS["coin"].allow_ambiguous is True
    assert FEATURE_SPECS["coin"].candidate_index == 3
    assert FEATURE_SPECS["research_read"].allow_ambiguous is True
    assert FEATURE_SPECS["research_read"].candidate_index == 0


def test_value_paths_match_ct_expressions():
    assert RESOURCE_VALUE_PATHS["food"].feature_name == "init"
    assert RESOURCE_VALUE_PATHS["food"].slots == ("r11", "rdx")
    assert RESOURCE_VALUE_PATHS["wood"].feature_name == "wood"
    assert RESOURCE_VALUE_PATHS["wood"].slots == ("rax", "rdx")
    assert RESOURCE_VALUE_PATHS["stone"].feature_name == "stone"
    assert RESOURCE_VALUE_PATHS["stone"].slots == ("rdx", "rax")
    assert RESOURCE_VALUE_PATHS["iron"].feature_name == "iron"
    assert RESOURCE_VALUE_PATHS["iron"].slots == ("r10", "rdx")
    assert RESOURCE_VALUE_PATHS["crystal"].feature_name == "crystal"
    assert RESOURCE_VALUE_PATHS["crystal"].slots == ("rax", "rbx")
    assert RESOURCE_VALUE_PATHS["coin"].feature_name == "coin"
    assert RESOURCE_VALUE_PATHS["coin"].slots == ("rax", "rbx")
    assert all(path.dynamic_offset == 0x44 for path in RESOURCE_VALUE_PATHS.values())
    assert all(path.constant_offset == 0 for path in RESOURCE_VALUE_PATHS.values())
    assert not any(name.startswith("unified_") for name in RESOURCE_VALUE_PATHS)
