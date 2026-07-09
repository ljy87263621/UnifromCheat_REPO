import os

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

from dino_trainer.qt_compat import QtWidgets
from dino_trainer.standalone import gui


class _Resolved:
    rva = 0x26B149
    match_count = 1
    ambiguous = False
    selection_method = "test"


class FakeBackend:
    def __init__(self):
        self.process = None
        self.active_hooks = {}
        self.float_writes = []

    def attach(self):
        self.process = object()

    def detach(self):
        self.process = None
        self.active_hooks.clear()

    def status(self):
        return {
            "pid": 4321 if self.process else None,
            "module": r"C:\Game\lib_burst_generated.dll" if self.process else None,
            "module_base": 0x7FF800000000 if self.process else None,
            "active": sorted(self.active_hooks),
            "resolved": {"init": _Resolved()} if self.process else {},
        }

    def enable_hook(self, name):
        self.active_hooks[name] = True

    def disable_hook(self, name):
        self.active_hooks.pop(name, None)

    def read_resource(self, name):
        return 0x100000 + len(name), 321

    def write_resource(self, name, value):
        return 0x200000 + int(value)

    def read_hook_slots(self, name):
        return {"r14": 0x300000}

    def write_float(self, address, value):
        self.float_writes.append((address, value))


def _app():
    return QtWidgets.QApplication.instance() or QtWidgets.QApplication([])


def test_window_builds_dark_dashboard_layout(monkeypatch):
    monkeypatch.setattr(gui, "ExternalTrainerBackend", FakeBackend)
    app = _app()

    window = gui.TrainerWindow()
    window.show()
    app.processEvents()

    assert window.minimumWidth() == gui.LAYOUT_SPEC["desktop_min_width"]
    assert window.findChild(QtWidgets.QWidget, "workContent") is not None
    assert window.findChild(QtWidgets.QWidget, "workViewport") is not None
    assert window.sections["metrics"].isVisible()
    assert window.sections["resources"].isVisible()
    assert "resources" not in window.nav_buttons
    assert "research" not in window.nav_buttons
    assert "expansions" in window.sections
    assert window.section_caption_labels["hooks"][0].text() == ""

    window.set_active_view("features")
    assert window.sections["hooks"].isVisible()
    assert window.sections["resources"].isVisible()
    assert window.sections["research"].isVisible()
    assert window.sections["expansions"].isVisible()
    assert window.expansion_status_labels["instant_build"].text() == "experimental"
    assert not window.sections["metrics"].isVisible()

    window.close()


def test_window_operations_sync_model_with_backend(monkeypatch):
    monkeypatch.setattr(gui, "ExternalTrainerBackend", FakeBackend)
    app = _app()
    window = gui.TrainerWindow()
    window.show()
    app.processEvents()

    window.attach_and_resolve()
    assert window.model.process.pid == 4321

    window.toggle_resource_captures(True)
    assert window.model.resource_capture_active is True
    assert set(window.backend.active_hooks) == {"init", "wood", "stone", "iron"}

    window.read_resource("food")
    assert window.model.resources["food"].value == 321
    assert window.model.resources["food"].address == "0x100004"

    window.value_inputs["wood"].setValue(77)
    window.write_resource("wood")
    assert window.model.resources["wood"].address == "0x20004D"

    window.research_mode.setCurrentIndex(window.research_mode.findData("research_read"))
    window.toggle_research(True)
    window.write_research()
    assert window.backend.float_writes == [(0x300000, 1.0)]

    window.toggle_attach()
    assert window.model.process.pid is None
    window.close()
