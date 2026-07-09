from __future__ import annotations


LAYOUT_SPEC = {
    "desktop_min_width": 1120,
    "desktop_min_height": 700,
    "sidebar_width": 236,
    "resource_columns": 2,
    "overview_grid": ("hooks", "resources", "research"),
}


DARK_SURFACE_COLORS = (
    "#0d1015",
    "#11151b",
    "#171c23",
    "#20262f",
)


STYLE_SHEET = """
#shell, QMainWindow, QWidget {
    background-color: #0d1015;
    color: #eff3f6;
}
#sidebar {
    background-color: #171c23;
    border-right: 1px solid #303944;
}
#workspace, #workContent, #workViewport, #workScroll QWidget, QAbstractScrollArea {
    background-color: #0d1015;
}
#workScroll {
    background-color: #0d1015;
    border: 0;
}
#mainGrid {
    background-color: transparent;
}
#brandMark {
    background-color: #d6ff5f;
    color: #111317;
    border: 1px solid #b9df4f;
    border-radius: 4px;
    font-size: 22px;
    font-weight: 900;
}
#brandTitle {
    color: #eff3f6;
    font-size: 18px;
    font-weight: 800;
}
#brandSubtitle, #mutedLabel, QLabel[role="muted"] {
    color: #9aa6b2;
    font-size: 12px;
}
#navButton {
    min-height: 38px;
    padding: 0 12px;
    color: #dce5eb;
    background-color: #20262f;
    border: 1px solid #303944;
    text-align: left;
    border-radius: 4px;
}
#navButton:hover {
    border-color: #d6ff5f;
    background-color: #26303b;
}
#navButton:checked {
    color: #111317;
    background-color: #d6ff5f;
    border-color: #d6ff5f;
    font-weight: 800;
}
#sidebarStatus, #notice, #sectionBlock {
    background-color: #171c23;
    border: 1px solid #303944;
    border-radius: 4px;
}
#statusDot {
    border-radius: 5px;
    background-color: #9aa6b2;
}
#statusDot[state="attached"] {
    background-color: #5ff0a7;
}
#statusDot[state="scanning"] {
    background-color: #ffca67;
}
#statusDot[state="failed"] {
    background-color: #ff6d6d;
}
#sidebarStatusText {
    color: #eff3f6;
    font-weight: 700;
}
#toolbar {
    background-color: transparent;
}
#connectionBadge, #processBadge {
    min-height: 32px;
    padding: 0 10px;
    color: #9aa6b2;
    background-color: #171c23;
    border: 1px solid #303944;
    border-radius: 4px;
}
#connectionBadge {
    color: #eff3f6;
    font-weight: 800;
}
#connectionBadge[state="attached"] {
    color: #5ff0a7;
    border-color: #3b8f69;
}
#connectionBadge[state="scanning"] {
    color: #ffca67;
    border-color: #9b7638;
}
#connectionBadge[state="failed"] {
    color: #ff6d6d;
    border-color: #954848;
}
#iconButton, #iconButtonWide, #primaryAction, #ghostAction, #rowAction {
    min-height: 34px;
    padding: 0 12px;
    color: #eff3f6;
    background-color: #20262f;
    border: 1px solid #303944;
    border-radius: 4px;
}
#iconButton:hover, #iconButtonWide:hover, #primaryAction:hover, #ghostAction:hover, #rowAction:hover {
    border-color: #d6ff5f;
    background-color: #26303b;
}
#primaryAction {
    color: #111317;
    background-color: #d6ff5f;
    border-color: #d6ff5f;
    font-weight: 800;
}
#adapterLabel {
    color: #d6ff5f;
    font-size: 12px;
    font-weight: 900;
}
#metricPanel {
    min-height: 96px;
    background-color: #171c23;
    border: 1px solid #303944;
    border-radius: 4px;
}
#metricPanel[accent="accent"] {
    border-top: 3px solid #d6ff5f;
}
#metricPanel[accent="green"] {
    border-top: 3px solid #5ff0a7;
}
#metricPanel[accent="amber"] {
    border-top: 3px solid #ffca67;
}
#metricValue {
    color: #eff3f6;
    font-size: 34px;
    font-weight: 900;
}
#sectionTitle {
    min-height: 42px;
    border-bottom: 1px solid #303944;
    background-color: #171c23;
}
QLabel[id^="sectionTitle_"], #rowTitle {
    color: #eff3f6;
    font-weight: 800;
}
#hookRow, #researchRow {
    border-bottom: 1px solid #29313a;
    background-color: #171c23;
}
#switch {
    min-width: 48px;
    max-width: 48px;
    min-height: 26px;
    max-height: 26px;
    background-color: transparent;
}
#switch::indicator {
    width: 46px;
    height: 24px;
    border: 1px solid #303944;
    background-color: #20262f;
    border-radius: 4px;
}
#switch::indicator:checked {
    background-color: #d6ff5f;
    border-color: #d6ff5f;
}
#detailGrid {
    background-color: #171c23;
}
#detailChip {
    min-height: 30px;
    padding: 0 10px;
    color: #9aa6b2;
    background-color: #20262f;
    border: 1px solid #303944;
    border-radius: 4px;
    font-family: "Cascadia Mono", "Consolas";
    font-size: 12px;
}
#detailChip[state="active"] {
    color: #5ff0a7;
    border-color: #3b8f69;
}
#codeLabel {
    color: #69d7ff;
    font-family: "Cascadia Mono", "Consolas";
    font-size: 12px;
}
#pill, #stateChip {
    padding: 4px 8px;
    color: #9aa6b2;
    background-color: #20262f;
    border: 1px solid #303944;
    border-radius: 4px;
}
#stateChip[state="ready"] {
    color: #5ff0a7;
    border-color: #3b8f69;
}
#stateChip[state="stale"] {
    color: #ffca67;
    border-color: #9b7638;
}
#resourceTable {
    background-color: #171c23;
}
#tableHead {
    min-height: 34px;
    padding: 0 12px;
    color: #9aa6b2;
    background-color: #171c23;
    border-bottom: 1px solid #303944;
    font-size: 12px;
    font-weight: 800;
}
#tableCell {
    min-height: 50px;
    background-color: #171c23;
    border-bottom: 1px solid #29313a;
}
#valueInput, #selectInput {
    min-height: 32px;
    color: #eff3f6;
    background-color: #20262f;
    border: 1px solid #303944;
    border-radius: 4px;
    padding: 0 8px;
}
#valueInput:focus, #selectInput:focus {
    border-color: #69d7ff;
}
QSpinBox::up-button, QSpinBox::down-button, QDoubleSpinBox::up-button, QDoubleSpinBox::down-button {
    background-color: #26303b;
    border-left: 1px solid #303944;
}
QComboBox QAbstractItemView {
    color: #eff3f6;
    background-color: #171c23;
    selection-background-color: #26303b;
    border: 1px solid #303944;
}
#logPanel {
    min-height: 170px;
    color: #dbe4ea;
    background-color: #11151b;
    border: 0;
    font-family: "Cascadia Mono", "Consolas";
    font-size: 12px;
    padding: 8px;
}
QScrollBar:vertical {
    width: 10px;
    background-color: #0d1015;
}
QScrollBar::handle:vertical {
    background-color: #303944;
    border-radius: 4px;
}
QToolTip {
    color: #eff3f6;
    background-color: #20262f;
    border: 1px solid #303944;
}
"""


def assert_dark_theme_contract() -> None:
    lowered = STYLE_SHEET.lower()
    forbidden = ("#fff", "#ffffff", "background: white", "background-color: white")
    found = [value for value in forbidden if value in lowered]
    if found:
        raise AssertionError(f"light surfaces are not allowed in dark trainer UI: {found}")
    required = ("#workViewport", "#workContent", "QAbstractScrollArea", "#sectionBlock")
    missing = [selector for selector in required if selector not in STYLE_SHEET]
    if missing:
        raise AssertionError(f"dark surface selectors missing: {missing}")
