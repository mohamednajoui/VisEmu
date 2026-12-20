# VisEmu

Emulador de Game Boy (DMG) escrito en C++20 con frontend en SDL3 + OpenGL 3.3 + Dear ImGui, editor visual de nodos (`Node Studio`) y runtime de Python embebido (`nanobind`).

## Estructura

- `src/core/` — Núcleo de emulación (CPU SM83, bus, cartucho, PPU, APU, timer, serial, joypad, accesibilidad, ajustes, nodos y bindings de Python).
- `src/frontend/` — Interfaz gráfica SDL3/OpenGL/ImGui, Node Studio y Workshop (QML).
- `include/tremu/` — Cabeceras públicas del núcleo.
- `tests/` — Tests unitarios en C++ y Python.
- `tools/` — Scripts necesarios durante la compilación y los tests (`generate_docs_and_stubs.py`, `build_mod.py`).
- `resources/` y `assets/fonts/` — Icono, logotipo y fuentes requeridos por CMake.
- `plugins/`, `examples/`, `mods/` — Scripts de ejemplo y pruebas usados por los tests.
- `extern/` — Versiones mínimas de dependencias de terceros necesarias para compilar sin descargas adicionales:
  - `imgui` (incluye `IconsFontAwesome6.h`, `IconsLucide.h`, `imgui_memory_editor.h` y backends SDL3/OpenGL3).
  - `imgui-node-editor` (incluye ajustes locales en `imgui_extra_math.h` y `imgui_extra_math.inl`).
  - `sdl3` (solo los directorios necesarios para compilar con CMake).

## Requisitos

- Windows con Visual Studio 2022 (MSVC, C++20) o compilador C++20 compatible.
- CMake 3.20 o superior.
- Python 3.14 con cabeceras de desarrollo (`Development`).
- Paquetes de Python:

```bash
python -m pip install nanobind nlohmann_json==3.12.0
```

## Compilación

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

El ejecutable principal se genera en `build/bin/Release/tremu_gui.exe` (o `build/bin/tremu_gui` en generadores de configuración única).

## Ejecución de tests

```bash
ctest --test-dir build -C Release --output-on-failure
```

Para ejecutar pruebas opcionales con ROMs de diagnóstico (Blargg), colócalas en `roms/retrio_test_roms/<test>/<test>.gb` antes de configurar CMake.
