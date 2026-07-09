from dino_trainer.qt_compat import QT_API, QtCore, QtWidgets


def test_qt_compat_loads_an_available_binding():
    assert QT_API in {"PyQt6", "PyQt5", "PySide6"}
    assert QtCore is not None
    assert QtWidgets is not None
