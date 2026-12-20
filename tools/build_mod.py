"""Genera paquets .vismod reproduïbles amb el mateix Python que fa servir VisEmu."""
from argparse import ArgumentParser
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src/core/plugins"))
try:
    from vismod import compile_package
finally:
    sys.path.pop(0)


def build(source, destination):
    key, data = compile_package(source)
    destination.mkdir(parents=True, exist_ok=True)
    target = destination / (key + ".vismod")
    if not target.exists() or target.read_bytes() != data:
        temp = target.with_suffix(".tmp")
        temp.write_bytes(data)
        temp.replace(target)
    return target


if __name__ == "__main__":
    parser = ArgumentParser(description="Compila módulos de VisEmu sin ejecutar su código.")
    parser.add_argument("sources", nargs="+", type=Path)
    parser.add_argument("-o", "--output", type=Path, default=Path("build/mods"))
    parser.add_argument("--collection", action="store_true", help="Compila cada subcarpeta con manifest.json")
    args = parser.parse_args()
    for folder in args.sources:
        if args.collection:
            for manifest in sorted(folder.glob("*/manifest.json")):
                print(build(manifest.parent, args.output))
        else:
            print(build(folder, args.output))
