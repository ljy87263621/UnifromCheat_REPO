from dino_trainer.standalone.gui_theme import (
    DARK_SURFACE_COLORS,
    LAYOUT_SPEC,
    STYLE_SHEET,
    assert_dark_theme_contract,
)


def test_dark_theme_contract_rejects_default_white_surfaces():
    assert_dark_theme_contract()
    assert "#ffffff" not in STYLE_SHEET.lower()
    assert "background: white" not in STYLE_SHEET.lower()


def test_scroll_and_view_surfaces_are_explicitly_dark():
    for selector in ("#workScroll", "#workScroll QWidget", "#workContent", "QAbstractScrollArea"):
        assert selector in STYLE_SHEET
    for color in DARK_SURFACE_COLORS:
        assert color in STYLE_SHEET


def test_layout_spec_uses_dashboard_plus_two_column_work_area():
    assert LAYOUT_SPEC["sidebar_width"] == 236
    assert LAYOUT_SPEC["desktop_min_width"] >= 1120
    assert LAYOUT_SPEC["resource_columns"] == 2
    assert LAYOUT_SPEC["overview_grid"] == ("hooks", "resources", "research")
