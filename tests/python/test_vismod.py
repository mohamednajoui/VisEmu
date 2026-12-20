"""Tests de paquets .vismod amb Python normal i amb l'API embeguda de VisEmu."""
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
try:
    from build_mod import build
    from vismod import Registry
finally:
    sys.path.pop(0)


class PackageTests(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.installed = self.root / "profile" / "mods"
        self.controls = self.root / "profile" / "controles.txt"
        self.controls.parent.mkdir()
        self.api = Mock()
        self.frames = {}
        self.api.system.unregister_on_frame.side_effect = self.frames.pop
        self.registry = Registry(None, self.controls, self.api, self.subscribe)

    def subscribe(self, callback):
        self.frames[id(callback)] = callback
        return id(callback)

    def install_examples(self, *folders):
        packages = [build(ROOT / folder, self.root / "dist") for folder in folders]
        for path in packages:
            self.registry.install(path)
        mods = {mod["id"]: mod for mod in self.registry.catalog()["mods"]}
        return [{k: mods[p.stem][k] for k in ("id", "digest", "values")} for p in packages]

    def test_no_factory_modules_even_with_old_build_files(self):
        legacy = self.root / "bin" / "mods"
        for folder in ("mando", "ritmo", "aviso"):
            build(ROOT / "mods" / folder, legacy)
        registry = Registry(legacy, self.controls, self.api, self.subscribe)
        registry.session(True)
        for key in ("installed", "goals", "mods", "rules"):
            self.assertEqual(registry.catalog()[key], [])
        self.assertFalse(self.frames)
        for package in legacy.glob("*.vismod"):
            registry.install(package)
        self.assertTrue(registry.catalog()["goals"])
        for package in registry.catalog()["installed"]:
            registry.uninstall(package["id"], package["digest"])
        self.assertFalse(list(registry.folder.glob("*.vismod")))
        self.assertEqual(len(list(legacy.glob("*.vismod"))), 3)
        self.assertFalse(Registry(legacy, self.controls, self.api, self.subscribe).packages)

    def test_uninstall_filter_stops_only_dependent_rule(self):
        source, threshold, speed = self.install_examples("examples/senales/brillo", "examples/senales/umbral",
                                                         "mods/ritmo")
        self.api.video.get_frame_luminance.return_value = 25.5
        self.api.system.get_speed.return_value = 1.0
        self.registry.session(True)
        key = self.registry.save_rule("", "Luz", [dict(source, processor=threshold), speed])
        tick, = self.frames.values()
        tick()
        self.api.system.set_speed.assert_called_once_with(0.7)
        rule, = self.registry.catalog()["rules"]
        self.assertEqual(rule["readings"], ["Brillo de la imagen · 10"])
        self.registry.install(self.package("test.other", "def start(api, settings): return None"))
        digest = self.registry.packages["test.other"][2]
        self.registry.apply("test.other", digest, {}, True)
        with self.assertRaises(ValueError):
            self.registry.uninstall(threshold["id"], "wrong")
        self.assertIn(key, self.registry.running)
        self.registry.uninstall(threshold["id"], threshold["digest"])
        self.assertEqual(list(self.registry.running), ["test.other"])
        self.api.system.set_speed.assert_called_with(1.0)
        self.assertFalse(self.registry.state[key]["enabled"])
        tick()
        self.api.video.get_frame_luminance.assert_called_once()
        self.registry.install(self.root / "dist" / "ejemplo.umbral.vismod")
        self.registry.session(True)
        self.assertFalse(self.registry.catalog()["rules"][0]["enabled"])
        self.registry.uninstall("test.other", digest)
        self.assertNotIn("test.other", self.registry.state)

    def test_cartridge_counter_and_missing_filter(self):
        counter, threshold, action = self.install_examples("examples/senales/contador", "examples/senales/umbral",
                                                           "mods/aviso")
        with self.assertRaises(ValueError):
            self.registry.save_rule("", "Sin filtro", [counter, action])
        with self.assertRaises(ValueError):
            self.registry.save_rule("", "Filtro inválido", [dict(counter, processor=action), action])
        self.registry.session(True)
        self.registry.save_rule("", "Contador", [dict(counter, processor=threshold), action])
        tick, = self.frames.values()
        self.api.cartridge.get_cartridge_title.return_value = "OTRO"
        tick()
        self.api.memory.read_byte.assert_not_called()
        self.api.cartridge.get_cartridge_title.return_value = "DEMO"
        self.api.memory.read_byte.side_effect = [21, 20, 19, 40, 1]
        for _ in range(5):
            tick()
        self.api.memory.read_byte.assert_called_with(0xC100)
        self.assertEqual(self.api.ui.toast.call_count, 2)

    def rule_blocks(self):
        for folder in ("pulsacion", "ritmo", "aviso"):
            build(ROOT / "mods" / folder, self.installed)
        self.registry.scan()
        mods = {mod["id"]: mod for mod in self.registry.catalog()["mods"]}
        return [{k: mods[key][k] for k in ("id", "digest", "values")}
                for key in ("visemu.pulsacion", "visemu.ritmo", "visemu.aviso")]

    def test_rule_ownership_release_and_recovery(self):
        blocks = self.rule_blocks()
        self.api.system.get_speed.return_value = 1.0
        self.registry.session(True)
        key = self.registry.save_rule("", "Tiempo extra", blocks)
        tick, = self.frames.values()
        self.api.input.is_button_pressed.return_value = True
        tick()
        tick()
        self.api.ui.toast.assert_called_once()
        self.api.system.set_speed.assert_called_once_with(0.7)
        with self.assertRaisesRegex(ValueError, "efecto en uso"):
            self.registry.apply(blocks[1]["id"], blocks[1]["digest"], blocks[1]["values"], True)
        self.assertIn(key, self.registry.running)
        self.api.input.is_button_pressed.return_value = False
        tick()
        self.api.system.set_speed.assert_called_with(1.0)
        self.api.input.is_button_pressed.return_value = True
        tick()
        self.assertEqual(self.api.ui.toast.call_count, 2)
        self.registry.session(False)
        self.assertFalse(self.frames)
        restored = Registry(None, self.controls, self.api, self.subscribe)
        restored.session(True)
        self.assertIn(key, restored.running)
        restored.disable_rule(key)
        self.assertFalse(self.frames)
        tick()
        self.assertEqual(self.api.ui.toast.call_count, 2)
        restored.disable_rule(key, remove=True)
        self.assertFalse(restored.catalog()["rules"])

    def test_rule_validation_and_missing_block(self):
        blocks = self.rule_blocks()
        for invalid in (blocks[:1], blocks[::-1], blocks + blocks[1:]):
            with self.assertRaises(ValueError):
                self.registry.save_rule("", "Inválida", invalid)
        key = self.registry.save_rule("", "Aviso", blocks)
        self.registry.session(True)
        (self.installed / "visemu.aviso.vismod").unlink()
        self.registry.scan()
        self.assertFalse(self.frames)
        rule, = self.registry.catalog()["rules"]
        self.assertIn("Falta el módulo", rule["error"])
        self.assertFalse(rule["enabled"])
        self.registry.disable_rule(key, remove=True)

    def test_connections_match_preview_and_survive_restart(self):
        a, speed, notice = self.rule_blocks()
        b = dict(a, values={"button": "B"})
        actions = [dict(speed, inputs=[0, 1], match="any"),
                   dict(notice, inputs=[0, 1], match="all"),
                   dict(notice, inputs=[1], values={"message": "Solo B", "seconds": 2})]
        key = self.registry.save_rule("", "Conexiones", [a, b, *actions])
        registry = Registry(None, self.controls, self.api, self.subscribe)
        self.api.system.get_speed.return_value = 1.0
        registry.session(True)
        rule, _ = registry.running[key]
        held = set()
        self.api.input.is_button_pressed.side_effect = held.__contains__
        tick, = self.frames.values()
        for buttons, expected in [("A", [True, False, False]), ("AB", [True, True, True]),
                                  ("AB", [True, True, True]), ("B", [True, False, True]),
                                  ("", [False, False, False])]:
            held.clear()
            held.update(buttons)
            self.assertEqual(registry.preview(actions, [k in held for k in "AB"]), expected)
            tick()
            self.assertEqual([i in rule.active for i in range(3)], expected)
        self.assertEqual(self.api.input.is_button_pressed.call_count, 10)
        self.assertEqual(self.api.ui.toast.call_count, 2)
        self.api.ui.toast.assert_called_with("Solo B", "Aviso", duration=2.0)
        self.assertEqual(self.api.system.set_speed.call_count, 2)
        self.api.system.set_speed.assert_called_with(1.0)
        registry.session(False)
        self.assertFalse(self.frames)

    def test_reject_invalid_routes_before_running(self):
        a, speed, notice = self.rule_blocks()
        b = dict(a, values={"button": "B"})
        for invalid in [[], [0], [1, 1], [True, 0], [0, -1], [1, 2], "01", None]:
            with self.subTest(inputs=invalid), self.assertRaises(ValueError):
                self.registry.save_rule("", "Inválida", [a, b, dict(speed, inputs=invalid)])
        for blocks in ([a, b, notice], [a, dict(notice, inputs=[0], match="unknown")],
                       [a, dict(b, inputs=[0]), notice], [a, *([notice] * 17)],
                       [a, notice, b], [a, speed, speed]):
            with self.assertRaises(ValueError):
                self.registry.save_rule("", "Inválida", blocks)
        self.assertFalse(self.registry.state)
        self.assertFalse(self.frames)

    def test_rule_failure_releases_earlier_effects(self):
        blocks = self.rule_blocks()
        self.api.system.get_speed.return_value = 1.0
        self.api.input.is_button_pressed.return_value = True
        self.api.ui.toast.side_effect = ValueError("Falló el aviso")
        self.registry.session(True)
        key = self.registry.save_rule("", "Prueba", blocks)
        next(iter(self.frames.values()))()
        self.api.system.set_speed.assert_called_with(1.0)
        self.assertFalse(self.frames)
        self.assertEqual(self.registry.errors[key], "Falló el aviso")

    def package(self, key, source):
        folder = self.root / key
        folder.mkdir(exist_ok=True)
        meta = dict(id=key, name="Mi módulo", author="Test", version="1", api=1,
                    description="Ejemplo de prueba", fields=[])
        (folder / "manifest.json").write_text(json.dumps(meta), encoding="utf-8")
        (folder / "main.py").write_text(source, encoding="utf-8")
        return build(folder, self.root / "dist")

    def test_discovery_does_not_run_code_or_follow_updates(self):
        marker = self.root / "activation"
        source = f"from pathlib import Path\nPath({str(marker)!r}).touch()\ndef start(api, settings): return None\n"
        path = self.package("test.entry", source)
        self.registry.install(path)
        with self.assertRaises(ValueError):
            self.registry.install(path)
        mod, = self.registry.catalog()["mods"]
        self.assertFalse(marker.exists())
        self.registry.session(True)
        self.assertFalse(marker.exists())
        self.registry.apply(mod["id"], mod["digest"], {}, True)
        self.assertTrue(marker.exists())
        self.registry.session(False)
        marker.unlink()
        replacement = self.package("test.entry", source + "\n# v2\n")
        (self.registry.folder / replacement.name).write_bytes(replacement.read_bytes())
        with self.assertRaises(ValueError):
            self.registry.apply(mod["id"], mod["digest"], {}, True)
        restored = Registry(None, self.controls, self.api, self.subscribe)
        restored.session(True)
        self.assertFalse(marker.exists())
        self.assertFalse(restored.catalog()["mods"][0]["enabled"])

    def test_independent_lifetimes_and_late_frame(self):
        code = ("def start(api, settings):\n    global game\n    game = api\n"
                "def on_frame(): game.memory.write_byte(0xC100, 4)\n"
                "def stop(): game.system.log(__name__)\n")
        for key in ("test.first", "test.second"):
            self.registry.install(self.package(key, code))
        self.registry.session(True)
        for mod in self.registry.catalog()["mods"]:
            self.registry.apply(mod["id"], mod["digest"], {}, True)
        self.assertEqual(len(self.frames), 2)
        first, second = self.frames.values()
        self.registry.apply("test.first", self.registry.packages["test.first"][2], {}, False)
        first()
        self.api.memory.write_byte.assert_not_called()
        second()
        self.api.memory.write_byte.assert_called_once_with(0xC100, 4)
        self.registry.session(False)
        self.assertFalse(self.frames)
        self.registry.session(True)
        self.assertEqual(list(self.registry.running), ["test.second"])

    def test_bad_package_and_callback_failure(self):
        self.installed.mkdir()
        (self.installed / "broken.vismod").write_bytes(b"not a zip")
        self.registry.install(self.package("test.crash",
            "def start(api, settings): return None\ndef on_frame(): raise ValueError('error de prueba')"))
        catalog = self.registry.catalog()
        self.assertTrue(catalog["warnings"])
        self.registry.session(True)
        self.registry.apply("test.crash", catalog["mods"][0]["digest"], {}, True)
        next(iter(self.frames.values()))()
        self.assertFalse(self.frames)
        self.assertFalse(self.registry.catalog()["mods"][0]["enabled"])
        self.api.ui.toast_error.assert_called_once()

    def test_embedded_memory_and_speed(self):
        try:
            import visemu
        except ModuleNotFoundError:
            self.skipTest("Requiere el intérprete de VisEmu")
        for folder in ("contraste", "ritmo"):
            build(ROOT / "mods" / folder, self.installed)
        registry = Registry(None, self.controls, visemu, visemu.system.on_frame)
        previous = visemu.memory.read_byte(0xFF47)
        speed = visemu.system.get_speed()
        try:
            visemu.memory.write_byte(0xFF47, 0xE4)
            registry.session(True)
            for mod in registry.catalog()["mods"]:
                registry.apply(mod["id"], mod["digest"], mod["values"], True)
            self.assertEqual(visemu.memory.read_byte(0xFF47), 0xF0)
            self.assertAlmostEqual(visemu.system.get_speed(), 0.70)
            registry.apply("visemu.contraste", registry.packages["visemu.contraste"][2],
                           {"notify": False, "mode": "Invertidos"}, False)
            self.assertEqual(visemu.memory.read_byte(0xFF47), 0xE4)
            self.assertAlmostEqual(visemu.system.get_speed(), 0.70)
            registry.session(False)
            self.assertAlmostEqual(visemu.system.get_speed(), speed)
        finally:
            registry.session(False)
            visemu.system.set_speed(speed)
            visemu.memory.write_byte(0xFF47, previous)

    def test_embedded_video_and_audio_register(self):
        try:
            import visemu
        except ModuleNotFoundError:
            self.skipTest("Requiere el intérprete de VisEmu")
        light, channels, threshold, speed = self.install_examples(
            "examples/senales/brillo", "examples/senales/canales", "examples/senales/umbral", "mods/ritmo")
        self.registry.api = visemu
        self.registry.subscribe = visemu.system.on_frame
        previous = visemu.system.get_speed()
        threshold["values"]["limit"] = 100
        self.registry.session(True)
        try:
            key = self.registry.save_rule("", "Datos del juego", [dict(light, processor=threshold),
                dict(channels, processor=threshold), dict(speed, inputs=[0, 1], match="all")])
            self.registry.running[key][0].on_frame()
            self.assertAlmostEqual(visemu.system.get_speed(), 0.70)
            rule, = self.registry.catalog()["rules"]
            self.assertEqual(rule["readings"], [
                f"Brillo de la imagen · {round(visemu.video.get_frame_luminance() * 100 / 255)}",
                f"Canales de sonido activos · {(visemu.memory.read_byte(0xFF26) & 15).bit_count()}"])
        finally:
            self.registry.session(False)
            self.assertAlmostEqual(visemu.system.get_speed(), previous)


if __name__ == "__main__":
    unittest.main()
