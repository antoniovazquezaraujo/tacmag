#!/usr/bin/env python3
"""ARCHIVO HISTÓRICO. Cálculo para el prototipo anterior, no usar con el CAD de 8 mm.

Análisis numérico de validación mecánica TacMag (frente 5, 2026-12-30).

Lee los STL exportados de cad/actual/comun.scad (cad/actual/render/) y las sondas de
intersección (cad/actual/render/probes/), y calcula holguras, tolerancias,
fuerza magnética estimada, pelado, cizalla y peso del diseño rígido
macho norte/oeste - hembra este/sur.

No sustituye imprimir: las cifras magnéticas son estimaciones ancladas
en datos de catálogo de un imán Ø3x2 N42/N35 sobre acero grueso, con
derating por placa fina/pequeña y por entrehierro. Ver
docs/historia/validacion-mecanica.md.

Uso:  python3 cad/actual/analisis_mecanica.py [--json cad/actual/render/analisis-mecanica.json]
"""
import argparse
import json
import math
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RENDER = ROOT / "cad" / "render"
PROBES = RENDER / "probes"

# --- parámetros del CAD (cad/actual/comun.scad, bloque rigid_*) ---
PIXEL = 20.0
SLAVE_H = 7.0
CORNER_R = 2.2
RIB_LEN, RIB_H, RIB_Z, RIB_OUT = 14.0, 3.0, 3.5, 1.3
GROOVE_DEPTH, GROOVE_CLEAR = 1.6, 0.2
TRACK_W, TRACK_PITCH = 1.8, 2.6
MAG_D, MAG_OFF, STEEL_D = 3.0, 8.0, 3.4
STEEL_T = 0.25          # grosor placa de acero hembra en el modelo
PAD_T = 0.1             # grosor de cada pad (macho y hembra)
BACK_PLATE_T = 0.1      # chapa de acero del fondo de la ranura
DIFFUSER = 15.5
PCB = 16.8
WALL = 1.2
G = 9.81


# ---------------------------------------------------------------- STL
def read_stl(path):
    """Devuelve (triángulos Nx3x3 como tuplas, volumen firmado, bbox)."""
    data = Path(path).read_bytes()
    tris = []
    if len(data) >= 84:
        n = struct.unpack("<I", data[80:84])[0]
        if 84 + 50 * n == len(data):  # binario
            off = 84
            for _ in range(n):
                vals = struct.unpack("<12fH", data[off:off + 50])
                tris.append((vals[3:6], vals[6:9], vals[9:12]))
                off += 50
    if not tris:  # ASCII
        verts = [tuple(map(float, m)) for m in re.findall(
            rb"vertex\s+([-\d.eE+]+)\s+([-\d.eE+]+)\s+([-\d.eE+]+)", data)]
        tris = [tuple(verts[i:i + 3]) for i in range(0, len(verts) - 2, 3)]
    vol = 0.0
    lo = [math.inf] * 3
    hi = [-math.inf] * 3
    for a, b, c in tris:
        vol += (a[0] * (b[1] * c[2] - b[2] * c[1])
                - a[1] * (b[0] * c[2] - b[2] * c[0])
                + a[2] * (b[0] * c[1] - b[1] * c[0])) / 6.0
        for v in (a, b, c):
            for i in range(3):
                lo[i] = min(lo[i], v[i])
                hi[i] = max(hi[i], v[i])
    bbox = [hi[i] - lo[i] for i in range(3)] if tris else [0, 0, 0]
    return {"triangulos": len(tris), "volumen_mm3": abs(vol),
            "bbox_mm": [round(x, 3) for x in bbox],
            "min": [round(x, 3) for x in lo], "max": [round(x, 3) for x in hi]}


# ------------------------------------------------------------- imanes
def bz_axis(z, br=1.30, r=1.5, length=2.0):
    """Campo axial de un disco (fórmula clásica), z desde la cara polar."""
    return (br / 2) * ((z + length) / math.hypot(z + length, r)
                       - z / math.hypot(z, r) if z > 0 else
                       (z + length) / math.hypot(z + length, r))


def magnet_force():
    # Ancla de catálogo: Ø3x2 N42 = 0,27 kgf y N35 = 0,21 kgf sobre
    # acero grueso plano (First4Magnets/MagnetExpert, ver doc).
    f_n42 = 0.27 * G
    f_n35 = 0.21 * G
    # N52 (el del presupuesto): Br ~1,45 T frente a ~1,30 T del N42,
    # F ~ Br^2 => ~+24% sobre N42. A verificar: en Ø3 el grado real
    # de imanes baratos puede no ser el anunciado.
    f_n52 = f_n42 * 1.24
    # Derating por entrehierro: F ~ B(z)^2 (método de imagen, aprox.).
    gap_factor = {g: (bz_axis(g) / bz_axis(0.0)) ** 2
                  for g in (0.0, 0.05, 0.1, 0.2, 0.5, 1.0, 1.05)}
    # Derating por placa hembra real del modelo: Ø3,4 x 0,25 mm.
    # Una chapa infinita de 0,25 mm (t/D=0,083 < 1/8) ya pierde algo;
    # un disco apenas mayor que el imán (reborde 0,2 mm) limita mucho
    # más el retorno de flujo. Rango estimado, a medir: 0,40-0,70.
    # Con placa Ø5x0,8 o yugo que una ambas placas: 0,80-0,95.
    scenarios = {}
    for name, f1, steel in [
            ("ideal acero grueso N42", f_n42, 1.0),
            ("ideal acero grueso N35", f_n35, 1.0),
            ("placa modelo Ø3,4x0,25 (est. baja)", f_n42, 0.40),
            ("placa modelo Ø3,4x0,25 (est. alta)", f_n42, 0.70),
            ("placa mejorada Ø5x0,8/yugo (est.)", f_n42, 0.88),
            ("N52 placa modelo (est. baja)", f_n52, 0.40),
            ("N52 placa modelo (est. alta)", f_n52, 0.70),
            ("N52 placa mejorada (est.)", f_n52, 0.88)]:
        scenarios[name] = {
            "por_iman_N": round(f1 * steel, 2),
            "interfaz_2_imanes_N": round(2 * f1 * steel, 2),
            "con_gap_0,1mm_N": round(2 * f1 * steel * gap_factor[0.1], 2),
            "con_gap_0,2mm_N": round(2 * f1 * steel * gap_factor[0.2], 2),
        }
    return {"catalogo_N42_N": round(f_n42, 2), "catalogo_N35_N": round(f_n35, 2), "catalogo_N52_est_N": round(f_n52, 2),
            "factor_gap": {str(k): round(v, 3) for k, v in gap_factor.items()},
            "escenarios": scenarios}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--json", default=str(RENDER / "analisis-mecanica.json"))
    args = ap.parse_args()
    out = {}

    # --- STL principales y sondas ---
    out["stl"] = {}
    for name in ("tacmag-rigido", "tacmag-rigido-3x3", "tacmag-explotada"):
        p = RENDER / f"{name}.stl"
        if p.exists():
            out["stl"][name] = read_stl(p)
    out["sondas_interseccion"] = {}
    if PROBES.exists():
        for p in sorted(PROBES.glob("*.stl")):
            out["sondas_interseccion"][p.stem] = read_stl(p)

    # --- geometría / holguras nominales ---
    flat_half = PIXEL / 2 - CORNER_R          # semilado de cara plana
    out["geometria"] = {
        "paso_mm": PIXEL,
        "hueco_entre_difusores_mm": PIXEL - DIFFUSER,
        "ranura_mm": [RIB_LEN + 2 * GROOVE_CLEAR, RIB_H + 2 * GROOVE_CLEAR,
                      GROOVE_DEPTH],
        "holgura_nervio_por_lado_mm": GROOVE_CLEAR,
        "fondo_ranura_desde_centro_mm": PIXEL / 2 - GROOVE_DEPTH,
        "punta_nervio_desde_centro_vecino_mm": RIB_OUT,
        "holgura_punta_nervio_a_fondo_mm": GROOVE_DEPTH - RIB_OUT,
        "stack_pads_mm": {
            "pad_macho_sobresale": RIB_OUT + PAD_T,
            "pad_hembra_rehundido": GROOVE_DEPTH - BACK_PLATE_T - PAD_T,
            "nota": "pad macho llega a 1,4 del plano de cara; pad hembra "
                    "está a 1,4 tras el plano (fondo 1,6 - acero 0,1 - pad 0,1): "
                    "tocan justo cuando las caras tocan, compresión nominal 0",
        },
        "contactos": {
            "ancho_pad_mm": TRACK_W, "ancho_gnd_mm": TRACK_W * 1.2,
            "paso_mm": TRACK_PITCH,
            "separacion_entre_pads_mm": round(TRACK_PITCH - TRACK_W, 2),
            "separacion_junto_gnd_mm": round(
                TRACK_PITCH - (TRACK_W * 1.2 + TRACK_W) / 2, 2),
            "desplazamiento_lateral_max_por_holgura_mm": GROOVE_CLEAR,
            "solape_minimo_pad_mm": TRACK_W - GROOVE_CLEAR,
            "margen_anticorto_mm": round(
                TRACK_PITCH - (TRACK_W * 1.2 + TRACK_W) / 2 - GROOVE_CLEAR, 2),
        },
        "esquinas": {
            "semilado_cara_plana_mm": flat_half,
            "iman_llega_a_mm": MAG_OFF + MAG_D / 2,
            "acero_llega_a_mm": MAG_OFF + STEEL_D / 2,
            "exceso_iman_sobre_plano_mm": MAG_OFF + MAG_D / 2 - flat_half,
            "exceso_acero_sobre_plano_mm": MAG_OFF + STEEL_D / 2 - flat_half,
            "offset_max_para_no_asomar_iman_mm": flat_half - MAG_D / 2,
            "offset_max_para_no_asomar_acero_mm": flat_half - STEEL_D / 2,
            "solape_acero_con_boca_ranura_mm": round(
                (RIB_LEN / 2 + GROOVE_CLEAR) - (MAG_OFF - STEEL_D / 2), 2),
            "solape_iman_con_nervio_en_planta_mm": round(
                RIB_LEN / 2 - (MAG_OFF - MAG_D / 2), 2),
        },
        "juego_angular": {
            "yaw_en_planta_grados": round(math.degrees(
                2 * GROOVE_CLEAR / RIB_LEN), 2),
            "balanceo_antes_de_atacar_grados": round(math.degrees(
                math.atan(GROOVE_CLEAR / RIB_OUT)), 1),
        },
        "interior": {
            "cavidad_semilado_mm": PIXEL / 2 - WALL,
            "pcb_semilado_mm": PCB / 2,
            "fondo_ranura_vs_pcb_mm": (PIXEL / 2 - GROOVE_DEPTH) - PCB / 2,
            "fondo_ranura_vs_cavidad_mm": (PIXEL / 2 - GROOVE_DEPTH)
                                         - (PIXEL / 2 - WALL),
            "bolsillo_iman_profundidad_mm": 2.0,
            "bolsillo_iman_vs_cavidad_mm": 2.0 - WALL,
        },
    }

    # Tolerancia de impresión: holgura efectiva si cada pieza se desvía e.
    out["tolerancias_impresion"] = {
        f"error_por_pieza_{e}mm": {
            "holgura_lateral_restante_mm": round(GROOVE_CLEAR - 2 * e, 2),
            "veredicto": ("entra" if GROOVE_CLEAR - 2 * e > 0.03 else
                          "justo/atasca" if GROOVE_CLEAR - 2 * e > -0.03
                          else "interferencia")}
        for e in (0.05, 0.1, 0.15, 0.2)}

    # --- fuerza, pelado, voladizo ---
    mag = magnet_force()
    out["imanes"] = mag
    f_iface = mag["escenarios"]["placa modelo Ø3,4x0,25 (est. alta)"][
        "interfaz_2_imanes_N"]
    f_iface_low = mag["escenarios"]["placa modelo Ø3,4x0,25 (est. baja)"][
        "interfaz_2_imanes_N"]
    # Peso esclavo rígido estimado (ver bloque peso): usar 5 g nominal.
    w_pixel = 0.005 * G
    cantilever = {}
    for n in (1, 2, 3, 4, 5):
        # momento en la primera interfaz de una fila horizontal en voladizo
        moment = sum(w_pixel * (10 + 20 * i) for i in range(n))  # N·mm
        cantilever[f"{n}_piezas"] = {
            "momento_Nmm": round(moment, 2),
            "momento_resistente_est_alta_Nmm": round(f_iface * RIB_Z, 2),
            "momento_resistente_est_baja_Nmm": round(f_iface_low * RIB_Z, 2),
        }
    out["pelado_y_voladizo"] = {
        "peso_pixel_supuesto_g": 5,
        "fuerza_en_borde_superior_para_pelar_N": {
            "est_baja": round(f_iface_low * RIB_Z / SLAVE_H, 2),
            "est_alta": round(f_iface * RIB_Z / SLAVE_H, 2),
            "nota": "palanca: imanes a z=3,5, tiro en z=7, giro sobre z=0; "
                    "sin contar el ataque mecánico del nervio"},
        "fila_en_voladizo": cantilever,
        "bateria_17g_en_extremo_de_fila_de_2": {
            "momento_Nmm": round(w_pixel * 10 + 0.017 * G * 30, 2)},
        "cizalla": "el nervio en la ranura da tope mecánico tras 0,2 mm de "
                   "juego: área de apoyo lateral 3x1,3 mm y vertical "
                   "14x1,3 mm; la cizalla deja de depender de fricción "
                   "magnética (que sola sería ~20% de la tracción)",
    }

    # --- peso ---
    shell_vol = out.get("sondas_interseccion", {}).get(
        "carcasa-esclavo", {}).get("volumen_mm3")
    solid_vol = out.get("sondas_interseccion", {}).get(
        "pixel-rigido", {}).get("volumen_mm3")
    magnet_g = math.pi * 1.5 ** 2 * 2 * 7.5 / 1000
    steel_disc_g = math.pi * 1.7 ** 2 * STEEL_T * 7.85 / 1000
    back_plate_g = RIB_LEN * RIB_H * 0.1 * 7.85 / 1000
    diffuser_g = (DIFFUSER ** 2 - (4 - math.pi) * 2.0 ** 2) * 1.0 * 1.2 / 1000
    pcb_g = PCB ** 2 * 1.0 * 1.85 / 1000
    out["peso"] = {
        "volumen_pixel_rigido_macizo_mm3": solid_vol,
        "peso_si_se_imprime_macizo_PLA_g": (
            round(solid_vol * 1.24 / 1000, 2) if solid_vol else None),
        "volumen_carcasa_esclavo_CAD_mm3": shell_vol,
        "carcasa_PLA_maciza_g": (
            round(shell_vol * 1.24 / 1000, 2) if shell_vol else None),
        "carcasa_PETG_relleno_parcial_g": (
            [round(shell_vol * 0.85 / 1000, 2),
             round(shell_vol * 1.10 / 1000, 2)] if shell_vol else None),
        "iman_Ø3x2_g": round(magnet_g, 3),
        "4_imanes_g": round(4 * magnet_g, 2),
        "4_discos_acero_g": round(4 * steel_disc_g, 3),
        "2_chapas_fondo_ranura_g": round(2 * back_plate_g, 3),
        "difusor_15,5x15,5x1_g": round(diffuser_g, 2),
        "pcb_16,8x16,8x1_FR4_g": round(pcb_g, 2),
        "presupuesto_esclavo_rigido_g": {
            "carcasa": "0,9-1,3 (carcasa esclavo CAD 766 mm3 = 0,95 g PLA; "
                       "la rígida añade nervios/bosses)",
            "pcb_y_componentes": "0,9-1,5",
            "imanes_acero_contactos": "0,6-0,9",
            "difusor_electrodo": "0,3-0,4",
            "tornillos_adhesivo_margen": "0,3-0,8",
            "total": "≈2,9-4,7 g (frente a 5-9 g del diseño simétrico "
                     "con 8 imanes Ø4x2)",
        },
    }

    Path(args.json).write_text(json.dumps(out, indent=2, ensure_ascii=False))
    print(json.dumps(out, indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    sys.exit(main())
