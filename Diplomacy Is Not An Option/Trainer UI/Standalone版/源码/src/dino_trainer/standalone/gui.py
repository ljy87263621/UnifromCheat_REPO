from __future__ import annotations

import sys
from dataclasses import dataclass

from ..common.features import FEATURE_SPECS, SDK_EXPANSION_FEATURES
from ..localization import TRANSLATIONS
from ..qt_compat import QT_API, QtCore, QtGui, QtWidgets
from ..dll_injection.backend import DllInjectionBackend
from .gui_model import (
    RESOURCE_CAPTURE_HOOK_KEYS,
    ConnectionState,
    ResourceStatus,
    TrainerGuiModel,
)
from .gui_theme import LAYOUT_SPEC, STYLE_SHEET


@dataclass(frozen=True)
class ResourceRow:
    path_name: str
    label_key: str


@dataclass(frozen=True)
class ResearchMode:
    label_key: str
    feature_name: str


RESOURCE_ROWS = (
    ResourceRow("food", "food"),
    ResourceRow("wood", "wood"),
    ResourceRow("stone", "stone"),
    ResourceRow("iron", "iron"),
    ResourceRow("crystal", "crystal"),
    ResourceRow("coin", "coin"),
)

RESEARCH_MODES = (
    ResearchMode("research_read", "research_read"),
    ResearchMode("research_instant", "research_instant"),
)

EXPANSION_ROWS = SDK_EXPANSION_FEATURES[:6]

TRAINER_HOOK_KEYS = ("init", "research")


def _alignment(name: str):
    flags = getattr(QtCore.Qt, "AlignmentFlag", QtCore.Qt)
    return getattr(flags, name)


def _orientation(name: str):
    values = getattr(QtCore.Qt, "Orientation", QtCore.Qt)
    return getattr(values, name)


def _cursor(name: str):
    values = getattr(QtCore.Qt, "CursorShape", QtCore.Qt)
    return getattr(values, name)


def _frame_shape(name: str):
    values = getattr(QtWidgets.QFrame, "Shape", QtWidgets.QFrame)
    return getattr(values, name)


class TrainerWindow(QtWidgets.QMainWindow):
    def __init__(self, backend=None, target_pid: int | None = None):
        super().__init__()
        self.backend = backend or DllInjectionBackend()
        self.target_pid = target_pid
        self.model = TrainerGuiModel()
        self.language = "zh-CN"
        self.active_view = "overview"
        self.active_research_feature: str | None = None

        self.nav_buttons: dict[str, QtWidgets.QPushButton] = {}
        self.sections: dict[str, QtWidgets.QWidget] = {}
        self.metric_values: dict[str, QtWidgets.QLabel] = {}
        self.capture_detail_labels: dict[str, QtWidgets.QLabel] = {}
        self.value_inputs: dict[str, QtWidgets.QSpinBox] = {}
        self.resource_labels: dict[str, QtWidgets.QLabel] = {}
        self.resource_address_labels: dict[str, QtWidgets.QLabel] = {}
        self.resource_status_labels: dict[str, QtWidgets.QLabel] = {}
        self.read_buttons: dict[str, QtWidgets.QPushButton] = {}
        self.write_buttons: dict[str, QtWidgets.QPushButton] = {}
        self.expansion_name_labels: dict[str, QtWidgets.QLabel] = {}
        self.expansion_status_labels: dict[str, QtWidgets.QLabel] = {}
        self.expansion_strategy_labels: dict[str, QtWidgets.QLabel] = {}

        self.resize(LAYOUT_SPEC["desktop_min_width"], 760)
        self.setMinimumSize(LAYOUT_SPEC["desktop_min_width"], LAYOUT_SPEC["desktop_min_height"])
        self._build_ui()
        self._apply_style()
        self.apply_language()
        self.refresh_status(log_resolved=False)

    def tr(self, key: str) -> str:
        return TRANSLATIONS.get(self.language, TRANSLATIONS["en-US"]).get(key, key)

    def _build_ui(self) -> None:
        root = QtWidgets.QWidget()
        root.setObjectName("shell")
        shell = QtWidgets.QHBoxLayout(root)
        shell.setContentsMargins(0, 0, 0, 0)
        shell.setSpacing(0)

        shell.addWidget(self._build_sidebar())
        shell.addWidget(self._build_workspace(), 1)
        self.setCentralWidget(root)

    def _build_sidebar(self) -> QtWidgets.QWidget:
        sidebar = QtWidgets.QFrame()
        sidebar.setObjectName("sidebar")
        sidebar.setFixedWidth(LAYOUT_SPEC["sidebar_width"])
        layout = QtWidgets.QVBoxLayout(sidebar)
        layout.setContentsMargins(18, 20, 18, 18)
        layout.setSpacing(18)

        brand = QtWidgets.QHBoxLayout()
        brand.setSpacing(12)
        mark = QtWidgets.QLabel("D")
        mark.setObjectName("brandMark")
        mark.setAlignment(_alignment("AlignCenter"))
        mark.setFixedSize(42, 42)
        self.title_label = QtWidgets.QLabel()
        self.title_label.setObjectName("brandTitle")
        self.subtitle_label = QtWidgets.QLabel()
        self.subtitle_label.setObjectName("brandSubtitle")
        title_stack = QtWidgets.QVBoxLayout()
        title_stack.setSpacing(2)
        title_stack.addWidget(self.title_label)
        title_stack.addWidget(self.subtitle_label)
        brand.addWidget(mark)
        brand.addLayout(title_stack, 1)
        layout.addLayout(brand)

        nav = QtWidgets.QVBoxLayout()
        nav.setSpacing(8)
        for view, text_key in (
            ("overview", "overview"),
            ("features", "features"),
            ("logs", "logs"),
        ):
            button = QtWidgets.QPushButton()
            button.setObjectName("navButton")
            button.setCheckable(True)
            button.setCursor(_cursor("PointingHandCursor"))
            button.clicked.connect(lambda _checked=False, name=view: self.set_active_view(name))
            self.nav_buttons[view] = button
            nav.addWidget(button)
        nav.addStretch(1)
        layout.addLayout(nav, 1)

        self.sidebar_status = QtWidgets.QFrame()
        self.sidebar_status.setObjectName("sidebarStatus")
        status_layout = QtWidgets.QHBoxLayout(self.sidebar_status)
        status_layout.setContentsMargins(12, 10, 12, 10)
        status_layout.setSpacing(10)
        self.status_dot = QtWidgets.QLabel()
        self.status_dot.setObjectName("statusDot")
        self.status_dot.setFixedSize(10, 10)
        self.status_text = QtWidgets.QLabel()
        self.status_text.setObjectName("sidebarStatusText")
        status_layout.addWidget(self.status_dot)
        status_layout.addWidget(self.status_text, 1)
        layout.addWidget(self.sidebar_status)
        return sidebar

    def _build_workspace(self) -> QtWidgets.QWidget:
        workspace = QtWidgets.QFrame()
        workspace.setObjectName("workspace")
        layout = QtWidgets.QVBoxLayout(workspace)
        layout.setContentsMargins(20, 18, 20, 18)
        layout.setSpacing(14)

        layout.addWidget(self._build_toolbar())
        layout.addWidget(self._build_notice())

        scroll = QtWidgets.QScrollArea()
        scroll.setObjectName("workScroll")
        scroll.setWidgetResizable(True)
        scroll.setFrameShape(_frame_shape("NoFrame"))
        scroll.viewport().setObjectName("workViewport")
        scroll.viewport().setAutoFillBackground(True)
        self._force_dark_widget(scroll.viewport())
        content = QtWidgets.QWidget()
        content.setObjectName("workContent")
        content.setAutoFillBackground(True)
        self._force_dark_widget(content)
        content_layout = QtWidgets.QVBoxLayout(content)
        content_layout.setContentsMargins(0, 0, 0, 0)
        content_layout.setSpacing(12)

        self.sections["metrics"] = self._build_metrics()
        self.sections["hooks"] = self._build_hooks_section()
        self.sections["resources"] = self._build_resources_section()
        self.sections["research"] = self._build_research_section()
        self.sections["expansions"] = self._build_expansions_section()
        self.sections["logs"] = self._build_log_section()

        grid = QtWidgets.QGridLayout()
        grid.setObjectName("mainGrid")
        grid.setContentsMargins(0, 0, 0, 0)
        grid.setHorizontalSpacing(12)
        grid.setVerticalSpacing(12)
        grid.addWidget(self.sections["metrics"], 0, 0, 1, 2)
        grid.addWidget(self.sections["hooks"], 1, 0)
        grid.addWidget(self.sections["resources"], 1, 1, 2, 1)
        grid.addWidget(self.sections["research"], 2, 0)
        grid.addWidget(self.sections["expansions"], 3, 0, 1, 2)
        grid.addWidget(self.sections["logs"], 4, 0, 1, 2)
        grid.setColumnStretch(0, 2)
        grid.setColumnStretch(1, 3)
        grid.setRowStretch(1, 0)
        grid.setRowStretch(2, 0)
        grid.setRowStretch(3, 0)
        grid.setRowStretch(4, 1)
        content_layout.addLayout(grid)
        content_layout.addStretch(1)
        scroll.setWidget(content)
        layout.addWidget(scroll, 1)
        return workspace

    def _build_toolbar(self) -> QtWidgets.QWidget:
        toolbar = QtWidgets.QFrame()
        toolbar.setObjectName("toolbar")
        layout = QtWidgets.QHBoxLayout(toolbar)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(12)

        process_strip = QtWidgets.QHBoxLayout()
        process_strip.setSpacing(8)
        self.connection_badge = QtWidgets.QLabel()
        self.connection_badge.setObjectName("connectionBadge")
        self.pid_badge = QtWidgets.QLabel()
        self.pid_badge.setObjectName("processBadge")
        self.module_badge = QtWidgets.QLabel()
        self.module_badge.setObjectName("processBadge")
        self.base_badge = QtWidgets.QLabel()
        self.base_badge.setObjectName("processBadge")
        process_strip.addWidget(self.connection_badge)
        process_strip.addWidget(self.pid_badge)
        process_strip.addWidget(self.module_badge)
        process_strip.addWidget(self.base_badge)
        process_strip.addStretch(1)
        layout.addLayout(process_strip, 1)

        self.refresh_button = QtWidgets.QPushButton()
        self.refresh_button.setObjectName("iconButton")
        self.refresh_button.setCursor(_cursor("PointingHandCursor"))
        self.refresh_button.clicked.connect(lambda: self.refresh_status(log_resolved=True))
        self.language_button = QtWidgets.QPushButton("EN / 中")
        self.language_button.setObjectName("iconButtonWide")
        self.language_button.setCursor(_cursor("PointingHandCursor"))
        self.language_button.clicked.connect(self.toggle_language)
        self.attach_button = QtWidgets.QPushButton()
        self.attach_button.setObjectName("primaryAction")
        self.attach_button.setCursor(_cursor("PointingHandCursor"))
        self.attach_button.clicked.connect(self.toggle_attach)
        layout.addWidget(self.refresh_button)
        layout.addWidget(self.language_button)
        layout.addWidget(self.attach_button)
        return toolbar

    def _build_notice(self) -> QtWidgets.QWidget:
        self.notice = QtWidgets.QFrame()
        self.notice.setObjectName("notice")
        layout = QtWidgets.QHBoxLayout(self.notice)
        layout.setContentsMargins(12, 9, 12, 9)
        layout.setSpacing(10)
        self.adapter_label = QtWidgets.QLabel()
        self.adapter_label.setObjectName("adapterLabel")
        self.notice_label = QtWidgets.QLabel()
        self.notice_label.setObjectName("mutedLabel")
        layout.addWidget(self.adapter_label)
        layout.addWidget(self.notice_label, 1)
        return self.notice

    def _build_metrics(self) -> QtWidgets.QWidget:
        frame = QtWidgets.QFrame()
        frame.setObjectName("metrics")
        layout = QtWidgets.QHBoxLayout(frame)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(12)
        for key, accent in (("hooks", "accent"), ("resources", "green"), ("research", "amber")):
            panel = QtWidgets.QFrame()
            panel.setObjectName("metricPanel")
            panel.setProperty("accent", accent)
            panel_layout = QtWidgets.QVBoxLayout(panel)
            panel_layout.setContentsMargins(16, 14, 16, 14)
            panel_layout.setSpacing(6)
            label = QtWidgets.QLabel()
            label.setObjectName(f"metricLabel_{key}")
            label.setProperty("role", "muted")
            value = QtWidgets.QLabel()
            value.setObjectName("metricValue")
            caption = QtWidgets.QLabel()
            caption.setObjectName(f"metricCaption_{key}")
            caption.setProperty("role", "muted")
            self.metric_values[key] = value
            panel_layout.addWidget(label)
            panel_layout.addWidget(value)
            panel_layout.addWidget(caption)
            layout.addWidget(panel, 1)
        return frame

    def _build_hooks_section(self) -> QtWidgets.QWidget:
        section, body = self._section("hooks", "")

        row = QtWidgets.QFrame()
        row.setObjectName("hookRow")
        row_layout = QtWidgets.QHBoxLayout(row)
        row_layout.setContentsMargins(12, 10, 12, 10)
        row_layout.setSpacing(12)
        self.resource_capture_switch = QtWidgets.QCheckBox()
        self.resource_capture_switch.setObjectName("switch")
        self.resource_capture_switch.setCursor(_cursor("PointingHandCursor"))
        self.resource_capture_switch.clicked.connect(self.toggle_resource_captures)
        copy = QtWidgets.QVBoxLayout()
        copy.setSpacing(3)
        self.resource_capture_title = QtWidgets.QLabel()
        self.resource_capture_title.setObjectName("rowTitle")
        self.resource_capture_desc = QtWidgets.QLabel()
        self.resource_capture_desc.setObjectName("mutedLabel")
        copy.addWidget(self.resource_capture_title)
        copy.addWidget(self.resource_capture_desc)
        self.capture_progress_label = QtWidgets.QLabel()
        self.capture_progress_label.setObjectName("codeLabel")
        self.capture_risk_label = QtWidgets.QLabel("low")
        self.capture_risk_label.setObjectName("pill")
        row_layout.addWidget(self.resource_capture_switch)
        row_layout.addLayout(copy, 1)
        row_layout.addWidget(self.capture_progress_label)
        row_layout.addWidget(self.capture_risk_label)
        body.addWidget(row)

        detail = QtWidgets.QFrame()
        detail.setObjectName("detailGrid")
        detail_layout = QtWidgets.QGridLayout(detail)
        detail_layout.setContentsMargins(12, 0, 12, 12)
        detail_layout.setHorizontalSpacing(10)
        detail_layout.setVerticalSpacing(8)
        for index, hook_id in enumerate(RESOURCE_CAPTURE_HOOK_KEYS):
            label = QtWidgets.QLabel()
            label.setObjectName("detailChip")
            self.capture_detail_labels[hook_id] = label
            detail_layout.addWidget(label, index // 2, index % 2)
        body.addWidget(detail)
        return section

    def _build_resources_section(self) -> QtWidgets.QWidget:
        section, body = self._section("resources", "targetValue")
        table = QtWidgets.QFrame()
        table.setObjectName("resourceTable")
        grid = QtWidgets.QGridLayout(table)
        grid.setContentsMargins(0, 0, 0, 0)
        grid.setHorizontalSpacing(0)
        grid.setVerticalSpacing(0)
        headers = ("resource", "value", "address", "status", "actions")
        for column, key in enumerate(headers):
            label = QtWidgets.QLabel()
            label.setObjectName("tableHead")
            label.setProperty("column", key)
            grid.addWidget(label, 0, column)

        self.resource_header_labels = table.findChildren(QtWidgets.QLabel, "tableHead")
        for row_index, row in enumerate(RESOURCE_ROWS, start=1):
            name = QtWidgets.QLabel()
            name.setObjectName("rowTitle")
            input_box = QtWidgets.QSpinBox()
            input_box.setObjectName("valueInput")
            input_box.setRange(0, 2_000_000_000)
            input_box.setValue(9999)
            address = QtWidgets.QLabel("0x00000000")
            address.setObjectName("codeLabel")
            status = QtWidgets.QLabel()
            status.setObjectName("stateChip")
            read_button = QtWidgets.QPushButton()
            read_button.setObjectName("rowAction")
            read_button.setCursor(_cursor("PointingHandCursor"))
            read_button.clicked.connect(lambda _checked=False, path=row.path_name: self.read_resource(path))
            write_button = QtWidgets.QPushButton()
            write_button.setObjectName("rowAction")
            write_button.setCursor(_cursor("PointingHandCursor"))
            write_button.clicked.connect(lambda _checked=False, path=row.path_name: self.write_resource(path))

            action_box = QtWidgets.QWidget()
            action_layout = QtWidgets.QHBoxLayout(action_box)
            action_layout.setContentsMargins(0, 0, 0, 0)
            action_layout.setSpacing(6)
            action_layout.addWidget(read_button)
            action_layout.addWidget(write_button)

            self.resource_labels[row.path_name] = name
            self.value_inputs[row.path_name] = input_box
            self.resource_address_labels[row.path_name] = address
            self.resource_status_labels[row.path_name] = status
            self.read_buttons[row.path_name] = read_button
            self.write_buttons[row.path_name] = write_button

            for column, widget in enumerate((name, input_box, address, status, action_box)):
                cell = QtWidgets.QFrame()
                cell.setObjectName("tableCell")
                cell_layout = QtWidgets.QHBoxLayout(cell)
                cell_layout.setContentsMargins(12, 8, 12, 8)
                cell_layout.addWidget(widget, 1)
                grid.addWidget(cell, row_index, column)
        grid.setColumnStretch(0, 2)
        grid.setColumnStretch(1, 1)
        grid.setColumnStretch(2, 1)
        grid.setColumnStretch(3, 1)
        grid.setColumnStretch(4, 2)
        body.addWidget(table)
        return section

    def _build_research_section(self) -> QtWidgets.QWidget:
        section, body = self._section("research", "instantResearch")
        row = QtWidgets.QFrame()
        row.setObjectName("researchRow")
        layout = QtWidgets.QHBoxLayout(row)
        layout.setContentsMargins(12, 12, 12, 12)
        layout.setSpacing(12)

        self.research_switch = QtWidgets.QCheckBox()
        self.research_switch.setObjectName("switch")
        self.research_switch.setCursor(_cursor("PointingHandCursor"))
        self.research_switch.clicked.connect(self.toggle_research)

        copy = QtWidgets.QVBoxLayout()
        copy.setSpacing(4)
        self.research_title = QtWidgets.QLabel()
        self.research_title.setObjectName("rowTitle")
        self.research_desc = QtWidgets.QLabel()
        self.research_desc.setObjectName("mutedLabel")
        copy.addWidget(self.research_title)
        copy.addWidget(self.research_desc)

        self.research_mode = QtWidgets.QComboBox()
        self.research_mode.setObjectName("selectInput")
        self.research_mode.currentIndexChanged.connect(self.switch_research_mode)
        self.research_input = QtWidgets.QDoubleSpinBox()
        self.research_input.setObjectName("valueInput")
        self.research_input.setRange(0.0, 1.0)
        self.research_input.setSingleStep(0.05)
        self.research_input.setValue(1.0)
        self.research_write_button = QtWidgets.QPushButton()
        self.research_write_button.setObjectName("rowAction")
        self.research_write_button.setCursor(_cursor("PointingHandCursor"))
        self.research_write_button.clicked.connect(self.write_research)

        layout.addWidget(self.research_switch)
        layout.addLayout(copy, 1)
        layout.addWidget(self.research_mode)
        layout.addWidget(self.research_input)
        layout.addWidget(self.research_write_button)
        body.addWidget(row)
        return section

    def _build_expansions_section(self) -> QtWidgets.QWidget:
        section, body = self._section("expansions", "sdkExpansionDesc")
        table = QtWidgets.QFrame()
        table.setObjectName("resourceTable")
        grid = QtWidgets.QGridLayout(table)
        grid.setContentsMargins(0, 0, 0, 0)
        grid.setHorizontalSpacing(0)
        grid.setVerticalSpacing(0)

        headers = ("feature", "status", "strategy")
        for column, key in enumerate(headers):
            label = QtWidgets.QLabel()
            label.setObjectName("tableHead")
            label.setProperty("column", key)
            grid.addWidget(label, 0, column)

        self.expansion_header_labels = table.findChildren(QtWidgets.QLabel, "tableHead")
        for row_index, feature in enumerate(EXPANSION_ROWS, start=1):
            name = QtWidgets.QLabel()
            name.setObjectName("rowTitle")
            status = QtWidgets.QLabel(feature.external_status)
            status.setObjectName("stateChip")
            strategy = QtWidgets.QLabel(feature.external_strategy)
            strategy.setObjectName("mutedLabel")
            strategy.setWordWrap(True)

            self.expansion_name_labels[feature.id] = name
            self.expansion_status_labels[feature.id] = status
            self.expansion_strategy_labels[feature.id] = strategy

            for column, widget in enumerate((name, status, strategy)):
                cell = QtWidgets.QFrame()
                cell.setObjectName("tableCell")
                cell_layout = QtWidgets.QHBoxLayout(cell)
                cell_layout.setContentsMargins(12, 8, 12, 8)
                cell_layout.addWidget(widget, 1)
                grid.addWidget(cell, row_index, column)

        grid.setColumnStretch(0, 2)
        grid.setColumnStretch(1, 1)
        grid.setColumnStretch(2, 4)
        body.addWidget(table)
        return section

    def _build_log_section(self) -> QtWidgets.QWidget:
        section, body = self._section("logs", "")
        self.clear_logs_button = QtWidgets.QPushButton()
        self.clear_logs_button.setObjectName("ghostAction")
        self.clear_logs_button.clicked.connect(self.clear_logs)
        self.section_title_actions["logs"].addWidget(self.clear_logs_button)

        self.log = QtWidgets.QPlainTextEdit()
        self.log.setObjectName("logPanel")
        self.log.setReadOnly(True)
        self.log.setMaximumBlockCount(300)
        body.addWidget(self.log)
        return section

    def _section(self, key: str, caption_key: str) -> tuple[QtWidgets.QWidget, QtWidgets.QVBoxLayout]:
        section = QtWidgets.QFrame()
        section.setObjectName("sectionBlock")
        layout = QtWidgets.QVBoxLayout(section)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(0)

        title = QtWidgets.QFrame()
        title.setObjectName("sectionTitle")
        title_layout = QtWidgets.QHBoxLayout(title)
        title_layout.setContentsMargins(14, 0, 14, 0)
        title_layout.setSpacing(8)
        label = QtWidgets.QLabel()
        label.setObjectName(f"sectionTitle_{key}")
        caption = QtWidgets.QLabel()
        caption.setObjectName(f"sectionCaption_{key}")
        caption.setProperty("role", "muted")
        actions = QtWidgets.QHBoxLayout()
        actions.setContentsMargins(0, 0, 0, 0)
        actions.setSpacing(8)
        title_layout.addWidget(label)
        title_layout.addStretch(1)
        title_layout.addWidget(caption)
        title_layout.addLayout(actions)
        layout.addWidget(title)

        body = QtWidgets.QVBoxLayout()
        body.setContentsMargins(0, 0, 0, 0)
        body.setSpacing(0)
        layout.addLayout(body)

        if not hasattr(self, "section_title_labels"):
            self.section_title_labels: dict[str, QtWidgets.QLabel] = {}
            self.section_caption_labels: dict[str, tuple[QtWidgets.QLabel, str]] = {}
            self.section_title_actions: dict[str, QtWidgets.QHBoxLayout] = {}
        self.section_title_labels[key] = label
        self.section_caption_labels[key] = (caption, caption_key)
        self.section_title_actions[key] = actions
        return section, body

    def apply_language(self) -> None:
        self.setWindowTitle(f"{self.tr('title')} - {QT_API}")
        self.title_label.setText(self.tr("title"))
        self.subtitle_label.setText(self.tr("appSubtitle"))
        for view, button in self.nav_buttons.items():
            button.setText(self.tr(view))
        for key, label in self.section_title_labels.items():
            label.setText(self.tr(key))
        for label, key in self.section_caption_labels.values():
            label.setText(self.tr(key) if key else "")

        for key in ("hooks", "resources", "research"):
            self.findChild(QtWidgets.QLabel, f"metricLabel_{key}").setText(self.tr(key))
            self.findChild(QtWidgets.QLabel, f"metricCaption_{key}").setText(
                self.tr("active") if key != "resources" else self.tr("ready")
            )

        self.refresh_button.setText(self.tr("refresh"))
        self.resource_capture_title.setText(self.tr("resourceInit"))
        self.resource_capture_desc.setText(self.tr("resourceInitDesc"))
        self.research_title.setText(self.tr("research"))
        self.research_desc.setText(self.tr("researchDesc"))
        self.research_write_button.setText(self.tr("write_research"))
        self.clear_logs_button.setText(self.tr("clearLogs"))
        self.adapter_label.setText("BACKEND")
        self.notice_label.setText(self.tr("backendNotice"))

        for label in self.resource_header_labels:
            key = label.property("column")
            label.setText(self.tr(str(key)))
        for row in RESOURCE_ROWS:
            self.resource_labels[row.path_name].setText(self.tr(row.label_key))
            self.read_buttons[row.path_name].setText(self.tr("read"))
            self.write_buttons[row.path_name].setText(self.tr("write"))
        for label in self.expansion_header_labels:
            key = label.property("column")
            label.setText(self.tr(str(key)))
        for feature in EXPANSION_ROWS:
            self.expansion_name_labels[feature.id].setText(self.tr(feature.label_key))
            self.expansion_status_labels[feature.id].setText(feature.external_status)
            self.expansion_strategy_labels[feature.id].setText(feature.external_strategy)
        self._populate_research_modes()
        self._sync_widgets()

    def _populate_research_modes(self) -> None:
        current = self.research_mode.currentData()
        self.research_mode.blockSignals(True)
        self.research_mode.clear()
        for mode in RESEARCH_MODES:
            self.research_mode.addItem(self.tr(mode.label_key), mode.feature_name)
        if current:
            index = self.research_mode.findData(current)
            if index >= 0:
                self.research_mode.setCurrentIndex(index)
        self.research_mode.blockSignals(False)

    def set_active_view(self, view: str) -> None:
        self.active_view = view
        self._sync_view_visibility()

    def toggle_language(self) -> None:
        self.language = "en-US" if self.language == "zh-CN" else "zh-CN"
        self.apply_language()

    def toggle_attach(self) -> None:
        if self.backend.process is not None:
            self.backend.detach()
            self.model.reset_detached()
            self.model.add_log("warn", self.tr("detached_log"))
            self._sync_widgets()
            return
        self.attach_and_resolve()

    def attach_and_resolve(self) -> None:
        self.model.connection_state = ConnectionState.SCANNING
        self._sync_widgets()
        try:
            self.backend.attach(pid=self.target_pid)
            self.model.add_log("ok", self.tr("attached"))
            self.refresh_status(log_resolved=True)
        except Exception as exc:
            self.model.set_failed()
            self.model.add_log("error", f"Attach failed: {exc}")
            self._sync_widgets()

    def refresh_status(self, log_resolved: bool = True) -> None:
        try:
            status = self.backend.status()
            self.model.sync_status(status)
            if log_resolved and status["resolved"]:
                for name, item in status["resolved"].items():
                    marker = "ambiguous" if item.ambiguous else "unique"
                    self.model.add_log(
                        "info",
                        f"{name}: RVA 0x{item.rva:X}, matches={item.match_count}, {marker}, {item.selection_method}",
                    )
        except Exception as exc:
            self.model.set_failed()
            self.model.add_log("error", f"Refresh failed: {exc}")
        self._sync_widgets()

    def toggle_resource_captures(self, checked: bool) -> None:
        if self.backend.process is None:
            self._set_checkbox(self.resource_capture_switch, False)
            self.model.add_log("warn", self.tr("attach_first"))
            self._sync_widgets()
            return
        try:
            hook_order = RESOURCE_CAPTURE_HOOK_KEYS if checked else tuple(reversed(RESOURCE_CAPTURE_HOOK_KEYS))
            for name in hook_order:
                if checked:
                    self.backend.enable_hook(name)
                else:
                    self.backend.disable_hook(name)
            self.model.add_log("ok" if checked else "info", self.tr("resource_capture_enabled" if checked else "resource_capture_disabled"))
            self.refresh_status(log_resolved=True)
        except Exception as exc:
            self.model.add_log("error", f"resource captures toggle failed: {exc}")
            self.refresh_status(log_resolved=False)

    def toggle_research(self, checked: bool) -> None:
        if self.backend.process is None:
            self._set_checkbox(self.research_switch, False)
            self.model.add_log("warn", self.tr("attach_first"))
            self._sync_widgets()
            return
        try:
            if checked:
                self._enable_selected_research_mode()
            else:
                self._disable_active_research_mode()
            self.refresh_status(log_resolved=True)
        except Exception as exc:
            self._set_checkbox(self.research_switch, self.active_research_feature is not None)
            self.model.add_log("error", f"research toggle failed: {exc}")
            self.refresh_status(log_resolved=False)

    def switch_research_mode(self) -> None:
        self._update_research_controls()
        if not self.research_switch.isChecked() or self.backend.process is None:
            return
        try:
            self._disable_active_research_mode()
            self._enable_selected_research_mode()
            self.refresh_status(log_resolved=True)
        except Exception as exc:
            self.model.add_log("error", f"research mode switch failed: {exc}")
            self.refresh_status(log_resolved=False)

    def _enable_selected_research_mode(self) -> None:
        feature = self.research_mode.currentData() or RESEARCH_MODES[0].feature_name
        self.backend.enable_hook(feature)
        self.active_research_feature = feature
        self.model.add_log("ok", f"Enabled {feature}.")

    def _disable_active_research_mode(self) -> None:
        if self.active_research_feature:
            self.backend.disable_hook(self.active_research_feature)
            self.model.add_log("info", f"Disabled {self.active_research_feature}.")
            self.active_research_feature = None

    def read_resource(self, path_name: str) -> None:
        try:
            address, value = self.backend.read_resource(path_name)
            self.model.update_resource(path_name, address, value)
            self.value_inputs[path_name].setValue(value)
            self.model.add_log("ok", f"{path_name} = {value} at 0x{address:X}.")
        except Exception as exc:
            self.model.mark_resource_stale(path_name)
            self.model.add_log("error", f"{path_name} read failed: {exc}")
        self._sync_widgets()

    def write_resource(self, path_name: str) -> None:
        value = self.value_inputs[path_name].value()
        try:
            address = self.backend.write_resource(path_name, value)
            self.model.update_resource(path_name, address, value)
            self.model.add_log("ok", f"{path_name} = {value} at 0x{address:X}.")
        except Exception as exc:
            self.model.mark_resource_stale(path_name)
            self.model.add_log("error", f"{path_name} write failed: {exc}")
        self._sync_widgets()

    def write_research(self) -> None:
        try:
            slots = self.backend.read_hook_slots("research_read")
            address = slots["r14"]
            if address == 0:
                raise RuntimeError("research pointer has not been captured yet")
            self.backend.write_float(address, self.research_input.value())
            self.model.add_log("ok", f"Research = {self.research_input.value():.2f} at 0x{address:X}.")
        except Exception as exc:
            self.model.add_log("error", f"Research write failed: {exc}")
        self._sync_widgets()

    def clear_logs(self) -> None:
        self.model.clear_logs()
        self._sync_widgets()

    def log_message(self, text: str) -> None:
        self.model.add_log("info", text)
        self._sync_widgets()

    def _sync_widgets(self) -> None:
        connected = self.model.connection_state
        self._set_state(self.status_dot, connected.value)
        self._set_state(self.connection_badge, connected.value)
        self.status_text.setText(self.tr(connected.value))
        self.connection_badge.setText(self.tr(connected.value))
        self.pid_badge.setText(f"{self.tr('process')}: {self.model.process.pid or '-'}")
        self.module_badge.setText(f"{self.tr('module')}: {self.model.process.module}")
        self.base_badge.setText(f"{self.tr('moduleBase')}: {self.model.process.base}")
        self.attach_button.setText(self.tr("detach") if self.backend.process is not None else self.tr("attach"))

        self.metric_values["hooks"].setText(f"{self.model.active_hook_count}/{len(self.model.hooks)}")
        self.metric_values["resources"].setText(f"{self.model.ready_resource_count}/{len(self.model.resources)}")
        self.metric_values["research"].setText(self.tr("active") if self.model.research_instant_active else self.tr("inactive"))

        self._set_checkbox(self.resource_capture_switch, self.model.resource_capture_active)
        self.capture_progress_label.setText(self.model.resource_capture_progress)
        for hook_id, label in self.capture_detail_labels.items():
            hook = self.model.hooks.get(hook_id)
            state = self.tr("active") if hook and hook.active else self.tr("inactive")
            rva = hook.rva if hook else "0x00000000"
            label.setText(f"{self.tr(hook_id)}  {rva}  {state}")
            self._set_state(label, "active" if hook and hook.active else "inactive")

        for resource_id, resource in self.model.resources.items():
            if resource_id in self.resource_address_labels:
                self.resource_address_labels[resource_id].setText(resource.address)
                self.resource_status_labels[resource_id].setText(self.tr(resource.status.value))
                self._set_state(self.resource_status_labels[resource_id], resource.status.value)
                if self.value_inputs[resource_id].value() != resource.value:
                    self.value_inputs[resource_id].setValue(resource.value)

        active_research = self.active_research_feature is not None
        self._set_checkbox(self.research_switch, active_research)
        self._update_research_controls()

        self.log.setPlainText("\n".join(f"[{entry.time}] {entry.level.upper():5} {entry.message}" for entry in self.model.logs))
        self._sync_view_visibility()

    def _sync_view_visibility(self) -> None:
        for view, button in self.nav_buttons.items():
            button.setChecked(view == self.active_view)
        visible = {
            "metrics": self.active_view == "overview",
            "hooks": self.active_view in {"overview", "features"},
            "resources": self.active_view in {"overview", "features"},
            "research": self.active_view in {"overview", "features"},
            "expansions": self.active_view in {"overview", "features"},
            "logs": self.active_view in {"overview", "logs"},
        }
        for key, section in self.sections.items():
            section.setVisible(visible[key])

    def _update_research_controls(self) -> None:
        feature = self.research_mode.currentData() or "research_read"
        is_read_mode = feature == "research_read"
        raw_write_available = getattr(self.backend, "supports_raw_research_write", True)
        can_write = is_read_mode and self.research_switch.isChecked() and raw_write_available
        self.research_input.setEnabled(can_write)
        self.research_write_button.setEnabled(can_write)

    def _set_checkbox(self, checkbox: QtWidgets.QCheckBox, value: bool) -> None:
        checkbox.blockSignals(True)
        checkbox.setChecked(value)
        checkbox.blockSignals(False)

    def _set_state(self, widget: QtWidgets.QWidget, state: str) -> None:
        widget.setProperty("state", state)
        style = widget.style()
        style.unpolish(widget)
        style.polish(widget)

    def _apply_style(self) -> None:
        font = QtGui.QFont("Bahnschrift")
        if not font.exactMatch():
            font = QtGui.QFont("Segoe UI")
        self.setFont(font)
        self.setStyleSheet(STYLE_SHEET)

    def _force_dark_widget(self, widget: QtWidgets.QWidget) -> None:
        palette = widget.palette()
        dark = QtGui.QColor("#0d1015")
        roles = (QtGui.QPalette.ColorRole.Window, QtGui.QPalette.ColorRole.Base)
        for role in roles:
            palette.setColor(role, dark)
        widget.setPalette(palette)

    def closeEvent(self, event) -> None:
        self.backend.detach()
        event.accept()


def run_gui(backend_kind: str = "dll-ipc", pid: int | None = None) -> int:
    app = QtWidgets.QApplication.instance() or QtWidgets.QApplication(sys.argv)
    if backend_kind == "dll-ipc":
        backend = DllInjectionBackend()
    else:
        from .backend import ExternalTrainerBackend

        backend = ExternalTrainerBackend()
    window = TrainerWindow(backend=backend, target_pid=pid)
    window.show()
    if hasattr(app, "exec"):
        return app.exec()
    return app.exec_()
