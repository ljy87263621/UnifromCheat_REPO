from __future__ import annotations


try:
    from PyQt6 import QtCore, QtGui, QtWidgets

    Signal = QtCore.pyqtSignal
    QT_API = "PyQt6"
except ImportError:
    try:
        from PyQt5 import QtCore, QtGui, QtWidgets

        Signal = QtCore.pyqtSignal
        QT_API = "PyQt5"
    except ImportError:
        from PySide6 import QtCore, QtGui, QtWidgets

        Signal = QtCore.Signal
        QT_API = "PySide6"


__all__ = ["QT_API", "QtCore", "QtGui", "QtWidgets", "Signal"]
