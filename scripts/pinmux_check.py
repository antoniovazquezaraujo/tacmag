#!/usr/bin/env python3
"""Verificador pinmux TacMag: esclavo CH32V203C8T6 + maestro RP2354A/Pico 2.

Lee la asignación real de los board_config.h del firmware y la contrasta
con las tablas de funciones/pines de abajo. Falla (exit 1) si hay:
  - un pin que no existe en el encapsulado (p. ej. PC10/PC11 en LQFP-48),
  - dos funciones sobre el mismo pin,
  - una función en un pin donde no puede salir (remapeo inválido),
  - un canal ADC/TouchKey que no corresponde al pin,
  - uso de pines reservados (USB, debug/SWD, cristal, reservas de placa),
  - en el maestro, un enlace/LED sin función PIO o un tacto sin ADC.

Fuentes de las tablas (las ya usadas en el proyecto):
  - Datasheet CH32V203 V3.0, tablas 2-1 (pines por encapsulado) y 3-2
    (funciones alternativas), citado en firmware/ch32v203-node/board_config.h.
  - SDK local tools/ch32v20x-sdk: macros de remapeo en
    EVT/EXAM/SRC/Peripheral/inc/ch32v20x_gpio.h (GPIO_PartialRemap_USART4,
    GPIO_Remap_USART1, ...) y ejemplo TOUCHKEY/TKEY (TouchKey = canal ADC,
    ejemplo en PA2 = ADC_Channel_2; el C8T6 declara 10 canales TouchKey,
    que son ADC_IN0..9 = PA0..PA7 + PB0/PB1, los únicos ADC del LQFP-48).
  - SDK local tools/pico-sdk: boards/pico2.h (UART0 GP0/GP1, LED GP25,
    SMPS GP23, VBUS GP24, VSYS GP29) y datasheet RP2350 (GP0..GP29 en la
    variante A, ADC0..3 en GP26..GP29, funciones PIO0/PIO1/PIO2 en todo
    GPIO de banco 0, USB/SWD/XOSC en pines dedicados sin GPIO).

Uso:
  scripts/pinmux_check.py              # comprueba la asignación actual
  scripts/pinmux_check.py --self-test  # inyecta conflictos y exige detectarlos
  scripts/pinmux_check.py --inject pc10  # un conflicto concreto (debe fallar)
"""
import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SLAVE_CFG = ROOT / "firmware/ch32v203-node/board_config.h"
MASTER_CFG = ROOT / "firmware/rp2354-master/board_config.h"

# ---------------------------------------------------------------- CH32V203
# Pines GPIO presentes en LQFP-48 (C8T6). PC0..PC12 y PD2.. NO salen:
# por eso PC10/PC11 (UART4 por defecto) son imposibles en este encapsulado.
CH32_PACKAGE = (
    {f"PA{i}" for i in range(16)}
    | {f"PB{i}" for i in range(16)}
    | {"PC13", "PC14", "PC15", "PD0", "PD1"}
)
# Reservados: no asignables a vecinos/LED/tacto.
CH32_RESERVED = {
    "PA11": "USB D-",
    "PA12": "USB D+",
    "PA13": "debug SWDIO (WCH-LinkE)",
    "PA14": "debug SWCLK (WCH-LinkE)",
    "PD0": "cristal HSE OSC_IN",
    "PD1": "cristal HSE OSC_OUT",
    "PC14": "cristal LSE OSC32_IN",
    "PC15": "cristal LSE OSC32_OUT",
    "PC13": "RTC / pin de baja corriente (no usar para enlaces)",
}
# Avisos de placa (WeAct BluePill Plus), no del chip.
CH32_BOARD_WARN = {
    "PA0": "en la WeAct lleva el botón KEY",
    "PA15": "JTDI: usarlo exige remapeo SWJ (deshabilitar JTAG, dejar SWD)",
    "PB3": "JTDO: usarlo exige remapeo SWJ (deshabilitar JTAG, dejar SWD)",
    "PB4": "JNTRST: usarlo exige remapeo SWJ (deshabilitar JTAG, dejar SWD)",
}


def pin_key(pin):
    m = re.match(r"P([A-D])(\d+)", pin)
    return (m.group(1), int(m.group(2))) if m else (pin, 0)
# ADC_INn por pin; TouchKey usa los canales ADC (10 en el C8T6: IN0..IN9).
CH32_ADC = {**{f"PA{i}": i for i in range(8)}, "PB0": 8, "PB1": 9}
CH32_TOUCHKEY = {pin: ch for pin, ch in CH32_ADC.items() if ch <= 9}

# Opciones válidas por función lógica: (remapeo, {rol: pin}).
# "sin remapeo" = posición por defecto; el resto exige la macro AFIO citada.
# Se incluyen opciones imposibles en LQFP-48 a propósito: el verificador
# debe rechazarlas por inexistencia del pin, no por desconocerlas.
CH32_FUNCTIONS = {
    "vecino norte (USART1)": [
        ("sin remapeo", {"TX": "PA9", "RX": "PA10"}),
        ("GPIO_Remap_USART1", {"TX": "PB6", "RX": "PB7"}),
    ],
    "vecino este (USART2)": [
        ("sin remapeo", {"TX": "PA2", "RX": "PA3"}),
        ("GPIO_Remap_USART2 (PD5/PD6, fuera del LQFP-48)",
         {"TX": "PD5", "RX": "PD6"}),
    ],
    "vecino sur (USART3)": [
        ("sin remapeo", {"TX": "PB10", "RX": "PB11"}),
        ("GPIO_PartialRemap_USART3 (PC10/PC11, fuera del LQFP-48)",
         {"TX": "PC10", "RX": "PC11"}),
        ("GPIO_FullRemap_USART3 (PD8/PD9, fuera del LQFP-48)",
         {"TX": "PD8", "RX": "PD9"}),
    ],
    "vecino oeste (UART4)": [
        ("sin remapeo (PC10/PC11, fuera del LQFP-48)",
         {"TX": "PC10", "RX": "PC11"}),
        ("GPIO_PartialRemap_USART4", {"TX": "PB0", "RX": "PB1"}),
    ],
    "tacto (TouchKey)": [
        (f"ADC_IN{ch} / TouchKey", {"TKEY": pin})
        for pin, ch in sorted(CH32_TOUCHKEY.items(), key=lambda kv: kv[1])
    ],
    "LED (WS2812B)": [
        ("GPIO/TIM1_CH1 sin remapeo", {"LED": "PA8"}),
        ("GPIO cualquiera libre (bit-bang/DMA)", {"LED": "*GPIO*"}),
    ],
    "ADC raíl": [
        (f"ADC_IN{ch}", {"ADC": pin})
        for pin, ch in sorted(CH32_ADC.items(), key=lambda kv: kv[1])
    ],
    "USBFS": [("pasarela CDC", {"D-": "PB6", "D+": "PB7"})],
    "USB": [("dedicado", {"D-": "PA11", "D+": "PA12"})],
    "debug": [("dedicado", {"SWDIO": "PA13", "SWCLK": "PA14"})],
}

# ----------------------------------------------------------------- RP2354A
# Variante A (Pico 2): GP0..GP29. USB, SWD, XOSC y QSPI van en pines
# dedicados, no compiten con GPIO.
RP_PACKAGE = {f"GP{i}" for i in range(30)}
RP_ADC = {"GP26": 0, "GP27": 1, "GP28": 2, "GP29": 3}
# Reservas de la placa Pico 2 (boards/pico2.h); en PCB propia GP23/24/29
# se liberan, GP25 es el LED de placa.
RP_BOARD_RESERVED = {
    "GP23": "PICO_SMPS_MODE_PIN (Pico 2)",
    "GP24": "PICO_VBUS_PIN (Pico 2)",
    "GP25": "PICO_DEFAULT_LED_PIN (Pico 2)",
    "GP29": "PICO_VSYS_PIN/ADC3 (Pico 2)",
}
RP_BOARD_WARN = {
    "GP0": "UART0 TX por defecto en Pico 2 (consola)",
    "GP1": "UART0 RX por defecto en Pico 2 (consola)",
}
# Todo GPIO de banco 0 puede llevar PIO0, PIO1 o PIO2 (función seleccionable).
RP_PIO_PINS = set(RP_PACKAGE)


def parse_slave(path=SLAVE_CFG, gateway=False):
    """Extrae la asignación de board_config.h (cadenas TACMAG_PIN_*)."""
    text = path.read_text()
    defines = dict(re.findall(r'#define\s+(TACMAG_PIN_\w+)\s+"([^"]*)"', text))

    def pins(name, n):
        # Fuera paréntesis: ahí van alternativas/comentarios, no la asignación.
        body = re.sub(r"\([^)]*\)", "", defines[name])
        found = re.findall(r"P[A-D]\d+", body)
        if len(found) < n:
            raise SystemExit(f"{name}: esperaba {n} pines en {defines[name]!r}")
        return found[:n]

    n, e, s, w = (pins(f"TACMAG_PIN_NEIGHBOR_{d}", 2)
                  for d in ("NORTH", "EAST", "SOUTH", "WEST"))
    usb, dbg = pins("TACMAG_PIN_USB", 2), pins("TACMAG_PIN_DEBUG", 2)
    result = {
        "vecino norte (USART1)": {"TX": n[0], "RX": n[1]},
        "vecino este (USART2)": {"TX": e[0], "RX": e[1]},
        "vecino sur (USART3)": {"TX": s[0], "RX": s[1]},
        "vecino oeste (UART4)": {"TX": w[0], "RX": w[1]},
        "tacto (TouchKey)": {"TKEY": pins("TACMAG_PIN_TOUCH", 1)[0]},
        "LED (WS2812B)": {"LED": pins("TACMAG_PIN_LED", 1)[0]},
        "ADC raíl": {"ADC": pins("TACMAG_PIN_RAIL_ADC", 1)[0]},
        "USB": {"D-": usb[0], "D+": usb[1]},
        "debug": {"SWDIO": dbg[0], "SWCLK": dbg[1]},
    }
    if gateway:
        for name in ("vecino sur (USART3)", "tacto (TouchKey)", "LED (WS2812B)", "USB"):
            del result[name]
        dm, dp = pins("TACMAG_PIN_GATEWAY_USBFS", 2)
        result["USBFS"] = {"D-": dm, "D+": dp}
    return result


def parse_master(path=MASTER_CFG):
    text = path.read_text()
    nums = {k: int(v) for k, v in
            re.findall(r"#define\s+(TACMAG_MASTER_PIN_\w+)\s+(\d+)", text)}
    return {
        "enlace norte (PIO0 RX + PIO1 TX)": {"PIO": f"GP{nums['TACMAG_MASTER_PIN_LINK_NORTH']}"},
        "enlace este (PIO0 RX + PIO1 TX)": {"PIO": f"GP{nums['TACMAG_MASTER_PIN_LINK_EAST']}"},
        "enlace sur (PIO0 RX + PIO1 TX)": {"PIO": f"GP{nums['TACMAG_MASTER_PIN_LINK_SOUTH']}"},
        "enlace oeste (PIO0 RX + PIO1 TX)": {"PIO": f"GP{nums['TACMAG_MASTER_PIN_LINK_WEST']}"},
        "LED (WS2812B, PIO2)": {"PIO": f"GP{nums['TACMAG_MASTER_PIN_LED']}"},
        "tacto software (ADC)": {"ADC": f"GP{nums['TACMAG_MASTER_PIN_TOUCH_ADC']}"},
    }


def alternatives(func, used):
    """Opciones válidas y libres para una función (para cuando un pin falla)."""
    out = []
    for remap, pins in CH32_FUNCTIONS.get(func, []):
        vals = list(pins.values())
        if "*GPIO*" in vals:
            free = sorted(CH32_PACKAGE - used - set(CH32_RESERVED), key=pin_key)
            out.append(f"{remap}: libres {', '.join(free)}")
        elif all(p in CH32_PACKAGE and p not in used for p in vals):
            out.append(f"{remap}: {'/'.join(vals)}")
    return out


def check_slave(assign):
    errors, warnings, rows = [], [], []
    used = {}
    for func, pins in assign.items():
        for role, pin in pins.items():
            if pin not in CH32_PACKAGE:
                errors.append(
                    f"[esclavo] {func} {role}={pin}: NO existe en "
                    f"CH32V203C8T6 LQFP-48")
            if pin in used:
                errors.append(
                    f"[esclavo] conflicto: {pin} asignado a {used[pin]} "
                    f"y a {func} {role}")
            used.setdefault(pin, f"{func} {role}")
            if pin in CH32_RESERVED and func not in ("USB", "debug"):
                errors.append(
                    f"[esclavo] {func} usa {pin}, reservado: "
                    f"{CH32_RESERVED[pin]}")
            if pin in CH32_BOARD_WARN:
                warnings.append(f"[esclavo] {func} {pin}: {CH32_BOARD_WARN[pin]}")
        # ¿La asignación coincide con una opción/remapeo real de la función?
        matched = None
        for remap, opt in CH32_FUNCTIONS[func]:
            if opt == pins or list(opt.values()) == ["*GPIO*"]:
                matched = remap
                break
        if matched is None:
            errors.append(
                f"[esclavo] {func} en {'/'.join(pins.values())}: ningún "
                f"remapeo válido pone esa función ahí")
        # Canales ADC/TouchKey coherentes con el pin.
        if func == "tacto (TouchKey)":
            pin = pins["TKEY"]
            if pin not in CH32_TOUCHKEY:
                errors.append(
                    f"[esclavo] tacto en {pin}: no es canal TouchKey "
                    f"(válidos ADC_IN0..9: {', '.join(sorted(CH32_TOUCHKEY))})")
        if func == "ADC raíl" and pins["ADC"] not in CH32_ADC:
            errors.append(
                f"[esclavo] ADC raíl en {pins['ADC']}: sin canal ADC "
                f"(válidos: {', '.join(sorted(CH32_ADC))})")
        detail = matched or "SIN REMAPEO VÁLIDO"
        if func == "tacto (TouchKey)" and pins["TKEY"] in CH32_TOUCHKEY:
            pass
        if func == "ADC raíl" and pins["ADC"] in CH32_ADC:
            pass
        rows.append((func, " ".join(f"{r}={p}" for r, p in pins.items()), detail))
    # Pines reservados intactos y presentes en la asignación.
    for pin, why in CH32_RESERVED.items():
        if pin.startswith(("PA11", "PA12", "PA13", "PA14")) and pin not in used:
            warnings.append(f"[esclavo] {pin} ({why}) no aparece asignado")
    free = sorted(CH32_PACKAGE - set(used) - set(CH32_RESERVED), key=pin_key)
    return errors, warnings, rows, free, used


def check_master(assign):
    errors, warnings, rows = [], [], []
    used = {}
    for func, pins in assign.items():
        for role, pin in pins.items():
            if pin not in RP_PACKAGE:
                errors.append(
                    f"[maestro] {func} {role}={pin}: no existe en RP2354A "
                    f"(GP0..GP29)")
            if pin in used:
                errors.append(
                    f"[maestro] conflicto: {pin} asignado a {used[pin]} "
                    f"y a {func}")
            used.setdefault(pin, func)
            if pin in RP_BOARD_RESERVED:
                errors.append(
                    f"[maestro] {func} usa {pin}, reservado en placa: "
                    f"{RP_BOARD_RESERVED[pin]}")
            if pin in RP_BOARD_WARN:
                warnings.append(f"[maestro] {func} {pin}: {RP_BOARD_WARN[pin]}")
            if role == "PIO" and pin not in RP_PIO_PINS:
                errors.append(f"[maestro] {func} {pin}: sin función PIO")
            if role == "ADC" and pin not in RP_ADC:
                errors.append(
                    f"[maestro] {func} {pin}: sin ADC (válidos GP26..GP29 "
                    f"= ADC0..3); alternativas libres: "
                    f"{', '.join(p for p in sorted(RP_ADC) if p not in used)}")
        detail = ("PIO0 RX + PIO1 TX, mismo pin (entrada del pad siempre "
                  "conectada)" if "enlace" in func else
                  "PIO2" if "LED" in func else
                  f"ADC{RP_ADC[pins['ADC']]}" if pins["ADC"] in RP_ADC else "?")
        rows.append((func, " ".join(f"{r}={p}" for r, p in pins.items()), detail))
    # State machines: 4 enlaces RX en PIO0, 4 TX en PIO1, 1 LED en PIO2 (máx 4 c/u).
    links = [f for f in assign if f.startswith("enlace")]
    if len(links) > 4:
        errors.append(f"[maestro] {len(links)} enlaces > 4 SM por bloque PIO")
    free = sorted(RP_PACKAGE - set(used) - set(RP_BOARD_RESERVED),
                  key=lambda p: int(p[2:]))
    return errors, warnings, rows, free, used


def run(slave, master, verbose=True):
    se, sw, srows, sfree, sused = check_slave(slave)
    me, mw, mrows, mfree, _ = check_master(master)
    errors, warnings = se + me, sw + mw
    if verbose:
        print("== Esclavo CH32V203C8T6 (LQFP-48) ==")
        for func, pins, detail in srows:
            print(f"  {func:26s} {pins:18s} {detail}")
        print(f"  libres: {', '.join(sfree)}")
        print("== Maestro RP2354A / Pico 2 ==")
        for func, pins, detail in mrows:
            print(f"  {func:34s} {pins:10s} {detail}")
        print(f"  libres (sin reservas Pico 2): {', '.join(mfree)}")
        print("  USB/SWD/XOSC/QSPI: pines dedicados, no compiten con GPIO")
        print("\n== Alternativas si un pin falla (esclavo) ==")
        for func in slave:
            if func in ("USB", "debug"):
                continue
            others = {p for f, ps in slave.items() if f != func
                      for p in ps.values()}
            alts = alternatives(func, others)
            print(f"  {func}: " + ("; ".join(alts) if alts else "ninguna libre"))
        print("  maestro: enlaces/LED pueden ir a cualquier GP libre (PIO en "
              "todo banco 0);\n           tacto solo a GP26/GP27/GP28 "
              "(GP29 = VSYS en Pico 2) o TTP223 externo")
        for w in warnings:
            print(f"AVISO: {w}")
        for e in errors:
            print(f"ERROR: {e}")
        print(f"\n{'FALLO' if errors else 'OK'}: {len(errors)} errores, "
              f"{len(warnings)} avisos")
    return errors


# Conflictos de prueba: cada uno DEBE ser detectado.
def injections(slave, master):
    import copy
    cases = {}
    s = copy.deepcopy(slave)
    s["vecino oeste (UART4)"] = {"TX": "PC10", "RX": "PC11"}  # no existen
    cases["pc10"] = (s, master)
    s = copy.deepcopy(slave)
    s["LED (WS2812B)"] = {"LED": "PA9"}  # duplica USART1 TX
    cases["duplicado"] = (s, master)
    s = copy.deepcopy(slave)
    s["vecino norte (USART1)"] = {"TX": "PA12", "RX": "PA10"}  # roba USB D+
    cases["usb"] = (s, master)
    s = copy.deepcopy(slave)
    s["vecino este (USART2)"] = {"TX": "PB10", "RX": "PB11"}  # remapeo imposible
    cases["remapeo"] = (s, master)
    s = copy.deepcopy(slave)
    s["tacto (TouchKey)"] = {"TKEY": "PB10"}  # sin TouchKey/ADC
    cases["touchkey"] = (s, master)
    s = copy.deepcopy(slave)
    s["ADC raíl"] = {"ADC": "PA9"}  # sin canal ADC
    cases["adc"] = (s, master)
    s = copy.deepcopy(slave)
    s["LED (WS2812B)"] = {"LED": "PD0"}  # cristal HSE
    cases["cristal"] = (s, master)
    m = copy.deepcopy(master)
    m["LED (WS2812B, PIO2)"] = {"PIO": "GP25"}  # LED de la Pico 2
    cases["gp25"] = (slave, m)
    m = copy.deepcopy(master)
    m["tacto software (ADC)"] = {"ADC": "GP7"}  # sin ADC
    cases["gp-adc"] = (slave, m)
    m = copy.deepcopy(master)
    m["enlace este (PIO0 RX + PIO1 TX)"] = {"PIO": "GP2"}  # duplica norte
    cases["gp-duplicado"] = (slave, m)
    m = copy.deepcopy(master)
    m["enlace oeste (PIO0 RX + PIO1 TX)"] = {"PIO": "GP30"}  # no existe en A
    cases["gp30"] = (slave, m)
    return cases


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--self-test", action="store_true",
                    help="inyecta conflictos conocidos y exige detectarlos")
    ap.add_argument("--inject", metavar="CASO",
                    help="inyecta un conflicto concreto (debe salir con error)")
    args = ap.parse_args()
    slave, master = parse_slave(), parse_master()
    gateway = parse_slave(gateway=True)
    gateway_errors = check_slave(gateway)[0]
    if gateway_errors:
        print("Pasarela USBFS", gateway_errors)
        return 1
    print("Pasarela USBFS OK", gateway["USBFS"])
    cases = injections(slave, master)
    gateway["vecino norte (USART1)"] = {"TX": "PB6", "RX": "PB7"}
    cases["usbfs"] = (gateway, master)

    if args.self_test:
        base = run(slave, master, verbose=False)
        print(f"asignación actual: {'OK' if not base else 'FALLO ' + str(base)}")
        ok = not base
        for name, (s, m) in cases.items():
            errs = run(s, m, verbose=False)
            print(f"  inyección {name:14s} -> "
                  f"{'detectada' if errs else 'NO DETECTADA'}"
                  + (f" ({errs[0]})" if errs else ""))
            ok = ok and bool(errs)
        print("SELF-TEST " + ("OK" if ok else "FALLO"))
        return 0 if ok else 1
    if args.inject:
        if args.inject not in cases:
            print(f"caso desconocido; válidos: {', '.join(cases)}")
            return 2
        s, m = cases[args.inject]
        return 1 if run(s, m) else 0
    return 1 if run(slave, master) else 0


if __name__ == "__main__":
    sys.exit(main())
