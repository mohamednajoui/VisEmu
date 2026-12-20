"""
Generador de visemu.pyi y docs/visemu_api.md a partir de los bindings C++ en src/core/plugins/bindings/.
Con --nodes genera el catálogo de consultas tipadas para Node Studio.
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BINDINGS_DIR = ROOT / "src" / "core" / "plugins" / "bindings"

SUBMODULE_DESCRIPTIONS = {
    "system": "Control general de emulación, velocidad, pausas, reinicios y ciclo de vida.",
    "cpu": "Inspección y manipulación de registros SM83, banderas, pasos y desensamblado.",
    "memory": "Lectura, escritura de bytes, palabras de 16 bits y manipulación directa de bits.",
    "video": "Capturas independientes en NumPy, paletas y efectos de pantalla.",
    "audio": "Mezcla de canales APU, silenciamiento, modulación de frecuencias y notas.",
    "ppu": "Inspección de capas de renderizado, scroll (SCX, SCY, WX, WY), baldosas y sprites OAM.",
    "cartridge": "Metadatos de ROM, controladores MBC, bancos de memoria y estados de guardado.",
    "input": "Inyección de botones por frame y coordenadas de cursor sobre la pantalla.",
    "timer": "Lectura y control de temporizadores de hardware (DIV, TIMA, TMA, TAC).",
    "cheats": "Motor de trucos en memoria (Game Genie, GameShark, Memory Freeze y escáner RAM).",
    "drawing": "Primitivas de dibujo vectorial sobre la pantalla (cajas HUD, textos, barras de vida).",
    "settings": "Acceso genérico a los parámetros de configuración persistentes de VisEmu.",
    "ui": "Notificaciones emergentes (toasts), barra de estado y cambio de temas visuales.",
    "debug": "Puntos de interrupción por hardware, supervisión de bus y trazas de ejecución.",
}

ARG_REGEX = re.compile(r'nb::arg\(\s*"([A-Za-z0-9_]+)"\s*\)(?:\s*=\s*([^,\)]+))?')


def extract_statements(content):
    pattern = re.compile(r'm\.def\(\s*"([A-Za-z0-9_]+)"')
    for match in pattern.finditer(content):
        start = match.start()
        depth = 0
        quote = None
        escaped = False
        for index in range(content.find("(", match.start()), len(content)):
            char = content[index]
            if quote:
                if escaped:
                    escaped = False
                elif char == "\\":
                    escaped = True
                elif char == quote:
                    quote = None
                continue
            if char in ('"', "'"):
                quote = char
            elif char == "(":
                depth += 1
            elif char == ")":
                depth -= 1
                if depth == 0:
                    yield match.group(1), content[start:index + 1]
                    break


def cpp_type_to_python(cpp_type):
    cpp_type = re.sub(r"\b(const|volatile|static)\b|[&*]", "", cpp_type).strip()
    scalar_types = {
        "void": "None", "bool": "bool", "std::string": "str", "string": "str",
        "nb::bytes": "bytes", "nb::object": "Any", "nb::dict": "Dict[Any, Any]",
        "nb::list": "List[Any]", "nb::tuple": "Tuple[Any, ...]", "nb::callable": "Callable[..., Any]",
        "nb::kwargs": "Any", "nb::args": "Any", "float": "float", "double": "float",
        "uint8_t": "int", "int8_t": "int", "uint16_t": "int", "int16_t": "int",
        "uint32_t": "int", "int32_t": "int", "uint64_t": "int", "int64_t": "int",
        "size_t": "int", "int": "int", "unsigned": "int", "unsigned long": "int",
        "auto": "Any",
    }
    if "nb::ndarray" in cpp_type:
        return "np.ndarray"
    if cpp_type in scalar_types:
        return scalar_types[cpp_type]
    container = re.fullmatch(r"std::(vector|optional)\s*<(.+)>", cpp_type)
    if container:
        inner = cpp_type_to_python(container.group(2))
        return f"{'List' if container.group(1) == 'vector' else 'Optional'}[{inner}]"
    if "ndarray" in cpp_type:
        return "np.ndarray"
    return "Any"


def normalize_default(value):
    if value is None:
        return None
    value = value.strip()
    if value.startswith("nb::none"):
        return "None"
    if value == "true":
        return "True"
    if value == "false":
        return "False"
    return re.sub(r"(?<=\d)[fFuUlL]+$", "", value)


def split_cpp_arguments(arguments):
    parts = []
    start = 0
    depth = 0
    for index, char in enumerate(arguments):
        if char in "(<[":
            depth += 1
        elif char in ")>]":
            depth -= 1
        elif char == "," and depth == 0:
            parts.append(arguments[start:index].strip())
            start = index + 1
    final = arguments[start:].strip()
    if final:
        parts.append(final)
    return parts


def parse_parameters(lambda_args, statement, function_name):
    named_args = [(name, normalize_default(default))
                  for name, default in ARG_REGEX.findall(statement)]
    result = []
    for index, cpp_arg in enumerate(split_cpp_arguments(lambda_args)):
        if cpp_arg.startswith("nb::kwargs"):
            result.append("**kwargs: int")
            continue
        if cpp_arg.startswith("nb::args"):
            result.append("*args: Any")
            continue
        cpp_arg = re.sub(r"\s*=.*$", "", cpp_arg).strip()
        name_match = re.search(r"([A-Za-z_]\w*)\s*$", cpp_arg)
        if not name_match:
            continue
        cpp_name = name_match.group(1)
        cpp_type = cpp_arg[:name_match.start()].strip()
        name, default = named_args[index] if index < len(named_args) else (cpp_name, None)
        annotation = cpp_type_to_python(cpp_type)
        if function_name == "load_symbols" and name == "symbols_or_path":
            annotation = "Union[str, Dict[int, str]]"
        elif name == "callback":
            annotation = {
                "add_watchpoint": "Optional[Callable[[int, bool, int, int], None]]",
                "add_write_watchpoint": "Callable[[int, bool, int, int], None]",
                "on_frame": "Callable[[], None]",
                "on_start": "Callable[[], None]",
                "on_serial": "Callable[[int], None]",
                "on_scanline": "Callable[[int], None]",
            }.get(function_name, annotation)
        result.append(f"{name}: {annotation}" + (f" = {default.strip()}" if default else ""))
    return result


def infer_return_type(lambda_match, statement):
    explicit_type = lambda_match.group(2)
    if explicit_type:
        return cpp_type_to_python(explicit_type.strip())
    body_start = statement.find("{")
    body = statement[body_start + 1:] if body_start >= 0 else statement
    body = re.sub(
        r"\[[^\]]*\]\s*\([^)]*\)\s*\{[^{}]*\}",
        "",
        body,
    )
    if not re.search(r"\breturn\b", body):
        return "None"
    expressions = re.findall(r"\breturn\s+([^;]+);", body)
    if not expressions:
        return "None"
    inferred = set()
    local_types = {}
    for declaration in re.finditer(r"\b(nb::\w+|std::\w+(?:\s*<[^;{}]+>)?|bool|float|double|u?int\d*_t|int|size_t)\s+(\w+)\s*(?:[;=])", body):
        local_types[declaration.group(2)] = cpp_type_to_python(declaration.group(1))
    for expression in expressions:
        expression = expression.strip()
        if expression in ("true", "false") or expression.endswith(".empty()"):
            inferred.add("bool")
        elif expression.startswith(('"', "'")):
            inferred.add("str")
        elif re.fullmatch(r"-?\d+(?:\.\d+)?[fFuUlL]*", expression):
            inferred.add("float" if "." in expression else "int")
        elif "nb::dict" in expression:
            inferred.add("Dict[Any, Any]")
        elif "nb::list" in expression:
            inferred.add("List[Any]")
        elif "nb::bytes" in expression:
            inferred.add("bytes")
        elif "nb::ndarray" in expression:
            inferred.add("np.ndarray")
        elif "std::vector" in expression:
            inner = re.search(r"std::vector\s*<\s*([^>,]+)", expression)
            inferred.add(f"List[{cpp_type_to_python(inner.group(1))}]" if inner else "List[Any]")
        elif "std::string" in expression:
            inferred.add("str")
        elif expression.endswith(".size()") or expression.endswith(".length()"):
            inferred.add("int")
        elif expression in local_types:
            inferred.add(local_types[expression])
        elif re.search(r"(?:read_byte|read_word|read_register|read_memory|\.size|\.length)\s*\(", expression):
            inferred.add("int")
        elif re.search(r"(?:get_master_volume|volume|frequency|duration)\s*\(", expression):
            inferred.add("float")
        else:
            inferred.add("Any")
    return inferred.pop() if len(inferred) == 1 else "Any"


def resolve_callable_alias(statement, content):
    alias = re.search(r'm\.def\(\s*"[A-Za-z0-9_]+"\s*,\s*([A-Za-z_]\w*)\s*,', statement)
    if not alias:
        return None
    declaration = re.search(
        rf"\b(?:auto|const\s+auto)\s+{re.escape(alias.group(1))}\s*=\s*(\[[^\]]*\]\s*\([^)]*\)\s*(?:->\s*[^{{]+)?\s*\{{)",
        content,
        re.DOTALL,
    )
    if not declaration:
        return None
    lambda_match = re.search(
        r'\[\s*(?:[^\]]*)\]\s*\(([^()]*)\)\s*(?:->\s*([^\{]+))?\s*\{',
        declaration.group(1),
        re.DOTALL,
    )
    if not lambda_match:
        return None
    body_start = content.find("{", declaration.start())
    depth = 0
    for index in range(body_start, len(content)):
        if content[index] == "{":
            depth += 1
        elif content[index] == "}":
            depth -= 1
            if depth == 0:
                return lambda_match, content[declaration.start():index + 1]
    return None

submodules_data = {}

for p in sorted(BINDINGS_DIR.glob("bind_*.cpp")):
    submod = p.stem.replace("bind_", "")
    content = p.read_text(encoding="utf-8")

    funcs = []
    for func_name, stmt in extract_statements(content):

        # Extraer docstring (última cadena entre comillas antes del cierre)
        doc_match = re.findall(r'"((?:[^"\\]|\\.)*)"', stmt)
        docstring = ""
        if len(doc_match) >= 2:
            # El primero es el nombre de la función, el último suele ser el docstring
            docstring = doc_match[-1]

        lambda_match = re.search(
            r'\[\s*(?:[^\]]*)\]\s*\(([^()]*)\)\s*(?:->\s*([^\{]+))?\s*\{',
            stmt,
            re.DOTALL,
        )
        alias_body = None
        if not lambda_match:
            alias = resolve_callable_alias(stmt, content)
            if alias:
                lambda_match, alias_body = alias
        if lambda_match:
            args = parse_parameters(lambda_match.group(1), stmt, func_name)
            return_type = infer_return_type(lambda_match, alias_body or stmt)
        else:
            args = [f"{name}: Any" + (f" = {normalize_default(default)}" if default else "")
                    for name, default in ARG_REGEX.findall(stmt)]
            return_type = "Any"

        funcs.append({
            "name": func_name,
            "doc": docstring,
            "args": args,
            "return_type": return_type,
        })

    submodules_data[submod] = funcs

def node_catalog():
    types = {"int": "Int", "float": "Float", "bool": "Bool", "str": "String", "bytes": "Buffer"}
    outputs = {**types, "Dict[Any, Any]": "Any", "List[Any]": "Any",
               "Tuple[Any, ...]": "Any", "np.ndarray": "Buffer"}
    categories = {"drawing": "HUD", "audio": "APU", "cpu": "CPU", "timer": "Timer", "memory": "Memory",
                  "ppu": "PPU", "cheats": "Cheats", "video": "VideoEffects", "cartridge": "Cartridge",
                  "system": "System", "input": "Input", "settings": "StudioUI", "ui": "StudioUI"}
    # Conserva identificadores y nombres de pines de los grafos existentes.
    legacy = {"video.get_framebuffer": "video_get_framebuffer", "memory.read_byte": "mem_read_byte", "memory.read_bit": "mem_read_bit",
              "memory.read_word": "mem_read_word", "cpu.get_cpu_register": "cpu_get_reg",
              "timer.get_div": "timer_get_div", "timer.get_tima": "timer_get_tima",
              "ppu.get_scanline": "ppu_get_scanline", "input.is_button_pressed": "input_is_button_pressed"}
    defaults = {"button_name": "A", "flag": "Z", "layer": "bg", "address": "0xC000", "channel": "1", "count": "1"}
    for module, category in categories.items():
        for fn in submodules_data[module]:
            name = fn["name"]
            path = f"{module}.{name}"
            if not name.startswith(("get_", "is_", "has_", "read_")) or fn["return_type"] not in outputs:
                continue
            if path in {"ui.get_status_message", "memory.get_watchpoint_hits"}:  # Consumen datos pendientes.
                continue
            if path in legacy:
                yield f'bind_query("{legacy[path]}", "{path}");'
                continue
            pins = []
            for arg in fn["args"]:
                label, _, spec = arg.partition(": ")
                arg_type, _, default = spec.partition(" = ")
                if arg_type not in types:
                    break
                value = default or defaults.get(label, "")
                if path == "cartridge.get_rom_data" and label == "length":
                    value = "1"  # Cero copiaría toda la ROM en cada evaluación.
                pins.append(f'{{"{label}", PinType::{types[arg_type]}, PinKind::Input, {json.dumps(value)}}}')
            else:
                result = outputs[fn["return_type"]]
                description = json.dumps(fn["doc"], ensure_ascii=False)
                yield (f'register_template({{"api.{path}", "{path}", {description}, NodeCategory::{category}, '
                       f'{{{", ".join(pins)}}}, {{{{"Value", PinType::{result}, PinKind::Output, ""}}}}, "{path}"}});')


if "--nodes" in sys.argv:
    target = Path(sys.argv[sys.argv.index("--nodes") + 1])
    lines = list(node_catalog())
    target.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"Node Studio: {len(lines)} consultas de VisEmu")
    raise SystemExit(0)

# 1. Generar visemu.pyi
pyi_lines = [
    '"""Type hints y declaraciones para el módulo nativo visemu y sus submódulos."""',
    "from typing import Any, Callable, Dict, List, Optional, Tuple, Union",
    "import numpy as np",
    "",
]

for submod, funcs in submodules_data.items():
    pyi_lines.append(f"class _{submod.capitalize()}:")
    doc = SUBMODULE_DESCRIPTIONS.get(submod, "")
    if doc:
        pyi_lines.append(f'    """{doc}"""')
    if not funcs:
        pyi_lines.append("    pass")
    for f in funcs:
        fargs = ["self"] + f["args"]
        sig = ", ".join(fargs)
        pyi_lines.append(f"    def {f['name']}({sig}) -> {f['return_type']}:")
        if f["doc"]:
            pyi_lines.append(f'        """{f["doc"]}"""')
        pyi_lines.append("        ...")
        pyi_lines.append("")
    pyi_lines.append(f"{submod}: _{submod.capitalize()}")
    pyi_lines.append("")

pyi_path = ROOT / "visemu.pyi"
pyi_path.write_text("\n".join(pyi_lines), encoding="utf-8")
print(f"Generado {pyi_path.name} con {len(submodules_data)} submódulos.")

if "--stubs-only" in sys.argv:
    raise SystemExit(0)

# 2. Generar docs/visemu_api.md
md_lines = [
    "# Referencia de la API de VisEmu (Python Bridge)",
    "",
    "La biblioteca nativa `visemu` proporciona enlace bidireccional entre el emulador de consola portátil (DMG-01)",
    "y el intérprete embebido de Python mediante `nanobind`.",
    "",
    "## Node Studio",
    "",
    "La compilación genera nodos para las consultas de valores, bytes, listas, diccionarios y matrices.",
    "El nombre del nodo identifica la llamada Python, por ejemplo `video.get_frame_luminance`.",
    "Conecta `ppu.get_sprites` a **Elemento por índice** (0) y después a **Leer campo** (`x`)",
    "para obtener la posición horizontal del primer sprite. **Cantidad de elementos** devuelve el tamaño de una colección.",
    "Los índices empiezan en cero. Las claves y los índices inexistentes producen un error de Python.",
    "Las acciones, los eventos y las lecturas que vacían una cola requieren integración específica.",
    "Para regenerar esta referencia y `visemu.pyi`, ejecuta `python tools/generate_docs_and_stubs.py`.",
    "",
    "## Resumen de Submódulos",
    "",
    "| Submódulo | Funciones | Descripción |",
    "|-----------|-----------|-------------|",
]

for submod, funcs in submodules_data.items():
    desc = SUBMODULE_DESCRIPTIONS.get(submod, "")
    md_lines.append(f"| `visemu.{submod}` | {len(funcs)} | {desc} |")

md_lines.append("")

for submod, funcs in submodules_data.items():
    desc = SUBMODULE_DESCRIPTIONS.get(submod, "")
    md_lines.append(f"## `visemu.{submod}`")
    md_lines.append(f"*{desc}*")
    md_lines.append("")
    md_lines.append("| Función | Argumentos | Descripción |")
    md_lines.append("|---------|------------|-------------|")
    for f in funcs:
        args_str = ", ".join(f["args"]) if f["args"] else "—"
        doc_str = f["doc"].replace("\n", " ") if f["doc"] else "—"
        md_lines.append(f"| `{f['name']}()` | `{args_str}` | {doc_str} |")
    md_lines.append("")

api_md_path = ROOT / "docs" / "visemu_api.md"
api_md_path.write_text("\n".join(md_lines), encoding="utf-8")
print(f"Generado {api_md_path.name}.")
