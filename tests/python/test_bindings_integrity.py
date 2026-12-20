"""
Test suite de integridad estática y arquitectónica para los bindings de VisEmu.
Verifica las reglas del proyecto (AGENTS.md, visemu_refactor_plan.md):
- Ningún archivo de bindings excede 500 líneas de código.
- Cero inclusión de ImGui en la capa de bindings (desacoplamiento total de UI).
- Cero nombres de función duplicados dentro de cada submódulo.
- Todos los 14 submódulos existen y están registrados en visemu_module.cpp.
"""
import re
import unittest
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
BINDINGS_DIR = ROOT / "src" / "core" / "plugins" / "bindings"

EXPECTED_SUBMODULES = {
    "system", "cpu", "memory", "video", "audio", "ppu",
    "cartridge", "input", "timer", "cheats", "drawing",
    "settings", "ui", "debug"
}

class TestBindingsIntegrity(unittest.TestCase):

    def setUp(self):
        self.assertTrue(BINDINGS_DIR.exists(), f"Directorio no encontrado: {BINDINGS_DIR}")
        self.binding_files = list(BINDINGS_DIR.glob("bind_*.cpp"))
        self.module_file = BINDINGS_DIR / "visemu_module.cpp"
        self.assertTrue(self.module_file.exists(), "Falta visemu_module.cpp")

    def test_all_binding_files_under_500_lines(self):
        """Todos los archivos de bindings deben tener estrictamente menos de 500 líneas."""
        for p in self.binding_files + [self.module_file]:
            lines = p.read_text(encoding="utf-8").splitlines()
            self.assertLess(
                len(lines),
                500,
                f"El archivo {p.name} tiene {len(lines)} líneas, excediendo el límite de 500 líneas."
            )

    def test_no_imgui_includes_in_bindings(self):
        """Los bindings no deben depender ni incluir ImGui directamente (desacoplamiento total)."""
        for p in self.binding_files + [self.module_file]:
            content = p.read_text(encoding="utf-8")
            self.assertNotIn("imgui.h", content.lower(), f"{p.name} incluye imgui.h directamente!")
            self.assertNotIn("<imgui.h>", content, f"{p.name} incluye <imgui.h>!")

    def test_zero_duplicated_function_names(self):
        """No debe existir ningún nombre de función registrado dos veces dentro del mismo submódulo."""
        def_pattern = re.compile(r'\bm\.def\(\s*"([A-Za-z_0-9]+)"')
        duplicates_found = {}

        for p in self.binding_files:
            submod = p.stem.replace("bind_", "")
            lines = p.read_text(encoding="utf-8").splitlines()
            defs = defaultdict(list)
            for lineno, line in enumerate(lines, 1):
                match = def_pattern.search(line)
                if match:
                    defs[match.group(1)].append(lineno)

            file_dups = {name: lnos for name, lnos in defs.items() if len(lnos) > 1}
            if file_dups:
                duplicates_found[submod] = file_dups

        self.assertEqual(
            duplicates_found,
            {},
            f"Se encontraron funciones duplicadas dentro de submódulos: {duplicates_found}"
        )

    def test_all_expected_submodules_present(self):
        """Verificar que los 14 submódulos esperados tienen su archivo bind_*.cpp."""
        existing_submods = {p.stem.replace("bind_", "") for p in self.binding_files}
        missing = EXPECTED_SUBMODULES - existing_submods
        self.assertEqual(missing, set(), f"Faltan archivos de submódulo para: {missing}")

    def test_visemu_module_registers_all_submodules(self):
        """visemu_module.cpp debe registrar todos los submódulos."""
        content = self.module_file.read_text(encoding="utf-8")
        for submod in EXPECTED_SUBMODULES:
            pattern = re.compile(rf'def_submodule\(\s*"{re.escape(submod)}"')
            self.assertTrue(
                pattern.search(content),
                f"visemu_module.cpp no registra el submódulo '{submod}'"
            )

    def test_all_call_sites_match_bindings(self):
        """Todas las llamadas visemu.<submod>.<func> en src/, plugins/ y tests/ deben existir en bind_<submod>.cpp."""
        def_pattern = re.compile(r'\bm\.def\(\s*"([A-Za-z_0-9]+)"')
        valid_funcs = defaultdict(set)
        for p in self.binding_files:
            submod = p.stem.replace("bind_", "")
            for match in def_pattern.finditer(p.read_text(encoding="utf-8")):
                valid_funcs[submod].add(match.group(1))

        call_pattern = re.compile(r'\bvisemu\.([a-z_]+)\.([a-z_][a-z0-9_]*)\b')
        invalid_calls = []

        search_paths = (
            list((ROOT / "src" / "core" / "nodes").glob("*.cpp")) +
            list((ROOT / "src" / "frontend").glob("*.cpp")) +
            list((ROOT / "plugins").glob("*.py")) +
            list((ROOT / "tests").rglob("*.py")) +
            list((ROOT / "tests").rglob("*.cpp"))
        )
        for p in search_paths:
            for lineno, line in enumerate(p.read_text(encoding="utf-8", errors="ignore").splitlines(), 1):
                for match in call_pattern.finditer(re.sub(r'[\w.-]+\.vismod\b', "", line)):
                    submod, func = match.group(1), match.group(2)
                    if submod in ("plugins", "core", "gui"):
                        continue
                    if submod not in valid_funcs or func not in valid_funcs[submod]:
                        invalid_calls.append(f"{p.relative_to(ROOT)}:{lineno} -> visemu.{submod}.{func}")

        self.assertEqual(
            invalid_calls,
            [],
            f"Llamadas a funciones inexistentes en visemu: {invalid_calls}"
        )

if __name__ == "__main__":
    unittest.main()
