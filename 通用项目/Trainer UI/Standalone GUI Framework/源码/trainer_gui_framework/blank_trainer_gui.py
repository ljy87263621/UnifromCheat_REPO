from __future__ import annotations

import sys


try:
    from PyQt6 import QtCore, QtGui, QtWidgets

    QT_API = "PyQt6"
except ImportError:
    try:
        from PyQt5 import QtCore, QtGui, QtWidgets

        QT_API = "PyQt5"
    except ImportError:
        from PySide6 import QtCore, QtGui, QtWidgets

        QT_API = "PySide6"


def _alignment(name: str):
    flags = getattr(QtCore.Qt, "AlignmentFlag", QtCore.Qt)
    return getattr(flags, name)


def _cursor(name: str):
    values = getattr(QtCore.Qt, "CursorShape", QtCore.Qt)
    return getattr(values, name)


class BlankTrainerWindow(QtWidgets.QMainWindow):
    """Game-agnostic empty standalone trainer shell."""

    bound_game_id: str | None = None

    def __init__(self):
        super().__init__()
        self.resize(1120, 700)
        self.setMinimumSize(960, 620)
        self.setWindowTitle(f"Standalone Trainer GUI Framework - {QT_API}")
        self._build_ui()
        self._apply_style()

    def _build_ui(self) -> None:
        root = QtWidgets.QWidget()
        root.setObjectName("shell")
        layout = QtWidgets.QHBoxLayout(root)
        layout.setContentsMargins(0, 0, 0, 0)
        layout.setSpacing(0)
        layout.addWidget(self._build_sidebar())
        layout.addWidget(self._build_workspace(), 1)
        self.setCentralWidget(root)

    def _build_sidebar(self) -> QtWidgets.QWidget:
        sidebar = QtWidgets.QFrame()
        sidebar.setObjectName("sidebar")
        sidebar.setFixedWidth(236)
        layout = QtWidgets.QVBoxLayout(sidebar)
        layout.setContentsMargins(18, 20, 18, 18)
        layout.setSpacing(16)

        mark = QtWidgets.QLabel("T")
        mark.setObjectName("brandMark")
        mark.setAlignment(_alignment("AlignCenter"))
        mark.setFixedSize(42, 42)
        title = QtWidgets.QLabel("Trainer GUI")
        title.setObjectName("brandTitle")
        subtitle = QtWidgets.QLabel("Unbound framework")
        subtitle.setObjectName("mutedLabel")
        brand_text = QtWidgets.QVBoxLayout()
        brand_text.setSpacing(2)
        brand_text.addWidget(title)
        brand_text.addWidget(subtitle)
        brand = QtWidgets.QHBoxLayout()
        brand.setSpacing(12)
        brand.addWidget(mark)
        brand.addLayout(brand_text, 1)
        layout.addLayout(brand)

        for label in ("Overview", "Features", "Logs"):
            button = QtWidgets.QPushButton(label)
            button.setObjectName("navButton")
            button.setCursor(_cursor("PointingHandCursor"))
            layout.addWidget(button)
        layout.addStretch(1)
        return sidebar

    def _build_workspace(self) -> QtWidgets.QWidget:
        workspace = QtWidgets.QFrame()
        workspace.setObjectName("workspace")
        layout = QtWidgets.QVBoxLayout(workspace)
        layout.setContentsMargins(20, 18, 20, 18)
        layout.setSpacing(12)

        status = QtWidgets.QFrame()
        status.setObjectName("notice")
        status_layout = QtWidgets.QHBoxLayout(status)
        status_layout.setContentsMargins(12, 9, 12, 9)
        badge = QtWidgets.QLabel("UNBOUND")
        badge.setObjectName("adapterLabel")
        text = QtWidgets.QLabel("No game process, hooks, or memory backend is bound in this framework shell.")
        text.setObjectName("mutedLabel")
        status_layout.addWidget(badge)
        status_layout.addWidget(text, 1)
        layout.addWidget(status)

        grid = QtWidgets.QGridLayout()
        grid.setSpacing(12)
        feature = self._panel("featurePlaceholder", "Feature Modules", "Add game-specific toggles, sliders, and commands here.")
        resources = self._panel("resourcePlaceholder", "Value Modules", "Add resource rows or typed value editors here.")
        log = self._panel("logPlaceholder", "Logs", "Framework log output placeholder.")
        grid.addWidget(feature, 0, 0)
        grid.addWidget(resources, 0, 1)
        grid.addWidget(log, 1, 0, 1, 2)
        grid.setColumnStretch(0, 1)
        grid.setColumnStretch(1, 1)
        layout.addLayout(grid, 1)
        return workspace

    def _panel(self, object_name: str, title: str, body: str) -> QtWidgets.QWidget:
        panel = QtWidgets.QFrame()
        panel.setObjectName(object_name)
        layout = QtWidgets.QVBoxLayout(panel)
        layout.setContentsMargins(16, 14, 16, 14)
        layout.setSpacing(8)
        title_label = QtWidgets.QLabel(title)
        title_label.setObjectName("panelTitle")
        body_label = QtWidgets.QLabel(body)
        body_label.setObjectName("mutedLabel")
        body_label.setWordWrap(True)
        layout.addWidget(title_label)
        layout.addWidget(body_label)
        layout.addStretch(1)
        return panel

    def _apply_style(self) -> None:
        font = QtGui.QFont("Bahnschrift")
        if not font.exactMatch():
            font = QtGui.QFont("Segoe UI")
        self.setFont(font)
        self.setStyleSheet(
            """
            #shell, QMainWindow, QWidget {
                background-color: #0d1015;
                color: #eff3f6;
            }
            #sidebar, #notice, #featurePlaceholder, #resourcePlaceholder, #logPlaceholder {
                background-color: #171c23;
                border: 1px solid #303944;
                border-radius: 4px;
            }
            #sidebar {
                border-left: 0;
                border-top: 0;
                border-bottom: 0;
            }
            #workspace {
                background-color: #0d1015;
            }
            #brandMark {
                background-color: #d6ff5f;
                color: #111317;
                border-radius: 4px;
                font-size: 22px;
                font-weight: 900;
            }
            #brandTitle, #panelTitle {
                color: #eff3f6;
                font-weight: 800;
            }
            #mutedLabel {
                color: #9aa6b2;
            }
            #adapterLabel {
                color: #d6ff5f;
                font-weight: 900;
            }
            #navButton {
                min-height: 38px;
                color: #dce5eb;
                background-color: #20262f;
                border: 1px solid #303944;
                border-radius: 4px;
                text-align: left;
                padding: 0 12px;
            }
            #navButton:hover {
                border-color: #d6ff5f;
            }
            """
        )


def run() -> int:
    app = QtWidgets.QApplication.instance() or QtWidgets.QApplication(sys.argv)
    window = BlankTrainerWindow()
    window.show()
    if hasattr(app, "exec"):
        return app.exec()
    return app.exec_()


if __name__ == "__main__":
    raise SystemExit(run())
