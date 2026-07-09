import importlib.util
import os
from pathlib import Path

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

from dino_trainer.qt_compat import QtWidgets


WORKSPACE_ROOT = Path(__file__).resolve().parents[5]
FRAMEWORK_SOURCE = WORKSPACE_ROOT / "通用项目" / "Trainer UI" / "Standalone GUI Framework" / "源码"


def test_common_standalone_gui_framework_exists_next_to_game_dirs():
    assert FRAMEWORK_SOURCE.exists()
    assert (WORKSPACE_ROOT / "Diplomacy Is Not An Option").exists()
    assert FRAMEWORK_SOURCE.parent.parent.parent == WORKSPACE_ROOT / "通用项目"


def test_blank_framework_window_is_game_agnostic():
    module_path = FRAMEWORK_SOURCE / "trainer_gui_framework" / "blank_trainer_gui.py"
    spec = importlib.util.spec_from_file_location("blank_trainer_gui", module_path)
    assert spec and spec.loader
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)

    app = QtWidgets.QApplication.instance() or QtWidgets.QApplication([])
    window = module.BlankTrainerWindow()
    window.show()
    app.processEvents()

    assert window.bound_game_id is None
    assert "Diplomacy" not in window.windowTitle()
    assert window.findChild(QtWidgets.QWidget, "featurePlaceholder") is not None
    window.close()
