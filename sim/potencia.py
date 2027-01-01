#!/usr/bin/env python3
"""Modelo eléctrico/de potencia de TacMag (validacion software, frente 2).

Sin dependencias (solo stdlib). No usa ngspice (no esta instalado y no se
instala nada en el sistema): resuelve la red de alimentacion por analisis
nodal líneal y la realimentacion por datos con un modelo de diodo ESD
iterativo. Todo supuesto esta en la clase Supuestos y en
docs/historia/validacion-electrica.md.

Uso:
    python3 sim/potencia.py              # tablas markdown completas
    python3 sim/potencia.py --selftest   # comprobaciones analíticas
    python3 sim/potencia.py --json       # resultados clave en JSON

Topologia modelada
------------------
Borde entre piezas:  +  GND  D  GND  +   (orden adoptado 2026-12-30;
sustituye a + D GND D +, que duplicaba '+' pero no GND)
  * dos contactos '+' en paralelo  -> Rc/2 si comparten bien
  * dos contactos GND en paralelo  -> Rc/2; cada uno lleva I_borde/2
  * UN contacto D central (datos, no potencia): se pierde la
    redundancia/par diferencial del segundo D, pero el phantom por
    datos queda acotado a 4 líneas (1 por borde), no 8.
  * Palíndromo: al girar 180° la posición i se enfrenta a la 6-i:
    + con +, GND con GND, D consigo mismo (ver ORDEN_CONTACTOS y
    selftest). Lo mismo al enfrentar dos bordes en espejo.
Cada pixel es una carga de corriente constante I_pixel sobre el rail de
5 V (peor caso: el LED real consume menos al caer la tensión; el LDO de
3,3 V si es carga de corriente casi constante). Entre pixeles vecinos hay
una resistencia de borde R_borde = Rc + R_pista_lazo (antes 1.5*Rc +
R_pista_lazo: -29 % a Rc=100 mohm, 0,17 -> 0,12 ohm).
Las fuentes son nodos a tensión fija (5,0 V); su límite de corriente y su
resistencia interna se evaluan aparte (secciones de brillo y cortos).
"""
from __future__ import annotations

import argparse
import json
import math
import sys
from dataclasses import dataclass, field


AVISO_PISTAS = (
    "La resistencia de las pistas se basa en trayectos de 20 mm. "
    "Para el formato de 25 mm queda pendiente recalcular el lazo y el bus "
    "de la barra según el trazado real de cobre."
)


# ---------------------------------------------------------------- supuestos
@dataclass
class Supuestos:
    v_bus: float = 5.0            # V, rail entre piezas
    v_min_diseno: float = 4.2     # V minimos en el pixel mas lejano (LED ok)
    v_min_degradado: float = 4.0  # V, azul WS2812B ya flojo / color corrido
    # Consumo por pixel: I(b) = i_base + b * i_led_blanco_max
    i_base: float = 0.002         # A: base dormida objetivo ~2 mA (WFI eco 16 MHz 1,64 mA datasheet + ráfagas + LDO/guardas ~0,27; antes 15 mA sin dormir)
    i_led_max: float = 0.036      # A: WS2812B-V6 blanco máximo (3 x 12 mA, docs/actual/leds.md); antes 0,060
    brillo_tipico_frac: float = 96/255  # límite firmware por defecto
    i_tipico: float = 0.002 + (96/255)*0.036  # A: base dormida + LED V6 a 96/255 = 15,6 mA
    # Hipótesis anterior, pendiente de recalcular para el formato de 25 mm.
    r_pista_lazo: float = 0.020   # ohm por salto: 10 mohm por rail (pista
                                  # 20 mm x 1 mm x 35 um ~ 10 mohm)
    # Límites de diseño propuestos (a confirmar con el contacto real)
    i_contacto_diseno: float = 0.5   # A por contacto individual (GND manda)
    i_contacto_abs: float = 1.0      # A por contacto, techo a no superar
    # Baterías por formato (celdas reales, docs/actual/modulos.md): 1x1 ~180 mAh,
    # 2x1 estándar propuesta 650 mAh, barra 1x9 4x802040 = 2600 mAh
    bat_mah: dict = field(default_factory=lambda: {"1x1": 180, "2x1": 650, "barra": 2600})
    bat_v_nom: float = 3.7
    bat_dod: float = 0.85         # profundidad de descarga útil
    boost_eff: float = 0.88       # eficiencia boost 3,7->5 V
    bat_i_max: dict = field(default_factory=lambda: {"1x1": 0.12, "2x1": 1.0, "barra": 2.5})  # A salida 5V; 1x1 manda celda 1C, 2x1 boost (celda sufre >1C), barra boost
    # Hipótesis histórica de barra 1x9 (2x18 cm), también pendiente de recalcular.
    # resistencia de lazo del bus interno entre segmentos vecinos de
    # 2 cm. Con vertidos de cobre de ~4 mm x 35 um por rail salen
    # ~2,4 mohm/rail y segmento -> ~5 mohm de lazo; vertido mas ancho
    # o cobre de 70 um lo baja a ~1-2 mohm. Alimentar el bus desde el
    # segmento central reparte mejor que desde un extremo.
    r_bus_barra_segmento: float = 0.005  # ohm de lazo entre segmentos
    # Densidad volumetrica de una celda pouch pequena (supuesto para
    # estimar capacidad por geometria; escalar si la celda real difiere)
    densidad_celda_wh_cm3: tuple = (0.45, 0.55)
    # Termica de contacto: resistencia termica contacto->ambiente (estimada)
    rth_contacto: tuple = (50, 100, 200)  # K/W
    # Datos / realimentacion. Valores ADOPTADOS con el orden nuevo:
    # pull-up 10 kohm (lado MCU del aislamiento) + serie 1 kohm por
    # lado (lado contacto). Los antiguos 4,7 kohm/220 ohm se pasan
    # explícitos en las tablas comparativas.
    v_logica: float = 3.3
    r_pullup: float = 10000.0     # ohm por línea D
    r_serie_datos: float = 1000.0  # ohm por lado
    vf_esd: float = 0.5           # V, diodo ESD pin->rail 3,3 V (0,3-0,7)
    # Aislamiento power-off en cada D (interruptor bilateral cuádruple
    # con Ioff especificada, p. ej. familia 74LVC4066; verificar Ioff
    # y Ron en el datasheet de la pieza elegida antes de PCB).
    ioff_por_linea_tip: float = 1e-6    # A, fuga típica supuesta/línea
    ioff_por_linea_max: float = 10e-6   # A, peor caso supuesto/línea
    r_bleed_rail33: float = 22000.0     # ohm, sangrado del rail 3,3 V
                                        # (150 uA en funcionamiento)
    v_supervisor: float = 2.93    # V, umbral supervisor sobre rail 3,3 V
    # Cortos
    r_fuente_usb: float = 0.20    # ohm: cable+conector+fuente (0,1-0,3)

    @property
    def i_blanco_max(self) -> float:
        return self.i_base + self.i_led_max

    def i_pixel(self, brillo: float) -> float:
        """Corriente por pixel con escala global de brillo b en [0,1],
        patron peor caso: todos los pixeles en blanco a ese brillo."""
        return self.i_base + brillo * self.i_led_max

    @property
    def brillo_de_i_tipico(self) -> float:
        return (self.i_tipico - self.i_base) / self.i_led_max


S = Supuestos()
RC_SWEEP = [0.010, 0.050, 0.100, 0.250, 0.500, 1.000]  # ohm por contacto


ORDEN_CONTACTOS = ("+", "GND", "D", "GND", "+")


def contactos_enfrentados(orden=ORDEN_CONTACTOS) -> list:
    """Parejas que se tocan al enfrentar dos bordes (uno girado 180° /
    en espejo): la posición i de un borde toca la 4-i del otro."""
    return [(orden[i], orden[len(orden) - 1 - i])
            for i in range(len(orden))]


def r_borde(rc: float, un_solo_mas: bool = False) -> float:
    """Resistencia de lazo de un borde + GND D GND +: '+' y GND
    duplicados en paralelo (Rc/2 cada rail). un_solo_mas modela un
    contacto '+' que no toca (flexión/suciedad): ese rail pasa a Rc;
    el mismo razonamiento vale para un GND que no toca."""
    r_mas = rc if un_solo_mas else rc / 2.0
    return r_mas + rc / 2.0 + S.r_pista_lazo


def r_borde_antiguo(rc: float) -> float:
    """Lazo del orden anterior + D GND D + (GND único): 1.5*Rc + pista.
    Solo para comparar; a Rc=100 mohm, 0,17 frente a 0,12 ohm (-29 %)."""
    return 1.5 * rc + S.r_pista_lazo


# ------------------------------------------------------------ solver nodal
def solve_línear(a: list[list[float]], b: list[float]) -> list[float]:
    """Gauss con pivoteo parcial (n <= ~100, sobra)."""
    n = len(b)
    m = [row[:] + [b[i]] for i, row in enumerate(a)]
    for col in range(n):
        piv = max(range(col, n), key=lambda r: abs(m[r][col]))
        if abs(m[piv][col]) < 1e-15:
            raise ValueError("matriz singular (fragmento sin fuente?)")
        m[col], m[piv] = m[piv], m[col]
        for r in range(n):
            if r != col and m[r][col] != 0.0:
                f = m[r][col] / m[col][col]
                for c in range(col, n + 1):
                    m[r][c] -= f * m[col][c]
    return [m[i][n] / m[i][i] for i in range(n)]


@dataclass
class ResultadoRed:
    n_pixeles: int
    i_total: float
    v_min: float
    v_max: float
    i_borde_max: float        # corriente total por el borde mas cargado
    i_gnd_max: float          # por cada contacto GND (= i_borde/2)
    i_mas_max: float          # por cada contacto '+' si comparten 50/50
    p_contacto_gnd_max: float  # W en el contacto GND mas cargado (I/2)^2*Rc
    i_por_fuente: list = field(default_factory=list)  # A que entrega cada fuente


def red_grid(filas: int, cols: int, fuentes: list[tuple[int, int]],
             i_pixel: float, rc: float) -> ResultadoRed:
    """Malla filas x cols, carga i_pixel por celda, fuentes a v_bus en las
    celdas dadas (la fuente alimenta esa celda y la malla desde ahi).
    Devuelve tensiónes y corriente del borde mas cargado."""
    n = filas * cols
    idx = lambda r, c: r * cols + c
    g = 1.0 / r_borde(rc)
    a = [[0.0] * n for _ in range(n)]
    b = [-i_pixel] * n  # KCL: suma g*(Vi-Vj) = -I_carga  (con signo)
    # En realidad: sum_j g*(Vi - Vj) + I_carga = 0 -> sum g*Vi - g*Vj = -I
    for r in range(filas):
        for c in range(cols):
            i = idx(r, c)
            for dr, dc in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                r2, c2 = r + dr, c + dc
                if 0 <= r2 < filas and 0 <= c2 < cols:
                    a[i][i] += g
                    a[i][idx(r2, c2)] -= g
    for (r, c) in fuentes:  # nodo Dirichlet: V = v_bus
        i = idx(r, c)
        a[i] = [0.0] * n
        a[i][i] = 1.0
        b[i] = S.v_bus
    v = solve_línear(a, b)
    i_borde_max = 0.0
    for r in range(filas):
        for c in range(cols):
            for dr, dc in ((1, 0), (0, 1)):
                r2, c2 = r + dr, c + dc
                if 0 <= r2 < filas and 0 <= c2 < cols:
                    i_borde = abs(v[idx(r, c)] - v[idx(r2, c2)]) * g
                    i_borde_max = max(i_borde_max, i_borde)
    i_fuentes = []
    for (r, c) in fuentes:  # KCL en el nodo fuente
        i_src = i_pixel
        for dr, dc in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            r2, c2 = r + dr, c + dc
            if 0 <= r2 < filas and 0 <= c2 < cols:
                i_src += (v[idx(r, c)] - v[idx(r2, c2)]) * g
        i_fuentes.append(i_src)
    return ResultadoRed(
        n_pixeles=n, i_total=n * i_pixel, v_min=min(v), v_max=max(v),
        i_por_fuente=i_fuentes,
        i_borde_max=i_borde_max, i_gnd_max=i_borde_max / 2.0,
        i_mas_max=i_borde_max / 2.0,
        p_contacto_gnd_max=(i_borde_max / 2.0) ** 2 * rc)


def cadena(n: int, i_pixel: float, rc: float) -> ResultadoRed:
    """Cadena 1xN con fuente en un extremo (caso peor de caída)."""
    return red_grid(1, n, [(0, 0)], i_pixel, rc)


def cadena_caída_analítica(n: int, i_pixel: float, rc: float) -> float:
    """Caída hasta el ultimo pixel: el borde k lleva (n-k)*I.
    Suma_{k=1}^{n-1} (n-k) = n(n-1)/2  ->  dV = R_borde * I * n(n-1)/2."""
    return r_borde(rc) * i_pixel * n * (n - 1) / 2.0


# ------------------------------------------- barra bateria 1x9 (propuesta)
@dataclass
class ResultadoBarra:
    n_pixeles: int
    i_total: float
    v_min: float                    # pixel mas lejano (peor tension)
    i_borde_pixel_max: float        # peor borde entre pixeles
    i_inyeccion_borde_max: float    # peor borde barra->pixel
    i_inyeccion_segmento: list = field(default_factory=list)  # por barra/segmento
    i_por_barra: list = field(default_factory=list)           # A que da cada barra
    i_bus_max: float = 0.0          # peor corriente interna del bus de la barra


def barra_lateral(filas: int, cols: int, lado: str, desplazamiento: int = 0,
                  n_segmentos: int = 9) -> list:
    """Barra de n_segmentos pegada a un lado de la malla. El segmento i
    toca el pixel de indice desplazamiento+i a lo largo de ese lado;
    los segmentos fuera de rango quedan en voladizo (no tocan nada,
    inyectan 0). desplazamiento=-3 centra una barra de 9 sobre un 3x3;
    desplazamiento=0 sobre un 8x8 deja 1 segmento en voladizo."""
    barra = []
    for i in range(n_segmentos):
        k = desplazamiento + i
        seg = []
        if lado == "sur" and 0 <= k < cols:
            seg = [(filas - 1, k)]
        elif lado == "norte" and 0 <= k < cols:
            seg = [(0, k)]
        elif lado == "oeste" and 0 <= k < filas:
            seg = [(k, 0)]
        elif lado == "este" and 0 <= k < filas:
            seg = [(k, cols - 1)]
        barra.append(seg)
    return barra


def barra_cruzando(filas: int, cols: int, entre_filas: int,
                   n_segmentos: int = 9) -> list:
    """Barra horizontal insertada entre las filas entre_filas y
    entre_filas+1: cada segmento toca el pixel de arriba y el de abajo
    (parte la pantalla en dos mitades separadas por la barra)."""
    barra = []
    for i in range(n_segmentos):
        barra.append([(entre_filas, i), (entre_filas + 1, i)]
                     if i < cols else [])
    return barra


def red_con_barras(filas: int, cols: int, barras: list, i_pixel: float,
                   rc: float, r_bus: float = None,
                   alimentacion: str = "centro") -> ResultadoBarra:
    """Malla alimentada por barras laterales/cruzando. Cada barra es
    una lista de segmentos y cada segmento una lista de pixeles que
    toca (0 en voladizo, 1 lateral, 2 cruzando). Dentro de la barra
    los segmentos se unen por el bus interno (r_bus de lazo por
    segmento); el boost alimenta un segmento (el central por defecto,
    o el primero con alimentacion="extremo") a v_bus. El limite de
    corriente del boost/celda se evalua aparte: aqui la fuente es
    ideal en tension, como en red_grid."""
    r_bus = S.r_bus_barra_segmento if r_bus is None else r_bus
    n_pix = filas * cols
    idx = lambda r, c: r * cols + c
    seg_idx = {}
    n = n_pix
    for bi, barra in enumerate(barras):
        for si in range(len(barra)):
            seg_idx[(bi, si)] = n
            n += 1
    g = 1.0 / r_borde(rc)
    g_bus = 1.0 / r_bus
    a = [[0.0] * n for _ in range(n)]
    b = [0.0] * n
    for i in range(n_pix):
        b[i] = -i_pixel

    def unir(i, j, gg):
        a[i][i] += gg
        a[j][j] += gg
        a[i][j] -= gg
        a[j][i] -= gg

    for r in range(filas):
        for c in range(cols):
            for dr, dc in ((1, 0), (0, 1)):
                r2, c2 = r + dr, c + dc
                if r2 < filas and c2 < cols:
                    unir(idx(r, c), idx(r2, c2), g)
    for bi, barra in enumerate(barras):
        for si, seg in enumerate(barra):
            s = seg_idx[(bi, si)]
            for (r, c) in seg:
                unir(s, idx(r, c), g)
            if si + 1 < len(barra):
                unir(s, seg_idx[(bi, si + 1)], g_bus)
    feeds = []
    for bi, barra in enumerate(barras):
        si = len(barra) // 2 if alimentacion == "centro" else 0
        s = seg_idx[(bi, si)]
        feeds.append((bi, si, s))
        a[s] = [0.0] * n
        a[s][s] = 1.0
        b[s] = S.v_bus
    v = solve_línear(a, b)
    i_borde_max = 0.0
    for r in range(filas):
        for c in range(cols):
            for dr, dc in ((1, 0), (0, 1)):
                r2, c2 = r + dr, c + dc
                if r2 < filas and c2 < cols:
                    i_borde_max = max(i_borde_max,
                                      abs(v[idx(r, c)] - v[idx(r2, c2)]) * g)
    i_iny_borde_max = 0.0
    i_iny_segmento = []
    for bi, barra in enumerate(barras):
        fila = []
        for si, seg in enumerate(barra):
            s = seg_idx[(bi, si)]
            total = 0.0
            for (r, c) in seg:
                i_iny = (v[s] - v[idx(r, c)]) * g
                total += i_iny
                i_iny_borde_max = max(i_iny_borde_max, i_iny)
            fila.append(total)
        i_iny_segmento.append(fila)
    i_bus_max = 0.0
    for bi, barra in enumerate(barras):
        for si in range(len(barra) - 1):
            i_bus_max = max(i_bus_max, abs(v[seg_idx[(bi, si)]]
                                           - v[seg_idx[(bi, si + 1)]]) * g_bus)
    i_por_barra = []
    for bi, si, s in feeds:  # KCL en el nodo donde entra el boost
        total = sum((v[s] - v[idx(r, c)]) * g for (r, c) in barras[bi][si])
        for sj in (si - 1, si + 1):
            if 0 <= sj < len(barras[bi]):
                total += (v[s] - v[seg_idx[(bi, sj)]]) * g_bus
        i_por_barra.append(total)
    return ResultadoBarra(
        n_pixeles=n_pix, i_total=n_pix * i_pixel,
        v_min=min(v[:n_pix]), i_borde_pixel_max=i_borde_max,
        i_inyeccion_borde_max=i_iny_borde_max,
        i_inyeccion_segmento=i_iny_segmento, i_por_barra=i_por_barra,
        i_bus_max=i_bus_max)


def capacidad_celda_wh(largo_mm: float, ancho_mm: float, grueso_mm: float,
                       densidad_wh_cm3: float) -> float:
    """Wh nominales de una celda pouch por su volumen exterior."""
    return largo_mm * ancho_mm * grueso_mm / 1000.0 * densidad_wh_cm3


def autonomia_wh_h(wh_util: float, n_pixeles: int, i_pixel: float) -> float:
    return wh_util / (S.v_bus * n_pixeles * i_pixel)


# ------------------------------------------------------------- brillo max
@dataclass
class LimiteBrillo:
    brillo: float
    factor_limitante: str
    i_total: float


def brillo_maximo(filas: int, cols: int, fuentes: list[tuple[int, int]],
                  rc: float, i_fuente_max: float) -> LimiteBrillo:
    """Maxima escala de brillo (todos en blanco) que cumple a la vez:
    corriente de fuente, V_min >= v_min_diseno e I por contacto
    (I_borde/2 en '+' y en GND) <= i_contacto_diseno.
    Todo es líneal en I_pixel, asi que se resuelve por escalado."""
    n = filas * cols
    # Con I_pixel = 1 A de referencia medimos coeficientes líneales.
    ref = red_grid(filas, cols, fuentes, 1.0, rc)
    dv_por_a = (S.v_bus - ref.v_min)          # V de caída por A/pixel
    iborde_por_a = ref.i_borde_max            # A de borde por A/pixel
    límites = {
        "fuente": i_fuente_max / n,
        "caída_tensión": (S.v_bus - S.v_min_diseno) / dv_por_a if dv_por_a > 0 else 9e9,
        "contacto": 2.0 * S.i_contacto_diseno / iborde_por_a if iborde_por_a > 0 else 9e9,
    }
    factor = min(límites, key=límites.get)
    i_px_max = límites[factor]
    brillo = (i_px_max - S.i_base) / S.i_led_max
    return LimiteBrillo(brillo=max(0.0, min(1.0, brillo)),
                        factor_limitante=factor if brillo < 1.0 else "ninguno (100%)",
                        i_total=n * S.i_pixel(max(0.0, min(1.0, brillo))))


# --------------------------------------------------------------- autonomia
def autonomia_h(n_pixeles: int, i_pixel: float, n_baterias: int,
                mah: int = 650) -> float:
    wh_útil = n_baterias * (mah / 1000.0) * S.bat_v_nom * S.bat_dod * S.boost_eff
    return wh_útil / (S.v_bus * n_pixeles * i_pixel)


# --------------------------------------------------------- realimentacion
def phantom(n_líneas_d: int, r_carga_rail: float,
            r_pullup: float | None = None, r_serie: float | None = None,
            vf: float = None) -> tuple[float, float]:
    """Pixel/fragmento SIN energía unido por n_líneas_d líneas de datos a
    vecinos encendidos. Cada línea: pull-up a 3,3 V en el vecino, serie en
    cada lado, diodo ESD del pin al rail 3,3 V apagado. El rail apagado
    tiene una carga equivalente r_carga_rail (MCU dormido/leakage: 10k;
    MCU intentando arrancar: ~1k; MCU activo: ~220 ohm).
    Devuelve (V_rail_fantasma, I_inyección_por_pin)."""
    r_pullup = S.r_pullup if r_pullup is None else r_pullup
    r_serie = S.r_serie_datos if r_serie is None else r_serie
    vf = S.vf_esd if vf is None else vf
    r_línea = r_pullup + 2 * r_serie
    # V_rail = n * (Vlog - vf - V_rail)/r_línea * r_carga  (líneal a vf fijo)
    # -> V_rail = (n*(Vlog-vf)/r_línea) / (n/r_línea + 1/r_carga)
    v_rail = (n_líneas_d * (S.v_logica - vf) / r_línea) / \
             (n_líneas_d / r_línea + 1.0 / r_carga_rail)
    v_rail = max(0.0, v_rail)
    i_pin = max(0.0, (S.v_logica - vf - v_rail) / r_línea)
    return v_rail, i_pin


def phantom_con_solucion(n_líneas_d: int, r_carga_rail: float,
                         ioff_por_linea: float = None,
                         r_bleed: float = None) -> tuple[float, float]:
    """Rail 3,3 V sin energía CON la solución adoptada: aislamiento
    power-off en cada D (OE = power-good, pull-down 100 kohm: apagado
    por defecto), pull-up de 10 kohm en el lado MCU del aislamiento
    (no inyecta desde el contacto), serie 1 kohm lado contacto,
    bleed de 22 kohm en el rail y supervisor de 2,93 V.

    La única inyección que queda es la fuga Ioff del interruptor,
    modelada como fuente de corriente n*Ioff sobre la carga del rail
    en paralelo con el bleed. Devuelve (V_rail, I_fuga_por_linea).
    Incluso con Ioff peor caso (10 uA/línea, 4 líneas, sin más carga
    que el bleed) el rail queda en 0,88 V: muy por debajo del umbral
    del supervisor (2,93 V) y del mínimo de funcionamiento del MCU;
    con Ioff típica (1 uA) y carga ligera de 10 kohm, ~0,03 V."""
    ioff = S.ioff_por_linea_tip if ioff_por_linea is None else ioff_por_linea
    r_bleed = S.r_bleed_rail33 if r_bleed is None else r_bleed
    r_eq = 1.0 / (1.0 / r_carga_rail + 1.0 / r_bleed)
    return n_líneas_d * ioff * r_eq, ioff


# ------------------------------------------------------------------ cortos
def corto(rc: float, r_extra: float, v: float = 5.0) -> float:
    """Corriente prospectiva de un corto +/GND: lazo = 2 contactos +
    pista + r_extra (fuente/cable/polyfuse/eFuse). Sin límite de fuente."""
    return v / (2 * rc + S.r_pista_lazo + r_extra)


# ------------------------------------------------------------------- tablas
def fmt(x: float, dec: int = 2) -> str:
    return f"{x:.{dec}f}".replace(".", ",")


def tabla_cadena() -> str:
    out = ["### Cadena 1xN, fuente en un extremo: tensión en el ultimo pixel",
           "",
           "| N | I/pixel | Rc=10mΩ | 50mΩ | 100mΩ | 250mΩ | 500mΩ | 1Ω | I borde 1º |",
           "|---:|---|---:|---:|---:|---:|---:|---:|---:|"]
    for n in (3, 5, 8, 16, 32):
        for nombre, i_px in (("típico 15,6mA", S.i_tipico),
                             ("blanco 38mA", S.i_blanco_max)):
            vs = [cadena(n, i_px, rc).v_min for rc in RC_SWEEP]
            out.append(f"| {n} | {nombre} | " +
                       " | ".join((fmt(v) + " V") if v >= 3.0 else "colapso"
                                  for v in vs) +
                       f" | {fmt((n-1)*i_px*1000,0)} mA |")
    return "\n".join(out)


def tabla_mallas() -> str:
    escenarios = [
        ("3x3 esquina", 3, 3, [(0, 0)]),
        ("3x3 centro", 3, 3, [(1, 1)]),
        ("5x5 esquina", 5, 5, [(0, 0)]),
        ("5x5 borde-centro", 5, 5, [(0, 2)]),
        ("5x5 centro", 5, 5, [(2, 2)]),
        ("5x5 2 baterías", 5, 5, [(0, 0), (4, 4)]),
        ("8x8 esquina", 8, 8, [(0, 0)]),
        ("8x8 centro", 8, 8, [(3, 3)]),
        ("8x8 4 baterías", 8, 8, [(1, 1), (1, 6), (6, 1), (6, 6)]),
    ]
    out = ["### Mallas: V_min e I del borde mas cargado (por contacto = I_borde/2)",
           "",
           "| Escenario | I/pixel | I total | Vmin Rc=50mΩ | Vmin 100mΩ | "
           "Vmin 250mΩ | I borde max | I por contacto (+ y GND) |",
           "|---|---|---:|---:|---:|---:|---:|---:|"]
    for nombre, f, c, fuentes in escenarios:
        for etq, i_px in (("15,6mA", S.i_tipico), ("38mA", S.i_blanco_max)):
            r50 = red_grid(f, c, fuentes, i_px, 0.050)
            r100 = red_grid(f, c, fuentes, i_px, 0.100)
            r250 = red_grid(f, c, fuentes, i_px, 0.250)
            out.append(
                f"| {nombre} | {etq} | {fmt(r50.i_total)} A | {fmt(r50.v_min)} V | "
                f"{fmt(r100.v_min)} V | {fmt(r250.v_min)} V | "
                f"{fmt(r50.i_borde_max)} A | {fmt(r50.i_mas_max)} A |")
    return "\n".join(out)


def tabla_brillo() -> str:
    escenarios = [
        ("3x3, USB 500mA, esquina", 3, 3, [(0, 0)], 0.5),
        ("3x3, 1 batería 1A, esquina", 3, 3, [(0, 0)], 1.0),
        ("5x5, USB 500mA, esquina", 5, 5, [(0, 0)], 0.5),
        ("5x5, cargador 2A, esquina", 5, 5, [(0, 0)], 2.0),
        ("5x5, 1 batería 1A, esquina", 5, 5, [(0, 0)], 1.0),
        ("5x5, 2 baterías, esquinas", 5, 5, [(0, 0), (4, 4)], 2.0),
        ("8x8, cargador 3A, esquina", 8, 8, [(0, 0)], 3.0),
        ("8x8, 4 baterías repartidas", 8, 8, [(1, 1), (1, 6), (6, 1), (6, 6)], 4.0),
        ("1x16, cargador 2A, extremo", 1, 16, [(0, 0)], 2.0),
        ("1x16, cargador 2A, centro", 1, 16, [(0, 8)], 2.0),
    ]
    out = ["### Límite global de brillo necesario (todos en blanco, Rc=100mΩ, "
           "Vmin>=4,2V, I/contacto<=0,5A)",
           "",
           "| Escenario | Brillo max | Limita | I total a ese brillo |",
           "|---|---:|---|---:|"]
    for nombre, f, c, fuentes, i_f in escenarios:
        r = brillo_maximo(f, c, fuentes, 0.100, i_f)
        out.append(f"| {nombre} | {fmt(r.brillo*100,0)} % | "
                   f"{r.factor_limitante} | {fmt(r.i_total)} A |")
    return "\n".join(out)


def tabla_autonomia() -> str:
    out = ["### Autonomía (batería 2x1 650mAh, útil ~1,80Wh tras "
           "DoD 85% y boost 88%)",
           "",
           "| Malla | LED apagado 2mA/px | Tipico 15,6mA/px | Blanco 38mA/px | "
           "Baterias |",
           "|---|---:|---:|---:|---:|"]
    for (f, c) in ((1, 1), (3, 3), (5, 5), (8, 8)):
        for nb in (1, 2, 4):
            if f == 3 and nb == 4:
                continue
            hs = [autonomia_h(f * c, i, nb)
                  for i in (S.i_base, S.i_tipico, S.i_blanco_max)]
            out.append(f"| {f}x{c} ({f*c} px) | " +
                       " | ".join(fmt(h) + " h" for h in hs) + f" | {nb} |")
    return "\n".join(out)


def tabla_barra_1x9() -> str:
    """Propuesta en evaluacion (2026-12-30, no decidida): bateria barra
    1x9 (2x18 cm) frente a modulos 1x1 repartidos. Ver docs/actual/modulos.md."""
    dens_lo, dens_hi = S.densidad_celda_wh_cm3
    out = ["### Barra bateria 1x9 (propuesta en evaluacion, no decidida)",
           "",
           f"Capacidad por geometria de celda pouch (densidad supuesta "
           f"{fmt(dens_lo)}-{fmt(dens_hi)} Wh/cm3; util = nominal x DoD "
           f"{fmt(S.bat_dod)} x boost {fmt(S.boost_eff)}):",
           "",
           "| Celda | Volumen | Wh nominal | mAh (3,7V) | Wh util | "
           "Equiv. baterías 2x1 (1,80Wh util) |",
           "|---|---:|---:|---:|---:|---:|"]
    celdas = [("1x1, celda CAD 16x14x6 mm", (16, 14, 6)),
              ("Barra 12mm conservadora, celda 150x14x6,5 mm", (150, 14, 6.5)),
              ("Barra 12mm optimizada, celda 165x15x8 mm", (165, 15, 8)),
              ("Barra gruesa 16mm, celda 165x15x11 mm", (165, 15, 11))]
    for nombre, (largo, ancho, grueso) in celdas:
        vol = largo * ancho * grueso / 1000.0
        wh_lo = capacidad_celda_wh(largo, ancho, grueso, dens_lo)
        wh_hi = capacidad_celda_wh(largo, ancho, grueso, dens_hi)
        util = S.bat_dod * S.boost_eff
        out.append(
            f"| {nombre} | {fmt(vol,1)} cm3 | {fmt(wh_lo,1)}-{fmt(wh_hi,1)} | "
            f"{fmt(wh_lo/3.7*1000,0)}-{fmt(wh_hi/3.7*1000,0)} | "
            f"{fmt(wh_lo*util,1)}-{fmt(wh_hi*util,1)} | "
            f"{fmt(wh_lo*util/1.80,1)}-{fmt(wh_hi*util/1.80,1)} |")
    out += ["",
            "Inyeccion repartida (Rc=100mΩ, bus interno 5mΩ de lazo por "
            "segmento alimentado desde el centro; por contacto GND = "
            "I_borde/2 con el orden + GND D GND +, o I_borde entera si "
            "hubiera un solo GND):",
            "",
            "| Escenario | I/pixel | I total | Vmin | I inyeccion "
            "borde peor | I por contacto GND (2 GND / 1 GND) | "
            "I borde pixel-pixel peor | A por barra |",
            "|---|---|---:|---:|---:|---:|---:|---:|"]
    escenarios = [
        ("3x3, 1 barra lateral centrada (3 seg. tocan)", 3, 3,
         [barra_lateral(3, 3, "sur", -3)]),
        ("3x3, 1 bateria 1x1 lateral (1 borde)", 3, 3, [[[(2, 1)]]]),
        ("5x5, 1 barra lateral (5 seg. tocan)", 5, 5,
         [barra_lateral(5, 5, "sur", -2)]),
        ("8x8, 1 barra en un lado (8 seg. + 1 voladizo)", 8, 8,
         [barra_lateral(8, 8, "sur", 0)]),
        ("8x8, 2 barras en lados opuestos", 8, 8,
         [barra_lateral(8, 8, "sur", 0), barra_lateral(8, 8, "norte", 0)]),
        ("8x8, 1 barra cruzando entre filas 4/5 (parte la pantalla)",
         8, 8, [barra_cruzando(8, 8, 3)]),
        ("8x8, 4 baterias 1x1 laterales (1 por lado)", 8, 8,
         [[[(7, 3)]], [[(0, 4)]], [[(3, 0)]], [[(4, 7)]]]),
    ]
    for nombre, f, c, barras in escenarios:
        for etq, i_px in (("15,6mA", S.i_tipico), ("38mA", S.i_blanco_max)):
            r = red_con_barras(f, c, barras, i_px, 0.100)
            out.append(
                f"| {nombre} | {etq} | {fmt(r.i_total)} A | {fmt(r.v_min)} V | "
                f"{fmt(r.i_inyeccion_borde_max)} A | "
                f"{fmt(r.i_inyeccion_borde_max/2)} / "
                f"{fmt(r.i_inyeccion_borde_max)} A | "
                f"{fmt(r.i_borde_pixel_max)} A | " +
                "/".join(fmt(x) for x in r.i_por_barra) + " |")
    out += ["",
            "Autonomia con Wh utiles (barra optimizada ~7,4Wh utiles, "
            "punto medio del rango de arriba; el blanco de 8x8 con 1 "
            "barra exige 2,43A de su boost, ver texto en modulos.md):",
            "",
            "| Fuente | Wh util | 3x3 tipico/blanco | 5x5 tipico/blanco | "
            "8x8 tipico/blanco |",
            "|---|---:|---:|---:|---:|"]
    for nombre, wh in (("1 batería 1x1 real (~180mAh)", 0.50),
                       ("1 batería 2x1 estándar", 1.80),
                       ("2 baterías 2x1", 3.60),
                       ("4 baterías 2x1", 7.20),
                       ("1 barra conservadora (~5,0Wh)", 5.0),
                       ("1 barra optimizada (~7,4Wh)", 7.4),
                       ("2 barras optimizadas", 14.8)):
        celdas_aut = []
        for n in (9, 25, 64):
            celdas_aut.append(
                f"{fmt(autonomia_wh_h(wh, n, S.i_tipico))} / "
                f"{fmt(autonomia_wh_h(wh, n, S.i_blanco_max))} h")
        out.append(f"| {nombre} | {fmt(wh,1)} | " +
                   " | ".join(celdas_aut) + " |")
    return "\n".join(out)


def presupuesto_usb_ma(filas, cols, fuentes, rc=0.1):
    """Presupuesto con una sola fuente activa. Entradas (fila, col, mA netos).
    Se evalúa cada ruta sin reparto garantizado y con un contacto por raíl
    en el acople de entrada. La salida de cada pasarela ya debe estar limitada.
    """
    n = filas * cols
    mejor = 0
    for fila, col, ma in fuentes:
        if not (0 <= fila < filas and 0 <= col < cols and ma >= 0):
            raise ValueError("fuente USB inválida")
        red = red_grid(filas, cols, [(fila, col)], 1/n, rc)
        # Ensayo a 1 A total. Añadir la resistencia de la entrada externa.
        caida = S.v_bus - red.v_min + S.r_fuente_usb + 2*rc + S.r_pista_lazo
        # Cota adicional del maestro en una cuadrícula completa. Contar
        # la entrada y el camino mínimo a la esquina más distante.
        saltos = 1 + max(fila, filas-1-fila) + max(col, cols-1-col)
        # 25 mΩ provisionales por lazo de pista para el formato de 25 mm.
        ruta = S.r_fuente_usb + saltos * (2*rc + 0.025)
        maximo = min(ma, 1000*S.i_contacto_diseno,
                     1000*(S.v_bus-S.v_min_diseno)/ruta,
                     1000*(S.v_bus-S.v_min_diseno)/caida)
        mejor = max(mejor, math.floor(maximo))
    return mejor


def tabla_clip_usb() -> str:
    """Clip USB de borde (propuesta Antonio 2026-12-30): pieza mínima
    solo-USB-C que inyecta 5 V por UN borde libre, sin ocupar celda.
    Cada clip se modela como barra de un segmento (red_con_barras):
    fuente ideal a v_bus tras un borde de acople. Su techo práctico
    es el borde: 2 contactos '+' y 2 GND a 0,5 A de diseño = 1 A por
    clip, y el fusible/limitador del clip debe fijarse ahí."""
    escenarios = [
        ("10x10, 1 clip esquina", 10, 10, [(0, 0)]),
        ("10x10, 1 clip centro de lado", 10, 10, [(9, 4)]),
        ("10x10, 2 clips centros lados opuestos", 10, 10, [(0, 4), (9, 5)]),
        ("10x10, 4 clips esquinas", 10, 10,
         [(0, 0), (0, 9), (9, 0), (9, 9)]),
        ("10x10, 4 clips centros de lado", 10, 10,
         [(0, 4), (9, 5), (4, 0), (5, 9)]),
        ("10x10, 6 clips perímetro", 10, 10,
         [(0, 0), (0, 9), (9, 0), (9, 9), (0, 4), (9, 5)]),
        ("1x100, 1 clip extremo", 1, 100, [(0, 0)]),
        ("1x100, 2 clips (px 26 y 76)", 1, 100, [(0, 25), (0, 75)]),
        ("1x100, 4 clips cada ~25 px", 1, 100,
         [(0, 12), (0, 38), (0, 62), (0, 88)]),
        ("1x100, 5 clips cada 20 px", 1, 100,
         [(0, 10), (0, 30), (0, 50), (0, 70), (0, 90)]),
        ("1x100, 10 clips cada 10 px", 1, 100,
         [(0, 5 + 10 * k) for k in range(10)]),
    ]
    out = ["### Clip pasivo histórico (fuentes ideales, sin límite activo, "
           "Rc=100mΩ, techo de diseño 1 A/clip)",
           "",
           "| Escenario | I/pixel | I total | Vmin | I borde pixel-pixel "
           "peor | A por clip (peor) |",
           "|---|---|---:|---:|---:|---:|"]
    for nombre, f, c, pos in escenarios:
        for etq, i_px in (("15,6mA", S.i_tipico), ("38mA", S.i_blanco_max)):
            r = red_con_barras(f, c, [[[p]] for p in pos], i_px, 0.100)
            vmin = fmt(r.v_min) + " V" if r.v_min >= 3.0 else "colapso"
            out.append(
                f"| {nombre} | {etq} | {fmt(r.i_total)} A | {vmin} | "
                f"{fmt(r.i_borde_pixel_max)} A | {fmt(max(r.i_por_barra))} A |")
    return "\n".join(out)


def tabla_termica() -> str:
    out = ["### Calentamiento de un contacto de potencia (P=I^2*Rc, dT=P*Rth)",
           "",
           "| I/contacto | Rc | P | dT Rth=50 | dT Rth=100 | dT Rth=200 K/W |",
           "|---:|---:|---:|---:|---:|---:|"]
    for i in (0.25, 0.5, 1.0, 1.6):
        for rc in (0.05, 0.10, 0.25, 0.50):
            p = i * i * rc
            dts = " | ".join(fmt(p * rth, 0) + " K" for rth in S.rth_contacto)
            out.append(f"| {fmt(i)} A | {fmt(rc*1000,0)} mΩ | {fmt(p*1000,0)} mW | {dts} |")
    return "\n".join(out)


def tabla_phantom() -> str:
    out = ["### Realimentacion por datos (phantom): rail 3,3V sin energía",
           "",
           "Escenario exacto: D (y GND) acoplan pero '+' no (acople "
           "parcial/inclinado, flexión, '+' sucio o abierto); si '+' "
           "acopla, el píxel recibe energía legítima por el bus y no "
           "hay phantom. Con el orden + GND D GND + hay 1 línea D por "
           "borde: máximo 4 líneas, no 8. Columnas: (a) valores "
           "antiguos 4,7kΩ/220Ω sin aislamiento, (b) valores adoptados "
           "10kΩ/1kΩ sin aislamiento, (c) solución completa "
           "(aislamiento power-off + bleed 22kΩ + supervisor 2,93V), "
           "Ioff típica 1µA/línea y peor caso 10µA/línea. Carga del "
           "rail: 10kΩ=dormido/fugas, 1kΩ=intentando arrancar, "
           "220Ω=MCU activo (~15mA, supuesto histórico).",
           "",
           "| Líneas D | Carga rail | (a) V_rail 4,7k/220 | (b) V_rail 10k/1k | "
           "(c) V_rail solución típ. | (c) V_rail solución peor caso |",
           "|---:|---:|---:|---:|---:|---:|"]
    for n in (1, 2, 4):
        for r_carga in (10000, 1000, 220):
            va, _ = phantom(n, r_carga, r_pullup=4700, r_serie=220)
            vb, _ = phantom(n, r_carga)
            vc, _ = phantom_con_solucion(n, r_carga)
            vd, _ = phantom_con_solucion(
                n, r_carga, ioff_por_linea=S.ioff_por_linea_max)
            out.append(f"| {n} | {r_carga} Ω | {fmt(va)} V | {fmt(vb)} V | "
                       f"{fmt(vc, 3)} V | {fmt(vd, 3)} V |")
    return "\n".join(out)


def tabla_cortos() -> str:
    out = ["### Cortocircuito +/GND al acoplar torcido: corriente prospectiva",
           "",
           "| Rc/contacto | Solo contactos+pista | +fuente USB 0,2Ω | "
           "+polyfuse frío 0,3Ω | +eFuse 30mΩ (sin límite) |",
           "|---:|---:|---:|---:|---:|"]
    for rc in (0.010, 0.050, 0.100, 0.250):
        out.append(f"| {fmt(rc*1000,0)} mΩ | {fmt(corto(rc,0),1)} A | "
                   f"{fmt(corto(rc,S.r_fuente_usb),1)} A | "
                   f"{fmt(corto(rc,0.30),1)} A | {fmt(corto(rc,0.03),1)} A |")
    return "\n".join(out)


def extras() -> str:
    líneas = ["### Magnitudes sueltas", ""]
    # Orden nuevo frente a antiguo + reparto desigual en cada rail
    for rc in (0.05, 0.10, 0.25):
        líneas.append(f"- R_borde Rc={fmt(rc*1000,0)}mΩ: + GND D GND + = "
                      f"{fmt(r_borde(rc))} Ω frente a + D GND D + = "
                      f"{fmt(r_borde_antiguo(rc))} Ω "
                      f"({fmt((r_borde(rc)/r_borde_antiguo(rc)-1)*100,0)} % de caída).")
    i = 1.0
    líneas.append(f"- Reparto 70/30 entre los dos contactos de un rail ('+' o "
                  f"GND) con I_borde=1A y Rc=100mΩ: el cargado disipa "
                  f"{fmt((0.7*i)**2*0.1*1000,0)} mW frente a "
                  f"{fmt((0.5*i)**2*0.1*1000,0)} mW con reparto 50/50; si un "
                  f"contacto no toca, el otro lleva 1A y disipa "
                  f"{fmt(i*i*0.1*1000,0)} mW (la redundancia no duplica la "
                  f"capacidad garantizada).")
    # GND bounce
    for i_e, rc in ((0.5, 0.1), (1.0, 0.1), (1.0, 0.25), (1.6, 0.25)):
        líneas.append(f"- Desplazamiento de masa entre vecinos (bounce GND, "
                      f"dos GND en paralelo): I_borde={fmt(i_e)}A, "
                      f"Rc={fmt(rc*1000,0)}mΩ -> "
                      f"{fmt(i_e/2*rc*1000,0)} mV de referencia de datos corrida.")
    # Fuentes en paralelo
    for dv, r_lazo in ((0.05, 0.2), (0.10, 0.2), (0.10, 0.05), (0.20, 0.1)):
        líneas.append(f"- Dos fuentes 5V en paralelo con ΔV={fmt(dv*1000,0)}mV y "
                      f"lazo {fmt(r_lazo*1000,0)}mΩ: corriente de pelea/reparto "
                      f"{fmt(dv/r_lazo)} A sin diodo ideal OR-ing.")
    # Inrush hot-plug
    for n, c_uf in ((1, 100), (9, 100), (25, 100), (25, 22)):
        c = n * c_uf * 1e-6
        líneas.append(f"- Hot-plug {n} px x {c_uf}µF: Q={fmt(c*5*1000,1)} mC, "
                      f"E={fmt(0.5*c*25*1000,1)} mJ; pico inicial con lazo "
                      f"0,2Ω ~{fmt(5/0.2,0)} A durante ~{fmt(0.2*c*1000,2)} ms "
                      f"(constante RC) si no hay arranque suave.")
    # Corriente de celda a baja tensión
    for p_out in (1.125, 3.125, 5.0):
        i_celda = p_out / (S.boost_eff * 3.2)
        líneas.append(f"- Boost entregando {fmt(p_out)} W con celda a 3,2V: "
                      f"la celda da {fmt(i_celda)} A "
                      f"({fmt(i_celda/0.65,1)}C en una de 650mAh).")
    # D corto a +5V
    for r_serie in (100, 220, 1000):
        i_inj = (5.0 - (S.v_logica + S.vf_esd)) / r_serie
        líneas.append(f"- Contacto D cortocircuitado a +5V (desplazamiento de un "
                      f"paso): inyección al rail 3,3V via ESD con serie "
                      f"{r_serie}Ω = {fmt(i_inj*1000,1)} mA.")
    # Polyfuse en el bus vs rama local
    líneas.append(f"- Polyfuse de 500mA (R frío típico 0,1-0,5Ω, supuesto 0,3Ω) "
                  f"en la rama local de un pixel a 38mA: caída "
                  f"{fmt(0.038*0.3*1000,0)} mV (ok). El mismo en el bus llevando "
                  f"1A: caída {fmt(1*0.3*1000,0)} mV y {fmt(1*1*0.3*1000,0)} mW "
                  f"de calor (mal sitio).")
    # Corriente por fuente individual (el límite es por modulo, no total)
    for nombre, f, c, fuentes, i_px in (
            ("5x5 blanco, 2 baterías esquinas", 5, 5, [(0, 0), (4, 4)], S.i_blanco_max),
            ("8x8 blanco, 4 baterías", 8, 8, [(1, 1), (1, 6), (6, 1), (6, 6)], S.i_blanco_max),
            ("8x8 típico, 1 batería esquina", 8, 8, [(0, 0)], S.i_tipico)):
        r = red_grid(f, c, fuentes, i_px, 0.1)
        líneas.append(f"- {nombre}: cada fuente entrega " +
                      "/".join(fmt(x) for x in r.i_por_fuente) +
                      f" A (límite propuesto por modulo 2x1 {fmt(S.bat_i_max["2x1"])} A).")
    # Longitud máxima de cadena con Vmin>=4,2V
    for nombre, i_px in (("típico 15,6mA", S.i_tipico), ("blanco 38mA", S.i_blanco_max)):
        for rc in (0.05, 0.10, 0.25):
            n = 2
            while cadena(n, i_px, rc).v_min >= S.v_min_diseno and n < 200:
                n += 1
            líneas.append(f"- Cadena máxima desde un extremo ({nombre}, "
                          f"Rc={fmt(rc*1000,0)}mΩ, Vmin>=4,2V): {n-1} pixeles "
                          f"(el borde junto a la fuente llevaria "
                          f"{fmt((n-2)*i_px)} A, {fmt((n-2)*i_px/2)} A por contacto).")
    # Consumo en reposo de mallas grandes
    líneas.append(f"- 8x8 con LED apagado y base dormida: "
                  f"{fmt(64*S.i_base)} A / {fmt(64*S.i_base*5,2)} W "
                  f"(antes, sin dormir a 15mA/px: 0,96 A / 4,80 W).")
    # Nivel bajo en el receptor con serie 1kΩ/lado y pull-up 10kΩ:
    # V_rx = 3,3 * 2k/(10k+2k) = 0,55 V (VIL ~0,99 V: margen 0,44 V).
    líneas.append(f"- Datos adoptados (pull-up 10kΩ, serie 1kΩ/lado, "
                  f"aislamiento Ron~15Ω supuesto): nivel bajo en receptor "
                  f"{fmt(3.3*2000/12000)} V; corriente que hunde el transmisor "
                  f"~{fmt(3.3/10000*1000)} mA por su pull-up más "
                  f"{fmt((3.3-3.3*2000/12000)/10000*1000)} mA del pull-up remoto.")
    # Subida de datos open-drain (dos pull-ups de 10kΩ en paralelo = 5kΩ)
    for r_pu in (5000, 10000):
        for c_pf in (50, 100, 200):
            tau = r_pu * c_pf * 1e-12
            líneas.append(f"- Datos open-drain 115200 bit/s (bit=8,68µs): pull-up "
                          f"efectivo {fmt(r_pu/1000,1)}kΩ, C_línea={c_pf}pF -> tau="
                          f"{fmt(tau*1e6)}µs, subida 10-90% ~{fmt(2.2*tau*1e6)}µs.")
    # Sensibilidad autonomia a tamano de celda
    for mah in S.bat_mah.values():
        líneas.append(f"- Autonomía 3x3 típico con 1 batería de {mah}mAh: "
                      f"{fmt(autonomia_h(9, S.i_tipico, 1, mah))} h; 5x5 típico: "
                      f"{fmt(autonomia_h(25, S.i_tipico, 1, mah))} h.")
    return "\n".join(líneas)


def resultados_clave() -> dict:
    return {
        "r_borde_rc100mohm": r_borde(0.1),
        "cadena16_típico_vmin_rc100": cadena(16, S.i_tipico, 0.1).v_min,
        "cadena8_blanco_vmin_rc100": cadena(8, S.i_blanco_max, 0.1).v_min,
        "malla5x5_esquina_blanco": vars(red_grid(5, 5, [(0, 0)], S.i_blanco_max, 0.1)),
        "malla8x8_esquina_típico": vars(red_grid(8, 8, [(0, 0)], S.i_tipico, 0.1)),
        "malla8x8_4bat_típico": vars(red_grid(8, 8, [(1, 1), (1, 6), (6, 1), (6, 6)],
                                              S.i_tipico, 0.1)),
        "autonomia_3x3_típico_1bat_h": autonomia_h(9, S.i_tipico, 1),
        "autonomia_5x5_típico_1bat_h": autonomia_h(25, S.i_tipico, 1),
        "autonomia_8x8_típico_4bat_h": autonomia_h(64, S.i_tipico, 4),
        "r_borde_antiguo_rc100mohm": r_borde_antiguo(0.1),
        "phantom_sin_aislamiento_4líneas_10k": phantom(4, 10000),
        "phantom_con_solucion_4líneas_10k": phantom_con_solucion(4, 10000),
        "phantom_con_solucion_peor_caso_4líneas_10k": phantom_con_solucion(
            4, 10000, ioff_por_linea=S.ioff_por_linea_max),
    }


def selftest() -> None:
    # Cadena: solver nodal == formula analítica n(n-1)/2
    for n in (2, 5, 16, 32):
        for rc in RC_SWEEP:
            dv_solver = S.v_bus - cadena(n, S.i_tipico, rc).v_min
            dv_analítica = cadena_caída_analítica(n, S.i_tipico, rc)
            assert abs(dv_solver - dv_analítica) < 1e-9, (n, rc)
    # Malla con fuente en el centro: simetría -> esquinas iguales (v_min único)
    r = red_grid(5, 5, [(2, 2)], S.i_tipico, 0.1)
    assert r.v_min < S.v_bus and r.i_borde_max > 0
    # Sin carga no hay caída
    assert abs(red_grid(3, 3, [(0, 0)], 0.0, 0.1).v_min - S.v_bus) < 1e-9
    # Brillo V6+dormido: 5x5 con 500mA: (0,5/25-2mA)/36mA=50%
    b = brillo_maximo(5, 5, [(0, 0)], 0.1, 0.5)
    assert b.factor_limitante == "fuente" and abs(b.brillo - 0.50) < 0.01, b
    assert abs(S.i_blanco_max - 0.038) < 1e-12 and abs(S.i_tipico - 0.01555) < 1e-4
    assert abs(S.i_base - 0.002) < 1e-12
    assert S.bat_mah == {"1x1": 180, "2x1": 650, "barra": 2600}
    # Simetría 180°: cada contacto se enfrenta a su misma función
    assert contactos_enfrentados() == [("+", "+"), ("GND", "GND"),
                                       ("D", "D"), ("GND", "GND"),
                                       ("+", "+")]
    # Orden nuevo: -29 % de R_borde a Rc=100 mohm (0,17 -> 0,12 ohm)
    assert abs(r_borde(0.1) - 0.12) < 1e-12
    assert abs(r_borde_antiguo(0.1) - 0.17) < 1e-12
    assert abs(r_borde(0.1) / r_borde_antiguo(0.1) - 0.706) < 0.001
    # Phantom sin aislamiento: mas líneas -> rail mas alto (zona
    # brownout incluso con 10k/1k); con solución: rail ~0 incluso en
    # el peor caso de Ioff y sin carga más que el bleed.
    assert phantom(4, 1000)[0] > phantom(1, 1000)[0]
    assert phantom(4, 10000)[0] > 2.0  # 10k/1k solos no garantizan apagado
    assert phantom_con_solucion(4, 10000)[0] < 0.05
    assert phantom_con_solucion(4, 10000,
                                ioff_por_linea=S.ioff_por_linea_max)[0] < 0.3
    assert phantom_con_solucion(4, 1e12,
                                ioff_por_linea=S.ioff_por_linea_max)[0] < 0.9
    assert phantom_con_solucion(4, 1e12,
                                ioff_por_linea=S.ioff_por_linea_max)[0] \
        < S.v_supervisor
    # Barra 1x9: KCL (lo inyectado = lo consumido), simetria de dos
    # barras opuestas, voladizos que no inyectan y bus interno: cuanto
    # menor r_bus, mas plana la inyeccion entre segmentos.
    r1 = red_con_barras(8, 8, [barra_lateral(8, 8, "sur", 0)],
                        S.i_blanco_max, 0.1)
    assert abs(sum(r1.i_inyeccion_segmento[0]) - r1.i_total) < 1e-9
    assert abs(r1.i_por_barra[0] - 64*0.038) < 1e-9
    assert r1.i_inyeccion_segmento[0][-1] == 0.0  # segmento en voladizo
    assert r1.v_min > S.v_min_diseno and r1.i_inyeccion_borde_max < 0.7
    r2 = red_con_barras(8, 8, [barra_lateral(8, 8, "sur", 0),
                               barra_lateral(8, 8, "norte", 0)],
                        S.i_blanco_max, 0.1)
    assert abs(r2.i_por_barra[0] - r2.i_por_barra[1]) < 1e-9
    assert abs(r2.i_por_barra[0] - 32*0.038) < 1e-9
    rcruz = red_con_barras(8, 8, [barra_cruzando(8, 8, 3)],
                           S.i_blanco_max, 0.1)
    assert abs(sum(rcruz.i_inyeccion_segmento[0]) - 64*0.038) < 1e-9
    assert rcruz.v_min > r1.v_min  # cruzando inyecta por los dos lados
    r_bus_fino = red_con_barras(8, 8, [barra_lateral(8, 8, "sur", 0)],
                                S.i_blanco_max, 0.1, r_bus=0.001)
    assert r_bus_fino.i_inyeccion_borde_max < r1.i_inyeccion_borde_max
    # Capacidad: la barra optimizada equivale a ~4 modulos del modelo,
    # no a 9 (9x650mAh exigiria ~1 Wh/cm3 de celda: no cabe).
    wh_barra = capacidad_celda_wh(165, 15, 8, 0.50) * S.bat_dod * S.boost_eff
    assert 3.5 < wh_barra / 1.80 < 4.5
    # Una fuente retirada reduce el límite. No sumar dos salidas.
    fuentes = [(0, 0, 900), (2, 1, 150)]
    assert presupuesto_usb_ma(3, 3, fuentes) == 500
    assert presupuesto_usb_ma(3, 3, fuentes[1:]) == 150
    assert presupuesto_usb_ma(3, 3, []) == 0
    assert presupuesto_usb_ma(1, 11, [(0, 0, 900)]) == 299
    assert presupuesto_usb_ma(1, 11, [(0, 5, 900)]) == 500
    assert presupuesto_usb_ma(1, 100, [(0, 0, 900)]) < 150
    # Comparativa idealizada histórica: 4 clips dan blanco pleno en 10x10 y 1x100
    # sin pasar de 1 A/clip; 1 clip colapsa la tira 1x100.
    for f, c, pos in ((10, 10, [(0, 4), (9, 5), (4, 0), (5, 9)]),
                      (1, 100, [(0, 12), (0, 38), (0, 62), (0, 88)])):
        r = red_con_barras(f, c, [[[p]] for p in pos], S.i_blanco_max, 0.1)
        assert r.v_min >= S.v_min_diseno and max(r.i_por_barra) <= 1.0, r
    assert red_con_barras(1, 100, [[[(0, 0)]]], S.i_tipico, 0.1).v_min < 0
    print("selftest OK: cadena analítica == nodal, brillo, simetría 180°, "
          "R_borde -29%, phantom con/sin solución, barra 1x9 KCL/simetría, "
          "USB con retirada de fuente y caída de tensión")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--selftest", action="store_true")
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args()
    if args.selftest:
        selftest()
        return
    if args.json:
        print(AVISO_PISTAS, file=sys.stderr)
        print(json.dumps(resultados_clave(), indent=2, ensure_ascii=False))
        return
    print("# Tablas del modelo de potencia TacMag (generado por sim/potencia.py)\n")
    print(f"> {AVISO_PISTAS}\n")
    for tabla in (tabla_cadena, tabla_mallas, tabla_brillo, tabla_autonomia,
                  tabla_barra_1x9, tabla_clip_usb, tabla_termica, tabla_phantom,
                  tabla_cortos, extras):
        print(tabla())
        print()


if __name__ == "__main__":
    main()
