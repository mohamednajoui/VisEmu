"""Taller Qt Quick obert des de l'intèrpret de Python embegut de VisEmu."""
import os
import sys
from pathlib import Path
from time import monotonic

if sys.platform == "win32":
    # les extensions amb ABI estable busquen python3.dll al costat de l'intèrpret
    _runtime = os.add_dll_directory(sys.base_prefix)

from PyQt6 import sip
from PyQt6.QtCore import QObject, QUrl, pyqtProperty, pyqtSlot
from PyQt6.QtGui import QGuiApplication, QFontDatabase, QIcon
from PyQt6.QtQml import QQmlApplicationEngine

_folder = Path(__file__).resolve().parent
_brand = _folder if (_folder / "logo-dark.svg").is_file() else _folder.parents[2] / "resources"
_app = None


def parameters(row):
    return (row["id"], row["latch"], row["repeat"], row["rate"],
            round(row["dwell"], 2), row["other"])


class Workshop(QObject):
    def __init__(self, store, configure, sample, registry):
        super().__init__()
        self._store = store
        self._configure = configure
        self._sample = sample
        self._registry = registry
        self._last = monotonic()
        self.destination = "cancel"

    @pyqtProperty(QUrl, constant=True)
    def logo(self):
        return QUrl.fromLocalFile(str(_brand / "logo-dark.svg"))

    @pyqtSlot("QVariantMap", bool, result=bool)
    def save(self, row, show_pad):
        return self._store(*parameters(row), row["enabled"], show_pad)

    @pyqtSlot("QVariantMap")
    def reset(self, row):
        self._configure(*parameters(row))
        self._last = monotonic()

    @pyqtSlot(int, bool, bool, result="QVariantList")
    def sample(self, button, pressed, hovering):
        now = monotonic()
        elapsed = min(now - self._last, 0.1)
        self._last = now
        return list(self._sample(button, pressed, hovering, elapsed))

    @pyqtSlot(str)
    def finish(self, destination):
        self.destination = destination
        _app.quit()

    @pyqtSlot(result="QVariantMap")
    def catalog(self):
        return self._registry.catalog()

    @pyqtSlot(QUrl, result=str)
    def install(self, url):
        try:
            self._registry.install(url.toLocalFile())
        except Exception as exc:
            return str(exc)
        return ""

    @pyqtSlot(str, str, result=str)
    def uninstall(self, key, digest):
        try:
            self._registry.uninstall(key, digest)
        except (Exception, SystemExit) as exc:
            return str(exc) or type(exc).__name__
        return ""

    @pyqtSlot(QUrl, QUrl, result=str)
    def compileMod(self, folder, output):
        try:
            self._registry.export(folder.toLocalFile(), output.toLocalFile())
        except Exception as exc:
            return str(exc)
        return ""

    @pyqtSlot(str, str, "QVariantMap", bool, result=str)
    def applyMod(self, key, digest, values, enabled):
        try:
            self._registry.apply(key, digest, values, enabled)
        except (Exception, SystemExit) as exc:
            return str(exc) or type(exc).__name__
        return ""

    @pyqtSlot(str, str, "QVariantList", result=str)
    def saveRule(self, key, name, blocks):
        try:
            self._registry.save_rule(key, name, blocks)
        except (Exception, SystemExit) as exc:
            return str(exc) or type(exc).__name__
        return ""

    @pyqtSlot("QVariantList", "QVariantList", result="QVariantMap")
    def previewRule(self, actions, signals):
        try:
            return {"results": self._registry.preview(actions, signals)}
        except ValueError as exc:
            return {"error": str(exc)}

    @pyqtSlot(str, bool, result=str)
    def disableRule(self, key, remove):
        try:
            self._registry.disable_rule(key, remove)
        except (Exception, SystemExit) as exc:
            return str(exc) or type(exc).__name__
        return ""


def open_workshop(rows, manage, edit, playing, pad, store, configure, sample, registry):
    global _app
    if _app is None:
        _app = QGuiApplication.instance() or QGuiApplication(["VisEmu"])
        _app.setWindowIcon(QIcon(str(_brand / "visemu.ico")))
        QFontDatabase.addApplicationFont(str(_folder.parent / "fa-solid-900.ttf"))
        for name in ("Ubuntu-R.ttf", "Ubuntu-M.ttf", "Ubuntu-B.ttf"):
            path = _folder.parent / "fonts" / name
            if not path.exists():
                path = _folder.parents[2] / "assets" / "fonts" / name
            if path.exists():
                QFontDatabase.addApplicationFont(str(path))
    registry.scan()
    bridge = Workshop(store, configure, sample, registry)
    engine = QQmlApplicationEngine()
    engine.setInitialProperties({
        "bridge": bridge, "rows": rows, "manage": manage, "edit": edit,
        "playing": playing, "pad": pad,
    })
    try:
        engine.load(QUrl.fromLocalFile(str(_folder / "Workshop.qml")))
        if not engine.rootObjects():
            raise RuntimeError("No se pudo cargar Workshop.qml")
        _app.exec()
        return bridge.destination
    finally:
        sip.delete(engine)
