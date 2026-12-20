"""Format de paquets .vismod i cicle de vida. Al llistar només llegeix metadades."""
import ast
from hashlib import sha256
from importlib.util import MAGIC_NUMBER
from io import BytesIO
import json
import marshal
from math import isfinite
from pathlib import Path
import py_compile
import re
import sys
from tempfile import TemporaryDirectory
from time import monotonic
from types import CodeType, ModuleType
from uuid import uuid4
from zipfile import BadZipFile, ZIP_STORED, ZipFile, ZipInfo

MAX_SIZE = 2 * 1024 * 1024
ENTRY_POINTS = {"module": "start", "condition": "check", "action": "start", "signal": "read", "processor": "check"}
PACKAGE_ERRORS = (ValueError, KeyError, TypeError, OSError, BadZipFile, RuntimeError, RecursionError)


def require(condition, message):
    if not condition:
        raise ValueError(message)


def label(record, key):
    value = record.get(key)
    require(isinstance(value, str) and 0 < len(value.strip()) <= 300, f"Revisa el campo {key}")
    return value


def validate_values(fields, values):
    require(isinstance(values, dict) and len(values) == len(fields), "Faltan ajustes o hay ajustes desconocidos")
    for field in fields:
        value = values.get(field["key"])
        if field["type"] == "bool":
            valid = type(value) is bool
        elif field["type"] == "int":
            valid = type(value) is int and field["min"] <= value <= field["max"]
        elif field["type"] == "text":
            valid = isinstance(value, str) and bool(value.strip()) and len(value) <= field.get("limit", 80)
        else:
            valid = value in field["choices"]
        require(valid, f"Valor incorrecto para {field['label']}")


def validate(manifest):
    require(isinstance(manifest, dict) and type(manifest.get("api")) is int and manifest["api"] == 1, "Se necesita api 1")
    require(re.fullmatch(r"[a-z][a-z0-9_-]*(\.[a-z][a-z0-9_-]*)+", label(manifest, "id")), "ID no válido")
    for key in ("name", "description", "author", "version"):
        label(manifest, key)
    require(manifest.get("kind", "module") in ENTRY_POINTS, "Tipo de bloque incorrecto")
    port = {"signal": "output", "processor": "input"}.get(manifest.get("kind"))
    if port:
        require(manifest.get(port) in ("number", "text", "boolean"), f"Revisa el tipo de dato de {port}")
    if "presets" in manifest:
        require("kind" not in manifest, "Las plantillas de mando no son bloques de Python")
        presets = manifest["presets"]
        require(isinstance(presets, list) and 1 <= len(presets) <= 32, "Revisa las plantillas")
        for preset in presets:
            require(isinstance(preset, dict), "Plantilla no válida")
            for key in ("name", "description", "prompt"):
                label(preset, key)
            require(re.fullmatch("f[a-f0-9]{3}", label(preset, "icon")), "Icono incorrecto")
            require(type(preset.get("pair")) is bool, "Falta pair")
            cfg = preset.get("defaults")
            require(isinstance(cfg, dict) and type(cfg.get("latch")) is bool and type(cfg.get("repeat")) is bool
                    and type(cfg.get("rate")) is int and 1 <= cfg["rate"] <= 30
                    and type(cfg.get("dwell")) in (float, int) and 0 <= cfg["dwell"] <= 2
                    and set(cfg) == {"latch", "repeat", "rate", "dwell"}, "Ajustes de mando incorrectos")
        return
    fields = manifest.get("fields")
    require(isinstance(fields, list) and len(fields) <= 24, "Revisa los ajustes del módulo")
    defaults = {}
    for field in fields:
        require(isinstance(field, dict), "Ajuste incorrecto")
        key = label(field, "key")
        require(re.fullmatch("[a-z][a-z0-9_]{0,47}", key) and key not in defaults and key != "constructor",
                "Nombre de ajuste inválido o duplicado")
        label(field, "label")
        kind = field.get("type")
        require(kind in ("bool", "int", "choice", "text"), "Tipo de ajuste desconocido")
        if kind == "text":
            limit = field.get("limit", 80)
            require(type(limit) is int and 1 <= limit <= 80, "Límite de texto incorrecto")
        if kind == "int":
            require(type(field.get("min")) is int and type(field.get("max")) is int and
                    -2147483648 <= field["min"] < field["max"] <= 2147483647, "Límites incorrectos")
        if kind == "choice":
            options = field.get("choices")
            require(isinstance(options, list) and 2 <= len(options) <= 32 and
                    all(isinstance(s, str) and 0 < len(s) <= 100 for s in options), "Opciones incorrectas")
        defaults[key] = field.get("default")
    validate_values(fields, defaults)
    if "summary" in manifest:
        template = label(manifest, "summary")
        for key in re.findall(r"\{([^{}]*)\}", template):
            require(key in defaults, f"El resumen menciona un campo desconocido: {key}")


def inspect_package(data):
    require(len(data) <= MAX_SIZE, "El paquete supera 2 MB")
    with ZipFile(BytesIO(data)) as archive:
        for entry in archive.infolist():
            require(entry.compress_type == ZIP_STORED and entry.file_size <= MAX_SIZE and
                    entry.file_size == entry.compress_size, "Usa el compilador de VisEmu")
        manifest = json.loads(archive.read("manifest.json").decode("utf-8"))
        validate(manifest)
        files = ["manifest.json"]
        if "presets" not in manifest:
            files.append("main.pyc")
            require(manifest.get("python") == sys.implementation.cache_tag, "Recompila con el Python de VisEmu")
            with archive.open("main.pyc") as code:
                require(code.read(4) == MAGIC_NUMBER, "Bytecode incompatible")
        require(sorted(archive.namelist()) == sorted(files), "Archivos duplicados o desconocidos")
    return manifest, sha256(data).hexdigest()


def read_package(path):
    with path.open("rb") as stream:
        return stream.read(MAX_SIZE + 1)


def compile_package(source):
    manifest = json.loads((source / "manifest.json").read_text(encoding="utf-8"))
    validate(manifest)
    key = manifest["id"]
    stream = BytesIO()
    with ZipFile(stream, "w") as archive:
        if "presets" not in manifest:
            main = source / "main.py"
            tree = ast.parse(main.read_bytes(), filename=str(main))
            entry = ENTRY_POINTS[manifest.get("kind", "module")]
            if not any(isinstance(node, ast.FunctionDef) and node.name == entry for node in tree.body):
                args = "api, settings, value" if manifest.get("kind") == "processor" else "api, settings"
                raise ValueError(f"{main} necesita def {entry}({args})")
            manifest["python"] = sys.implementation.cache_tag
            with TemporaryDirectory() as temp:
                compiled = Path(temp) / "main.pyc"
                py_compile.compile(str(main), cfile=str(compiled), dfile=f"{key}/main.py", doraise=True,
                                   optimize=0, invalidation_mode=py_compile.PycInvalidationMode.UNCHECKED_HASH)
                archive.writestr(ZipInfo("main.pyc"), compiled.read_bytes())
        elif (source / "main.py").exists():
            raise ValueError("Los paquetes de plantillas de mando no admiten main.py")
        archive.writestr(ZipInfo("manifest.json"), json.dumps(manifest, ensure_ascii=False).encode("utf-8"))
    data = stream.getvalue()
    inspect_package(data)
    return key, data


def load_code(data, identifier, kind="module"):
    with ZipFile(BytesIO(data)) as archive:
        code = marshal.loads(archive.read("main.pyc")[16:])
    require(isinstance(code, CodeType), "Bytecode incorrecto")
    module = ModuleType(identifier)
    exec(code, module.__dict__)
    entry = ENTRY_POINTS[kind]
    require(callable(getattr(module, entry, None)), f"El módulo debe definir {entry}(api, settings)")
    for name in ("on_frame", "stop"):
        require(not hasattr(module, name) or callable(getattr(module, name)), f"Revisa {name}")
    return module


def connected(route, signals):
    inputs, mode = route
    test = all if mode == "all" else any
    return test(signals[index] for index in inputs)


def routes_for(actions, count):
    require(1 <= count <= 16 and 1 <= len(actions) <= 16,
            "Usa de 1 a 16 condiciones y de 1 a 16 acciones.")
    routes = []
    used = set()
    for action in actions:
        # els perfils antics connectaven totes les accions a l'única condició
        inputs = action.get("inputs", [0] if count == 1 else [])
        mode = action.get("match", "any")
        require(isinstance(inputs, list) and 1 <= len(inputs) <= count and
                all(type(i) is int and 0 <= i < count for i in inputs) and len(set(inputs)) == len(inputs),
                "Conecta cada acción a una o más condiciones distintas.")
        require(mode in ("any", "all"), "Elige si debe cumplirse una condición o todas.")
        used.update(inputs)
        routes.append((inputs, mode))
    require(len(used) == count, "Hay una condición sin conectar. Conéctala a una acción o quítala.")
    return routes


def dependencies(record):
    blocks = record.get("blocks")
    if not isinstance(blocks, list):
        return
    for block in blocks:
        if not isinstance(block, dict):
            continue
        yield block
        if isinstance(block.get("processor"), dict):
            yield block["processor"]


class ProcessedSignal:
    def __init__(self, source, output, processor, settings):
        self.source = source
        self.output = output
        self.processor = processor
        self.settings = settings
        self.__name__ = source.__name__
        self.last = None

    def check(self, api, settings):
        value = self.source.read(api, settings)
        self.last = value
        if value is None:
            return False
        if self.output == "number":
            valid = type(value) is int or (type(value) is float and isfinite(value))
        else:
            valid = isinstance(value, str if self.output == "text" else bool)
        require(valid, f"{self.__name__} ha devuelto un dato incompatible con {self.output}.")
        return self.processor.check(api, self.settings, value)

    def stop(self):
        try:
            if hasattr(self.processor, "stop"):
                self.processor.stop()
        finally:
            if hasattr(self.source, "stop"):
                self.source.stop()


class Rule:
    """Una instància privada de cada bloc per regla i una sola subscripció."""

    def __init__(self, api, blocks, routes):
        self.api = api
        self.conditions = blocks[:-len(routes)]
        self.actions = blocks[-len(routes):]
        self.routes = routes
        self.active = {}
        self.signals = [False] * len(self.conditions)

    def on_frame(self):
        for index, (condition, values) in enumerate(self.conditions):
            triggered = condition.check(self.api, values)
            require(type(triggered) is bool, "La condición debe devolver True o False")
            self.signals[index] = triggered
        for index in reversed(tuple(self.active)):
            if not connected(self.routes[index], self.signals):
                self.release(self.active.pop(index))
        for index, (module, settings) in enumerate(self.actions):
            if index in self.active:
                if hasattr(module, "on_frame"):
                    module.on_frame()
            elif connected(self.routes[index], self.signals):
                self.active[index] = module
                module.start(self.api, dict(settings))

    def release(self, module):
        if hasattr(module, "stop"):
            try:
                module.stop()
            except (Exception, SystemExit) as exc:
                self.api.system.log(f"{module.__name__} · {exc}", "ERROR")

    def stop(self):
        while self.active:
            self.release(self.active.popitem()[1])
        for condition, _ in reversed(self.conditions):
            self.release(condition)


class Registry:
    def __init__(self, _legacy_bundle, controls, api, subscribe):
        self.folder = Path(controls).parent / "mods"
        self.path = self.folder.parent / "mods.json"
        self.api = api
        self.subscribe = subscribe
        self.playing = False
        self.running = {}
        self.errors = {}
        self.state = {}
        self.read_error = ""
        if self.path.exists():
            try:
                state = json.loads(self.path.read_text(encoding="utf-8"))
                require(isinstance(state, dict) and all(isinstance(v, dict) for v in state.values()),
                        "Perfil inválido")
                self.state = state
            except PACKAGE_ERRORS as exc:
                self.read_error = f"Revisa mods.json antes de guardar. {exc}"
        self.scan()

    def scan(self):
        packages = {}
        self.warnings = [self.read_error] if self.read_error else []
        for path in sorted(self.folder.glob("*.vismod")):
            try:
                manifest, digest = inspect_package(read_package(path))
                key = manifest["id"]
                require(key not in packages, f"ID duplicado {key}")
                packages[key] = (path, manifest, digest)
            except PACKAGE_ERRORS as exc:
                self.warnings.append(f"{path.name} · {exc}")
        for key in tuple(self.running):
            used = dependencies(self.state[key]) if key.startswith("rule:") else [{"id": key}]
            if any(block["id"] not in packages or packages[block["id"]][2] != self.packages[block["id"]][2]
                   for block in used):
                self.stop(key)
        self.packages = packages

    @staticmethod
    def export(source, output):
        target = Path(output)
        require(target.suffix.lower() == ".vismod", "Elige un archivo con la extensión .vismod")
        _, data = compile_package(Path(source))
        with TemporaryDirectory(dir=target.parent) as temp:
            path = Path(temp) / "module.vismod"
            path.write_bytes(data)
            path.replace(target)

    def install(self, path):
        data = read_package(Path(path))
        manifest, _ = inspect_package(data)
        key = manifest["id"]
        require(key not in self.packages, f"Ya hay un módulo con el ID {key}")
        self.folder.mkdir(parents=True, exist_ok=True)
        target = self.folder / (key + ".vismod")
        require(not target.exists(), "Ya hay un archivo con ese nombre en tu perfil.")
        self.disable_dependents(key)
        with target.open("xb") as stream:
            stream.write(data)
        self.scan()
        return manifest["name"]

    def affected(self, key):
        return [owner for owner, record in self.state.items()
                if owner == key or (owner.startswith("rule:") and
                   any(block.get("id") == key for block in dependencies(record)))]

    def disable_dependents(self, key, remove=False):
        require(not self.read_error, self.read_error)
        owners = self.affected(key)
        updated = dict(self.state)
        for owner in owners:
            if owner == key and remove:
                del updated[owner]
            else:
                updated[owner] = dict(updated[owner], enabled=False)
        if updated != self.state:
            with TemporaryDirectory(dir=self.path.parent) as temp:
                profile = Path(temp) / self.path.name
                profile.write_text(json.dumps(updated, ensure_ascii=False, indent=2), encoding="utf-8")
                profile.replace(self.path)
            self.state = updated
        for owner in owners:
            self.stop(owner)
            self.errors.pop(owner, None)

    def uninstall(self, key, digest):
        require(key in self.packages, "El módulo ya no está instalado.")
        path, _, expected = self.packages[key]
        require(path.parent == self.folder and digest == expected == sha256(read_package(path)).hexdigest(),
                "El archivo cambió. Vuelve a abrir el taller.")
        self.disable_dependents(key, remove=True)
        path.unlink()
        self.scan()

    def catalog(self):
        goals = []
        mods = []
        installed = []
        for key, (_, manifest, digest) in self.packages.items():
            installed.append(dict(id=key, digest=digest, name=manifest["name"], version=manifest["version"],
                                  author=manifest["author"], description=manifest["description"],
                                  kind="presets" if "presets" in manifest else manifest.get("kind", "module"),
                                  affected=[self.state[k].get("name", k) for k in self.affected(key) if k != key]))
            if "presets" in manifest:
                goals.extend(dict(item, glyph=chr(int(item["icon"], 16))) for item in manifest["presets"])
                continue
            kind = manifest.get("kind", "module")
            saved = self.state.get(key, {})
            matches = saved.get("hash") == digest
            values = {f["key"]: f["default"] for f in manifest["fields"]}
            if matches:
                try:
                    validate_values(manifest["fields"], saved.get("values"))
                    values = saved["values"]
                except ValueError:
                    matches = False
            error = self.errors.get(key, "")
            if saved and not matches:
                error = "El módulo o sus ajustes han cambiado. Revisa la versión antes de activarla."
            mods.append({k: manifest[k] for k in ("id", "name", "description", "author", "version", "fields")} |
                        dict(kind=kind, digest=digest, values=values, error=error, saved=bool(saved),
                             input=manifest.get("input"), output=manifest.get("output"),
                             summary=manifest.get("summary", ""),
                             enabled=bool(matches and saved.get("enabled") is True and not error)))
        rules = []
        for key, record in self.state.items():
            if not key.startswith("rule:"):
                continue
            try:
                self.validate_rule(record)
                error = self.errors.get(key, "")
            except PACKAGE_ERRORS as exc:
                error = str(exc)
            readings = []
            if key in self.running:
                rule, _ = self.running[key]
                for condition, _ in rule.conditions:
                    if isinstance(condition, ProcessedSignal):
                        name = self.packages[condition.__name__][1]["name"]
                        value = condition.last
                        if type(value) is bool:
                            value = "Sí" if value else "No"
                        readings.append(name + " · " + ("Sin datos" if value is None else str(value)[:100]))
            rules.append(dict(id=key, name=record.get("name", "Ayuda incompleta"), readings=readings,
                              enabled=record.get("enabled") is True and not error,
                              blocks=record.get("blocks", []), error=error))
        return {"goals": goals, "mods": mods, "rules": rules, "installed": installed, "warnings": self.warnings}

    def validate_block(self, block):
        require(isinstance(block, dict), "Bloque incorrecto")
        key = label(block, "id")
        require(key in self.packages, f"Falta el módulo {key}. Instálalo o cambia el bloque.")
        _, manifest, digest = self.packages[key]
        require(block.get("digest") == digest, f"Ha cambiado {key}. Vuelve a elegir el bloque.")
        require("fields" in manifest, "Elige un módulo que sirva como bloque.")
        validate_values(manifest["fields"], block.get("values"))
        return manifest

    def validate_rule(self, record):
        name = label(record, "name")
        require(len(name) <= 80, "Usa un nombre de hasta 80 caracteres")
        blocks = record.get("blocks")
        require(isinstance(blocks, list) and 2 <= len(blocks) <= 32, "Elige condiciones y acciones.")
        count = 0
        seen = set()
        for index, block in enumerate(blocks):
            manifest = self.validate_block(block)
            key = manifest["id"]
            kind = manifest.get("kind", "module")
            if kind == "signal":
                processor = block.get("processor")
                check = self.validate_block(processor)
                require(check.get("kind") == "processor" and check["input"] == manifest["output"] and
                        set(processor) == {"id", "digest", "values"}, "Elige un filtro compatible con este dato.")
            else:
                require(kind != "processor" and "processor" not in block, "Solo una señal puede llevar un filtro.")
            if kind in ("condition", "signal"):
                require(index == count and "inputs" not in block and "match" not in block,
                        "Las condiciones deben ir antes de las acciones y no admiten entradas.")
                count += 1
            elif kind == "module":
                require(key not in seen, "Este efecto ya está en la ayuda. Cambia sus conexiones.")
                seen.add(key)
        return routes_for(blocks[count:], count)

    @staticmethod
    def preview(actions, signals):
        return [connected(route, signals) for route in routes_for(actions, len(signals))]

    def check_conflicts(self, owner, record):
        def effects(key, entry):
            ids = [block["id"] for block in entry["blocks"][1:]] if key.startswith("rule:") else [key]
            return {i for i in ids if self.packages[i][1].get("kind", "module") == "module"}

        requested = effects(owner, record)
        if not requested:
            return
        catalog = self.catalog()
        for item in catalog["mods"] + catalog["rules"]:
            key = item["id"]
            if key == owner or not item["enabled"]:
                continue
            if requested & effects(key, self.state[key]):
                raise ValueError(f"Hay un efecto en uso. Desactiva «{item['name']}» antes de continuar.")

    def report(self, key, exc):
        self.errors[key] = str(exc) or type(exc).__name__
        self.api.system.log(f"{key} · {self.errors[key]}", "ERROR")
        self.api.ui.toast_error(self.errors[key], key)

    def stop(self, key):
        current = self.running.pop(key, None)
        if current is None:
            return
        module, token = current
        if token:
            self.api.system.unregister_on_frame(token)
        try:
            if hasattr(module, "stop"):
                module.stop()
        except (Exception, SystemExit) as exc:
            self.report(key, exc)

    def start(self, key, record):
        if key.startswith("rule:"):
            routes = self.validate_rule(record)
            prepared = {item["id"]: self.verified(item["id"], item["digest"], item["values"])
                        for item in dependencies(record)}
            blocks = [self.load_block(item, prepared) for item in record["blocks"]]
            module = Rule(self.api, blocks, routes)
        else:
            data = self.verified(key, record["hash"], record["values"])
            module = load_code(data, key)
        self.running[key] = (module, None)
        try:
            if not isinstance(module, Rule):
                module.start(self.api, dict(record["values"]))
            if hasattr(module, "on_frame"):
                def tick():
                    if self.running.get(key, (None,))[0] is not module:
                        return
                    try:
                        before = monotonic()
                        module.on_frame()
                        if monotonic() - before >= 0.1:
                            raise TimeoutError("El módulo tardó más de 100 ms en un cuadro.")
                    except (Exception, SystemExit) as exc:
                        self.stop(key)
                        self.report(key, exc)
                self.running[key] = (module, self.subscribe(tick))
        except (Exception, SystemExit):
            self.stop(key)
            raise

    def load_block(self, item, prepared):
        key = item["id"]
        manifest = self.packages[key][1]
        module = load_code(prepared[key], key, manifest.get("kind", "module"))
        if "processor" in item:
            processor, settings = self.load_block(item["processor"], prepared)
            module = ProcessedSignal(module, manifest["output"], processor, settings)
        return module, dict(item["values"])

    def verified(self, key, digest, values):
        path, manifest, expected = self.packages[key]
        data = read_package(path)
        require(digest == expected == sha256(data).hexdigest(), "El archivo cambió. Vuelve a abrir el taller.")
        validate_values(manifest["fields"], values)
        return data

    def apply(self, key, digest, values, enabled):
        require(self.packages[key][1].get("kind", "module") == "module", "Usa este bloque en una combinación")
        self.verified(key, digest, values)
        self.replace(key, {"hash": digest, "values": values, "enabled": enabled})

    def save_rule(self, key, name, blocks):
        if key:
            require(key.startswith("rule:") and key in self.state, "No se encontró la combinación")
        else:
            key = "rule:" + uuid4().hex
        record = {"name": name.strip(), "blocks": blocks, "enabled": True}
        self.validate_rule(record)
        for block in dependencies(record):
            self.verified(block["id"], block["digest"], block["values"])
        self.replace(key, record)
        return key

    def disable_rule(self, key, remove=False):
        require(key.startswith("rule:") and key in self.state, "No se encontró la combinación")
        self.replace(key, None if remove else dict(self.state[key], enabled=False))

    def replace(self, key, record):
        require(not self.read_error, self.read_error)
        updated = dict(self.state)
        if record is None:
            del updated[key]
        else:
            if record["enabled"]:
                self.check_conflicts(key, record)
            updated[key] = record
        temp = self.path.with_suffix(".tmp")
        temp.write_text(json.dumps(updated, ensure_ascii=False, indent=2), encoding="utf-8")
        restore = key in self.running
        self.stop(key)
        try:
            if record and record["enabled"] and self.playing:
                self.start(key, record)
            temp.replace(self.path)
            self.state = updated
            self.errors.pop(key, None)
        except (Exception, SystemExit):
            self.stop(key)
            if restore:
                self.start(key, self.state[key])
            raise
        finally:
            temp.unlink(missing_ok=True)

    def session(self, playing):
        for key in tuple(self.running):
            self.stop(key)
        self.playing = playing
        if not playing:
            return
        self.scan()
        catalog = self.catalog()
        for entry in catalog["mods"] + catalog["rules"]:
            if entry["enabled"] and entry.get("kind", "module") == "module":
                key = entry["id"]
                try:
                    self.start(key, self.state[key])
                except (Exception, SystemExit) as exc:
                    self.report(key, exc)
