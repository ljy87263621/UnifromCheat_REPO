from dino_trainer.ct_export import build_cheat_table, build_current_trainer_table
from dino_trainer.features import FEATURE_SPECS


def test_ct_export_contains_public_feature_scripts():
    table = build_cheat_table(FEATURE_SPECS, ("instant_build", "instant_train", "free_build_train", "citizen_move_speed"))

    assert "Diplomacy Standalone Trainer" in table
    assert "Instant Build" in table
    assert "Instant Train" in table
    assert "Free Build / Train" in table
    assert "Citizen Move Speed" in table
    assert "aobscanmodule(instant_build" in table


def test_ct_export_rejects_capture_only_features():
    try:
        build_cheat_table(FEATURE_SPECS, ("init",))
    except ValueError as exc:
        assert "cannot export capture feature" in str(exc)
    else:
        raise AssertionError("capture feature exported to CT")


def test_ct_export_writes_table_to_path(tmp_path):
    from dino_trainer.ct_export import write_cheat_table

    path = tmp_path / "Diplomacy generated.CT"
    write_cheat_table(path)

    assert path.read_text(encoding="utf-8").startswith("<?xml")
    assert "瞬间研究" in path.read_text(encoding="utf-8")
    assert "读取研究进度" not in path.read_text(encoding="utf-8")
    assert "资源统一初始化" not in path.read_text(encoding="utf-8")
    assert "Instant Build" not in path.read_text(encoding="utf-8")


def test_current_ct_matches_client_surface():
    table = build_current_trainer_table()

    assert "食物数值初始化" in table
    assert "木材数值初始化" in table
    assert "石材数值初始化" in table
    assert "铁数值初始化" in table
    assert "水晶" in table
    assert "金币" in table
    assert "瞬间研究" in table
    assert "读取研究进度" not in table
    assert "资源统一初始化" not in table
    assert "crystal_rax" not in table
    assert "coin_rax" not in table
