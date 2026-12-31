"""Exporta cotas y mallas del CAD al visor autónomo."""
import argparse
import base64
import json
import struct
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "cad" / "actual"))
from analisis_mecanica import run_probe


def mesh(work, name):
    stl = work / (name + ".stl")
    run_probe(name, stl)
    # El visor guarda coordenadas XYZ en micras, sin las normales del STL.
    triangles = struct.iter_unpack("<12x9f2x", stl.read_bytes()[84:])
    # CGAL puede cambiar el orden de las caras y su primer vértice.
    # Ordenar las rotaciones cíclicas conserva la orientación de cada normal.
    def canonical(tri):
        points = tuple(round(x * 1000) for x in tri)
        return min(points, points[3:] + points[:3], points[6:] + points[:6])

    xyz = b"".join(struct.pack("<9h", *t) for t in sorted(map(canonical, triangles)))
    data = base64.b64encode(xyz).decode()
    return " +\n".join(f"    '{data[i:i+120]}'" for i in range(0, len(data), 120))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    file = HERE / "mecanismo.html"
    original = file.read_text()
    with tempfile.TemporaryDirectory() as work:
        root = Path(work)
        dims, = run_probe("cotas", root / "cotas.csg")
        parts = [
            ("const dimensions = ", ";", json.dumps(dims)),
            ("  body:\n", ",\n", mesh(root, "marco")),
            ("  masterBody:\n", ",\n", mesh(root, "marco-maestro")),
            ("  top:\n", ",\n", mesh(root, "difusor")),
            ("  cap:\n", ",\n", mesh(root, "pasivos-a")),
            ("  smd:\n", ",\n", mesh(root, "pasivos-b")),
            ("  rib:\n", ",\n", mesh(root, "lengueta")),
        ]
        probes = {
            "led": "LED", "mcu": "MCU", "masterMcu": "mcu-maestro",
            "reg": "Regulador", "fuse": "eFuse", "guard": "Guarda",
            "touch": "Tacto", "crystal": "Cristal",
        }
        for name in ("board", "mag", "steel", "screws", "barrel", "tip",
                     "yoke", "pads", "socket", "ring", "sample", *probes):
            parts.append((f"  {name}:\n", ",\n", mesh(root, probes.get(name, name))))
        for name in ("shell", "metal", "board", "parts", "plug"):
            parts.append((f"  usb_{name}:\n", ",\n", mesh(root, "usb-" + name)))
    html = original
    for start, end, new in parts:
        begin = html.index(start) + len(start)
        html = html[:begin] + new + html[html.index(end, begin):]
    if args.check:
        if original != html:
            raise SystemExit("Visor desactualizado. Ejecuta python3 3d/actualizar_cotas.py")
    elif original != html:
        file.write_text(html)


if __name__ == "__main__":
    main()
