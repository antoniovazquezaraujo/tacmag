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
MODELS = ("esclavo", "maestro", "usb")
CHECKS = [
    "inter-modulo-doble", "centro-05", "centro-50", "centro-fuera", "inter-segunda-capa",
    "inter-usb-perimetro", "inter-usb-placa", "inter-usb-clavija", "inter-maestro-centro",
    "usb-norte", "usb-este", "usb-sur", "usb-oeste",
    "inter-detalle-bajos-altos", "inter-detalle-holgura-difusor",
    "inter-huecos-ew", "inter-huecos-ns",
    "inter-huecos-lift05", "inter-huecos-lift25",
    "inter-huecos-lift05-sin-retraer", "control-difusor-bajo",
] + [f"inter-detalle-{pair}-{kind}" for kind in MODELS for pair in (
    "optica-mecanica", "optica-electronica", "electronica-carcasa",
    "mecanica-carcasa", "electronica-mecanica")]
# Sin retracción o bajando el difusor, la prueba debe detectar un choque.
CONTROLS = {"inter-huecos-lift05-sin-retraer", "control-difusor-bajo"}
EPS = 1e-5  # mm³, las caras en contacto pueden generar triángulos coplanares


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
    parser.add_argument("--strict", action="store_true", help="compatibilidad, todos los solapes ya son errores")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        dims, = run_probe("cotas", root / "cotas.csg")
        print("Paso, grosor, alturas baja/central/alta, ventana, espesor, margen, desplazamiento, cámara, paso de cable, PCB y eje USB (mm)", dims)
        if dims != [25, 10, 3, 5, 7, 20, 1, 0.35, 8.9, 3.15, 1.1, 18.4, 4.1]:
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
        raise SystemExit("Solapes entre encapsulados")


if __name__ == "__main__":
    main()
