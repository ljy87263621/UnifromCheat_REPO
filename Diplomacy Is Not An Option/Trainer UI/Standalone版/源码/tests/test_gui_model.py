from dino_trainer.gui import EXPANSION_ROWS, RESOURCE_ROWS, RESEARCH_MODES, TRAINER_HOOK_KEYS, TRANSLATIONS
from dino_trainer.standalone.gui_model import (
    RESOURCE_CAPTURE_HOOK_KEYS,
    ResourceStatus,
    TrainerGuiModel,
    format_address,
)


def test_gui_exposes_init_and_single_research_entry():
    assert TRAINER_HOOK_KEYS == ("init", "research")
    assert [mode.feature_name for mode in RESEARCH_MODES] == ["research_read", "research_instant"]


def test_resource_rows_use_single_read_write_path():
    assert [row.path_name for row in RESOURCE_ROWS] == ["food", "wood", "stone", "iron", "crystal", "coin"]


def test_expansion_rows_show_first_six_sdk_candidates():
    assert [row.id for row in EXPANSION_ROWS] == [
        "instant_build",
        "resource_gain_multiplier",
        "free_build_train",
        "research_speed_multiplier",
        "resource_capacity_multiplier",
        "instant_train",
    ]


def test_translations_include_english_and_chinese_labels():
    assert TRANSLATIONS["en"]["attach"] == "Attach / Resolve"
    assert TRANSLATIONS["zh"]["attach"] == "附加 / 解析"
    assert TRANSLATIONS["zh"]["init"] == "初始化"


def test_gui_model_tracks_resource_capture_group():
    model = TrainerGuiModel()

    assert RESOURCE_CAPTURE_HOOK_KEYS == ("init", "wood", "stone", "iron")
    assert model.resource_capture_active is False
    assert model.resource_capture_progress == "0/4"

    model.sync_status(
        {
            "pid": 1234,
            "module": r"C:\Game\lib_burst_generated.dll",
            "module_base": 0x7FF800000000,
            "active": ["init", "wood", "stone", "iron"],
            "resolved": {},
        }
    )

    assert model.connection_state == "attached"
    assert model.process.pid == 1234
    assert model.process.module == "lib_burst_generated.dll"
    assert model.process.base == "0x7FF800000000"
    assert model.resource_capture_active is True
    assert model.resource_capture_progress == "4/4"


def test_gui_model_updates_resources_and_limits_logs():
    model = TrainerGuiModel(max_logs=3)

    model.update_resource("food", 0x100244, 500)
    assert model.resources["food"].address == "0x100244"
    assert model.resources["food"].value == 500
    assert model.resources["food"].status == ResourceStatus.READY

    model.mark_resource_stale("food")
    assert model.resources["food"].status == ResourceStatus.STALE

    for index in range(5):
        model.add_log("info", f"line {index}")

    assert [entry.message for entry in model.logs] == ["line 4", "line 3", "line 2"]


def test_sync_definition_rebuilds_hooks_and_resources():
    model = TrainerGuiModel()
    model.sync_definition(
        {
            "process": {"name": "Game.exe", "module": "burst.dll"},
            "hooks": [
                {"id": "init", "labelKey": "init", "descriptionKey": "initDesc", "rva": 0x1234, "risk": "low"},
                {
                    "id": "research_instant",
                    "labelKey": "researchInstant",
                    "descriptionKey": "researchInstantDesc",
                    "rva": 0x5678,
                    "risk": "medium",
                },
            ],
            "resources": [
                {"id": "food", "labelKey": "food"},
                {"id": "coin", "labelKey": "coin"},
            ],
        }
    )

    assert model.process.name == "Game.exe"
    assert model.process.module == "burst.dll"
    assert list(model.hooks) == ["init", "research_instant"]
    assert model.hooks["research_instant"].rva == "0x5678"
    assert list(model.resources) == ["food", "coin"]


def test_format_address_uses_zero_for_empty_values():
    assert format_address(None) == "0x00000000"
    assert format_address(0) == "0x00000000"
    assert format_address(0xABCD) == "0xABCD"
