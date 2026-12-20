"""Exercise the actual QML pages without a desktop, a ROM or user preferences."""
import json
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
os.environ.setdefault("QSG_RHI_BACKEND", "software")
ROOT = Path(__file__).resolve().parents[2]
FOLDER = ROOT / "src/frontend/workshop"
sys.path.insert(0, str(FOLDER))
sys.path.insert(0, str(ROOT / "tools"))
try:
    import build_mod
    import vismod
    import workshop
    from PyQt6.QtCore import Qt
    from PyQt6.QtQml import QQmlExpression
    from PyQt6.QtTest import QTest
except ModuleNotFoundError as error:
    if error.name != "PyQt6":
        raise
    raise unittest.SkipTest("El taller requiere PyQt6") from error
finally:
    sys.path.pop(0)
    sys.path.pop(0)


class WorkshopTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.app = workshop.QGuiApplication.instance() or workshop.QGuiApplication(["test"])
        cls.app.setQuitOnLastWindowClosed(False)

    def setUp(self):
        names = ["Derecha", "Izquierda", "Arriba", "Abajo", "A", "B", "Select", "Start"]
        rows = [dict(id=i, name=key, saved=i == 4, enabled=i == 4, latch=i == 4,
                     repeat=False, rate=8, dwell=0, other=-1, partners=[4, 5])
                for i, key in enumerate(names)]
        self.store = Mock(return_value=True)
        self.configure = Mock()
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        for manifest in (ROOT / "mods").glob("*/manifest.json"):
            build_mod.build(manifest.parent, root / "mods")
        self.registry = vismod.Registry(None, root / "controles.txt", Mock(), Mock())
        self.bridge = workshop.Workshop(self.store, self.configure, Mock(return_value=(False, False, 0, False)), self.registry)
        self.engine = workshop.QQmlApplicationEngine()
        self.addCleanup(workshop.sip.delete, self.engine)
        self.engine.setInitialProperties(dict(rows=rows, manage=False, edit=-1, playing=True,
                                              pad=False, bridge=self.bridge))
        self.engine.load(workshop.QUrl.fromLocalFile(str(FOLDER / "Workshop.qml")))
        self.window = self.engine.rootObjects()[0]

    def run_qml(self, expression):
        script = QQmlExpression(self.engine.contextForObject(self.window), self.window, expression)
        value, _ = script.evaluate()
        self.assertFalse(script.hasError(), script.error().toString())
        self.app.processEvents()
        return value

    def tab_to(self, name):
        for _ in range(32):
            if self.run_qml("activeFocusItem?.Accessible.name") == name:
                return
            QTest.keyClick(self.window, Qt.Key.Key_Tab)
        self.fail(f"No se pudo alcanzar «{name}» por teclado")

    def test_goals_replace_and_undo(self):
        for size in ((1080, 780), (480, 520)):
            self.window.resize(*size)
            for goal, settings in enumerate(((True, False, 0, -1), (False, True, 0, -1),
                                              (False, False, 0.6, -1), (False, False, 0, 5))):
                with self.subTest(size=size, goal=goal):
                    self.store.reset_mock()
                    self.run_qml(f"choose(catalog.goals[{goal}]); selectKey(lookup(4))")
                    if goal == 3:
                        self.assertEqual(self.window.property("page"), "pair")
                        self.run_qml("selectKey(lookup(5))")
                    self.assertEqual(self.window.property("page"), "test")
                    latch, repeat, dwell, other = settings
                    self.configure.assert_called_with(4, latch, repeat, 6, dwell, other)
                    self.run_qml("saveDraft()")
                    self.store.assert_not_called()
                    self.run_qml("saveDraft()")
                    self.assertEqual(self.window.property("page"), "list")
                    self.store.assert_called_with(4, latch, repeat, 6, dwell, other, True, dwell > 0)
                    self.run_qml("commit(previous.row, 'Deshacer', true)")
                    self.store.assert_called_with(4, True, False, 8, 0, -1, True, False)

    def test_mod_fields(self):
        self.run_qml("choose(catalog.mods.find(m => m.id === 'visemu.contraste'))")
        self.assertEqual(self.window.property("page"), "module")
        self.run_qml("setValue('notify', false); setValue('mode','Invertidos'); applyModule(selectedMod,settings,true)")
        self.assertEqual(self.window.property("page"), "list")
        self.assertEqual(self.registry.state["visemu.contraste"]["values"], {"notify": False, "mode": "Invertidos"})
        self.run_qml("choose(catalog.mods.find(m => m.id === 'visemu.ritmo')); setValue('speed',55); applyModule(selectedMod,settings,true)")
        self.assertEqual(self.registry.state["visemu.ritmo"]["values"], {"speed": 55})
        self.assertFalse(self.registry.running)

    def test_build_and_install_external_module(self):
        folder = workshop.QUrl.fromLocalFile(str(ROOT / "examples/descansos"))
        output = self.registry.path.parent / "exports"
        output.mkdir()
        target = workshop.QUrl.fromLocalFile(str(output / "demo.vismod"))
        self.assertEqual(self.bridge.compileMod(folder, target), "")
        self.assertEqual(self.bridge.install(target), "")
        self.run_qml("catalog = bridge.catalog(); choose(catalog.mods.find(m => m.id === 'ejemplo.descansos'))")
        self.assertEqual(self.window.property("page"), "module")
        self.assertNotIn("ejemplo.descansos", self.registry.state)
        self.registry.session(True)
        self.run_qml("setValue('minutes', 1); setValue('pause', true); applyModule(selectedMod, settings, true)")
        module, _ = self.registry.running["ejemplo.descansos"]
        module.monotonic = lambda: module.last_frame + 0.25
        tick = self.registry.subscribe.call_args.args[0]
        for _ in range(239):
            tick()
        self.registry.api.system.pause.assert_not_called()
        tick()
        self.registry.api.system.pause.assert_called_once()
        self.registry.api.ui.toast.assert_called_once()

    def test_cancel_and_failed_save(self):
        self.run_qml("start(lookup(4)); change({repeat:true}); back()")
        self.store.assert_not_called()
        self.assertEqual(self.window.property("page"), "list")
        self.store.return_value = False
        self.run_qml("start(lookup(4)); change({repeat:true}); saveDraft()")
        self.assertEqual(self.window.property("page"), "test")
        self.assertIn("No se pudo guardar", self.window.property("feedback"))
        self.run_qml("start(lookup(4))")
        self.configure.assert_called_with(4, True, False, 8, 0, -1)

    def test_combine_edit_and_disable(self):
        self.window.resize(480, 520)
        self.run_qml("beginRule(null); pickBlock(0); choose(goals.find(m => m.id === 'visemu.pulsacion'))")
        self.run_qml("setValue('button','B'); acceptBlock()")
        self.assertEqual(self.window.property("page"), "pick")
        self.run_qml("choose(goals.find(m => m.id === 'visemu.aviso')); setValue('message','Saltando'); acceptBlock()")
        self.assertEqual(self.window.property("page"), "rule")
        self.run_qml("pickBlock(2); choose(goals.find(m => m.id === 'visemu.ritmo')); acceptBlock()")
        self.run_qml("saveRule()")
        self.assertEqual(self.window.property("page"), "list")
        rule, = self.registry.catalog()["rules"]
        self.assertTrue(rule["enabled"])
        self.assertEqual(rule["blocks"][0]["values"]["button"], "B")
        self.assertEqual(rule["blocks"][1]["values"]["message"], "Saltando")
        self.window.resize(1080, 780)
        self.run_qml("beginRule(catalog.rules[0]); editBlock(2); setValue('speed',55); acceptBlock(); saveRule()")
        self.assertEqual(self.registry.catalog()["rules"][0]["blocks"][2]["values"]["speed"], 55)
        self.run_qml("bridge.disableRule(catalog.rules[0].id,false)")
        self.assertFalse(self.registry.catalog()["rules"][0]["enabled"])

    def test_graph_keyboard_preview_undo_and_save(self):
        self.window.resize(1080, 780)
        self.run_qml("beginRule(null); pickBlock(0); choose(goals[0]); acceptBlock()")
        self.run_qml("choose(goals.find(m => m.id === 'visemu.ritmo')); acceptBlock()")
        self.run_qml("pickBlock(-1); choose(goals[0]); setValue('button','B'); acceptBlock()")
        self.run_qml("saveRule()")
        self.assertFalse(self.registry.state)
        self.tab_to("Cambiar conexiones de Reducir la velocidad al 70 %. Pulso A")
        QTest.keyClick(self.window, Qt.Key.Key_Return)
        self.assertTrue(self.run_qml("recipe.wiring"))
        self.tab_to("Pulso B")
        QTest.keyClick(self.window, Qt.Key.Key_Space)
        self.tab_to("Todas a la vez")
        QTest.keyClick(self.window, Qt.Key.Key_Return)
        self.tab_to("Conectar")
        QTest.keyClick(self.window, Qt.Key.Key_Return)
        self.assertEqual(self.run_qml("recipe.targets[0].match"), "all")
        self.tab_to("Probar")
        QTest.keyClick(self.window, Qt.Key.Key_Return)
        self.tab_to("Pulso A")
        QTest.keyClick(self.window, Qt.Key.Key_Space)
        self.assertEqual(self.run_qml("body.item.summary"), "Ninguna acción activa")
        self.window.resize(480, 520)
        self.tab_to("Pulso B")
        QTest.keyClick(self.window, Qt.Key.Key_Space)
        self.assertEqual(self.run_qml("body.item.summary"), "Reducir la velocidad al 70 %")
        self.registry.api.system.set_speed.assert_not_called()
        self.run_qml("back(); recipe.remove(0)")
        self.assertEqual(self.run_qml("recipe.targets[0].inputs.join()"), "0")
        self.run_qml("recipe.undo(); saveRule()")
        rule, = self.registry.catalog()["rules"]
        self.assertEqual(rule["blocks"][2]["inputs"], [0, 1])
        self.run_qml("beginRule(catalog.rules[0]); recipe.connectAction(0); recipe.toggleSource(1); back()")
        self.assertEqual(self.run_qml("recipe.targets[0].inputs.join()"), "0,1")

    def test_legacy_rule_and_new_action_in_both_views(self):
        mods = {m["id"]: m for m in self.registry.catalog()["mods"]}
        legacy = [{k: mods[key][k] for k in ("id", "digest", "values")}
                  for key in ("visemu.pulsacion", "visemu.aviso")]
        self.registry.save_rule("", "Original", legacy)
        self.run_qml("catalog = bridge.catalog(); beginRule(catalog.rules[0])")
        self.assertEqual(self.run_qml("recipe.targets[0].inputs.join()"), "0")
        self.run_qml("recipe.listMode = true; pickBlock(-1); choose(goals[0]); setValue('button','B'); acceptBlock()")
        self.run_qml("pickBlock(3); choose(goals.find(m => m.id === 'visemu.aviso')); setValue('message','B'); acceptBlock()")
        self.assertTrue(self.run_qml("recipe.wiring"))
        self.run_qml("recipe.toggleSource(1); recipe.applyLinks(); recipe.listMode = false; recipe.moveUp(3)")
        self.run_qml("editBlock(2); setValue('seconds', 5); acceptBlock(); saveRule()")
        rule, = self.registry.catalog()["rules"]
        self.assertEqual(rule["blocks"][2]["inputs"], [1])
        self.assertEqual(rule["blocks"][2]["values"], {"seconds": 5, "message": "B"})
        self.assertEqual(rule["blocks"][3]["inputs"], [0])

    def test_external_condition_discard_and_run(self):
        project = self.registry.path.parent / "project"
        project.mkdir()
        meta = dict(id="test.signal", name="Señal externa", author="Test", version="1", api=1,
                    kind="condition", description="Prueba de memoria", fields=[])
        (project / "manifest.json").write_text(json.dumps(meta), encoding="utf-8")
        (project / "main.py").write_text(
            "def check(api, settings): return api.memory.read_byte(0xC100) == 1", encoding="utf-8")
        package = build_mod.build(project, project)
        self.assertEqual(self.bridge.install(workshop.QUrl.fromLocalFile(str(package))), "")
        self.run_qml("catalog = bridge.catalog(); beginRule(null); pickBlock(0)")
        self.run_qml("choose(goals.find(m => m.id === 'test.signal')); acceptBlock()")
        self.run_qml("choose(goals.find(m => m.id === 'visemu.aviso')); acceptBlock(); back()")
        self.assertTrue(self.run_qml("discard.visible"))
        self.run_qml("discard.reject(); recipe.simulate(); recipe.toggleSource(0)")
        self.registry.api.memory.read_byte.assert_not_called()
        self.registry.api.ui.toast.assert_not_called()
        self.registry.session(True)
        self.run_qml("back(); saveRule()")
        self.registry.api.memory.read_byte.return_value = 1
        tick = self.registry.subscribe.call_args.args[0]
        tick()
        self.registry.api.ui.toast.assert_called_once()

    def test_empty_workshop_install_signal_edit_filter_and_uninstall(self):
        self.window.resize(480, 520)
        self.run_qml("go('packages')")
        for package in self.registry.catalog()["installed"]:
            self.run_qml(f"removing = catalog.installed.find(m => m.id === '{package['id']}'); go('removePackage')")
            self.run_qml("uninstallPackage()")
        self.assertEqual(self.window.property("page"), "goals")
        self.assertEqual(self.run_qml("goals.length + recipe.actions.length + recipe.conditions.length"), 0)
        self.assertEqual(self.run_qml("body.item.first.text"), "Instalar módulo")
        folder = self.registry.path.parent / "exports"
        paths = [build_mod.build(ROOT / source, folder).as_uri() for source in
                 ("examples/senales/brillo", "examples/senales/umbral", "mods/aviso")]
        self.run_qml(f"installPackages({json.dumps(paths)})")
        self.assertEqual(self.run_qml("catalog.installed.length"), 3)
        self.run_qml("beginRule(null); pickBlock(0); choose(goals[0]); acceptBlock()")
        self.assertEqual(self.run_qml("goals.map(m => m.kind).join()"), "processor")
        self.run_qml("choose(goals[0]); acceptBlock()")
        self.assertEqual(self.run_qml("goals.map(m => m.kind).join()"), "action")
        self.run_qml("choose(goals[0]); setValue('message','Oscuro'); acceptBlock()")
        self.run_qml("editFilter(0); setValue('limit',15); acceptBlock(); recipe.name = 'Luz'; saveRule()")
        rule, = self.registry.catalog()["rules"]
        self.assertEqual(rule["blocks"][0]["processor"]["values"]["limit"], 15)
        self.assertEqual(self.run_qml("recipe.authors"), "VisEmu")
        self.run_qml("go('packages'); removing = catalog.installed.find(m => m.kind === 'processor'); go('removePackage')")
        self.assertEqual(self.run_qml("removing.affected.join()"), "Luz")
        self.run_qml("back()")
        self.assertEqual(self.run_qml("catalog.installed.length"), 3)
        self.run_qml("go('removePackage'); uninstallPackage()")
        self.assertFalse(self.registry.catalog()["rules"][0]["enabled"])
        self.assertEqual(self.run_qml("catalog.installed.length"), 2)


if __name__ == "__main__":
    unittest.main()
