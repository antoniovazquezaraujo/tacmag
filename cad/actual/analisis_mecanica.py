"""Comprueba el CAD vigente con OpenSCAD y la biblioteca estándar de Python."""
import argparse
import itertools
import json
import math
import os
import shlex
import struct
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

PROBES = Path(__file__).with_name("validacion-mecanica-probes.scad")
OPENSCAD = shlex.split(os.environ.get("OPENSCAD", "openscad"))
MODELS = ("esclavo", "maestro")
CHECKS = [
    "inter-detalle-bajos-altos", "inter-detalle-holgura-difusor",
    "inter-huecos-ew", "inter-huecos-ns",
    "inter-huecos-lift05", "inter-huecos-lift25",
    "inter-huecos-lift05-sin-retraer", "control-sin-rebaje",
] + [f"inter-detalle-{pair}-{kind}" for kind in MODELS for pair in (
    "optica-mecanica", "optica-electronica", "electronica-carcasa",
    "mecanica-carcasa", "electronica-mecanica")]
# Sin retracción o sin los rebajes, la prueba debe detectar un choque.
CONTROLS = {"inter-huecos-lift05-sin-retraer", "control-sin-rebaje"}
EPS = 1e-5  # mm³, las caras en contacto pueden generar triángulos coplanares


# Cajas orientativas del layout previo. Una pareja nueva o un aumento
# del volumen intersectado falla incluso sin --strict.
COMMON = {"LED/A2": 0.825, "LED/A3": 0.693, "Regulador/A4": 0.924, "Regulador/B4": 0.18}
KNOWN = {
    "esclavo": {**COMMON, "B4/Guarda": 0.198},
    "maestro": {**COMMON, "B4/Tacto": 0.198, "A1/USB": 1.1484, "A2/USB": 4.224,
                "A3/USB": 4.224, "B2/USB": 1.4025, "USB/ESD": 0.8272},
}


def run_probe(name, output):
    fmt = "binstl" if output.suffix == ".stl" else "csg"
    cmd = OPENSCAD + ["--hardwarnings", "--export-format", fmt,
                      "-D", f'probe="{name}"', "-o", str(output), str(PROBES)]
    result = subprocess.run(cmd, capture_output=True, text=True)
    log = result.stderr
    if "ERROR:" in log or "WARNING: Ignoring" in log:
        raise RuntimeError(f"{name}: {log}")
    if result.returncode:
        # OpenSCAD 2021.01 devuelve 1 al exportar una intersección vacía.
        if (result.returncode == 1 and output.suffix == ".stl"
                and "Current top level object is empty." in log and not output.exists()):
            return []
        raise RuntimeError(f"{name}: {log}")
    if not output.is_file() or not output.stat().st_size:
        raise RuntimeError(f"{name}: falta la salida de OpenSCAD")
    return [json.loads(line[6:]) for line in log.splitlines() if line.startswith("ECHO: [")]


def volume(path):
    if not path.exists():
        return 0.0
    data = path.read_bytes()
    count = struct.unpack_from("<I", data, 80)[0]
    if not count or len(data) != 84 + 50 * count:
        raise ValueError(f"{path}: STL binario inválido")
    # Volumen orientado de los tetraedros formados con el origen.
    terms = []
    for ax, ay, az, bx, by, bz, cx, cy, cz in struct.iter_unpack("<12x9f2x", data[84:]):
        terms.append(ax*(by*cz-bz*cy) + ay*(bz*cx-bx*cz) + az*(bx*cy-by*cx))
    return abs(math.fsum(terms)) / 6


def packages(boxes):
    """Intersecciones exactas de los encapsulados rectangulares, en mm³."""
    if not boxes or len({box[0] for box in boxes}) != len(boxes):
        raise ValueError("Faltan encapsulados o hay nombres repetidos")
    hits = {}
    for (a, pa, sa), (b, pb, sb) in itertools.combinations(boxes, 2):
        v = math.prod(max(0, min(x+w, y+h) - max(x, y))
                      for x, w, y, h in zip(pa, sa, pb, sb))
        if v > EPS:
            hits[f"{a}/{b}"] = round(v, 6)
    return hits


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--json", type=Path)
    parser.add_argument("--strict", action="store_true", help="fallar también por los solapes de la PCB")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        dims, = run_probe("cotas", root / "cotas.csg")
        print("Paso, grosor, alturas baja/central/alta, rebaje, espesor restante y holgura (mm)", dims)
        if dims != [20, 8, 2.25, 4, 5.75, 0.4, 0.6, 0.15]:
            raise ValueError("Revisar las cotas del CAD y del visor")
        boards = {}
        for kind in MODELS:
            boxes = run_probe("componentes-" + kind, root / (kind + ".csg"))
            boards[kind] = packages(boxes)
            print(f"PCB {kind}: {len(boards[kind])} solapes (mm³)", boards[kind])

        def check(name):
            path = root / (name + ".stl")
            run_probe(name, path)
            v = volume(path)
            ok = (v > EPS) == (name in CONTROLS)
            print("OK" if ok else "FALLO", name, f"{v:.6f} mm³", flush=True)
            return name, {"volumen_mm3": v, "ok": ok}

        with ThreadPoolExecutor(max_workers=4) as pool:
            probes = dict(pool.map(check, CHECKS))
    if args.json:
        args.json.write_text(json.dumps({"cotas_mm": dims, "sondas": probes,
                                         "solapes_pcb_mm3": boards}, indent=2) + "\n")
    if not all(p["ok"] for p in probes.values()):
        raise SystemExit("Fallo de geometría o del control positivo")
    if any(boards.values()):
        print("ATENCIÓN: hay solapes de encapsulados. Pendiente revisar la distribución en PCB.")
        if any(v > KNOWN[kind].get(pair, 0) + EPS
               for kind, hits in boards.items() for pair, v in hits.items()):
            raise SystemExit("Solape nuevo o mayor en la PCB")
        if args.strict:
            raise SystemExit(1)


if __name__ == "__main__":
    main()
