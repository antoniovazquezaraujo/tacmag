# Firmware esclavo CH32V203C8T6

Esqueleto del firmware fijo del píxel esclavo para el **CH32V203C8T6**
(TouchKey integrado, 4 USART, sin radio; ver `docs/actual/microcontroladores.md`).
Reutiliza el codec portable de `firmware/common/tacmag_protocol` y sigue
`docs/actual/protocolo-v0.md`.

**Estado:** la lógica portable está testeada en escritorio y el
firmware **compila para el chip real** (2026-12-30, SDK oficial de
WCH + xPack riscv gcc; ver `ch32/README.md`): `.bin` de 10.720 B de
64 KB de flash, RAM estática ~4,3 KB de 20 KB, cero warnings. El
HAL es real (4 USART half-duplex, TouchKey, WS2812B, SysTick, UID,
watchdog IWDG ~2 s, reloj eco 16 MHz y sueño WFI eco/tickless entre eventos, tacmag_idle.h) pero **nada está probado
en hardware todavía**: falta placa (WeAct CH32V203C8T6 + WCH-LinkE)
y osciloscopio. Validación software: `docs/historia/validacion-esclavo.md`.

## Estructura

```text
firmware/ch32v203-node/
  tacmag_node.h/.c    máquina de estados del nodo (portable, testeada)
  tacmag_light.h/.c   motor de luz local (portable, testeado)
  tacmag_touch.h/.c   filtro TouchKey portable (simulado en host)
  tacmag_power.h/.c   modelo de consumo estimado (solo host/doc)
  tacmag_hal.h        frontera con el chip: tx por lado, LED, reloj
  hal_ch32v203.h/.c   HAL real del chip (con -DTACMAG_TARGET_CH32V203)
  main_ch32v203.c     main en placa
  ch32/               Makefile+README de build para el chip
  board_config.h      pinmux contrastado con datasheet V3.0 y WeAct
  tests/              nodo, simulación TouchKey, fase LED, consumo
  Makefile            make test (gcc/cc de escritorio)
```

## Qué hace la lógica portable

- **Sin energía = apagado total**: no luce, no responde a toques, no
  reenvía. Al volver la energía, boot con `HELLO` + `HEARTBEAT`.
  Borde `+ GND D GND +`; contra el phantom power (acople parcial
  D/GND sin `+`): aislamiento power-off en cada D + supervisor de
  2,93 V en hardware y guarda de raíl en firmware (arranque solo
  con bus ≥ 4,00 V estable 20 ms, apagado seguro bajo 3,70 V;
  `tacmag_node_set_rail_mv`). Ver `docs/historia/comunicacion-electrica.md`.
- `HELLO` cada 5 s y `HEARTBEAT` cada 1 s (TTL 1); vecinos por lado con
  timeout de 3,5 s y aviso `NEIGHBOR` al coordinador.
- Aprende el coordinador del `HELLO` de un maestro; si no lo
  conoce, los toques van en broadcast (limitación v0 a >1 salto).
- Toques con ACK de enlace y reintentos (120 ms, máx. 3, un pendiente).
- Reenvío salto a salto con deduplicación `(src, seq)` y TTL−1, sin
  flag ACK al reenviar; no reenvía por el lado de llegada.
- Órdenes de luz locales: fijo, parpadeo, respiración, patrones
  (SOS/semáforo/cálido), apagado y límite global de brillo; el brillo
  efectivo es el mínimo entre la orden y el límite (defecto 96/255).

## Capas HAL a implementar en el chip

| Función | En el CH32V203 | Estado |
| --- | --- | --- |
| Toque | TouchKey PA1 + filtro portable (calibración, deriva, histéresis, debounce 30 ms) | Compila; signo/sensibilidad por medir |
| LED | WS2812B PA8 bit-bang ~30 µs IRQ off, solo al cambiar | Compila; tiempos por medir |
| Vecinos | 4 USART half-duplex 1 hilo open-drain, 19200 8N1, pull-up 10 kΩ + serie 1 kΩ + aislamiento power-off por D, escuchar antes de transmitir + backoff, IRQ RX | Compila; eco/colisión por medir |
| Energía | ADC de bus PA4 (divisor 47k/47k, muestreo adaptativo 5/25/100 ms, guarda 4,00/3,70 V), watchdog IWDG ~2 s, reloj eco 16 MHz, WFI eco/tickless (base estimada ~2 mA) | Compila; consumo/tiempos por medir |
| Reloj | SysTick 1 ms → `hal.now_ms` + `tacmag_node_tick` | Compila |
| Id | UID de fábrica → hash 32 bits ≠ 0 | Compila |

## Pinmux contrastado y conflictos que quedan

Asignación en `board_config.h`, contrastada el 2026-12-30 con el
datasheet CH32V203 V3.0 (tablas 2-1 y 3-2) y el pinout de la WeAct
BluePill Plus CH32V203:

| Función | Pines | Nota |
| --- | --- | --- |
| Vecino norte | USART1 PA9/PA10 | |
| Vecino este | USART2 PA2/PA3 | |
| Vecino sur | USART3 PB10/PB11 | |
| Vecino oeste | UART4 PB0/PB1 | Remapeo `_1`. **PC10/PC11 no existen en el LQFP-48** (solo LQFP64M); la asignación anterior era imposible en el C8T6 y en la WeAct |
| Toque | PA1 (ADC_IN1) | Candidato TouchKey libre; PA0 se evita (botón KEY en la WeAct) |
| LED | PA8 (TIM1_CH1) | Libre y en cabecera WeAct |
| Raíl ADC | PA4 | Libre |
| USB / depuración | PA11/PA12, PA13/PA14 | Reservados, no robarlos |

La [pasarela USB-C](../../docs/actual/usb.md) utiliza el otro controlador, USBFS en PB6/PB7, y omite el enlace sur.

Sobre el papel, los 4 enlaces + toque + LED + USB + depuración caben
a la vez en el C8T6 y salen por las cabeceras de la WeAct. Queda por
validar en placa/manual de referencia:

1. ¿Soporta cada USART/UART modo single-wire/open-drain en ese pin
   (en especial UART4), o hay que unir TX+RX con resistencia y
   gestionar el eco por software?
2. Confirmar que PA1 es canal TouchKey y su sensibilidad tras 1–3 mm
   de difusor.
3. LED WS2812B: timer+DMA que no compita con la base de 1 ms ni rompa
   la recepción USART; si es RGB PWM, 3 canales de timer libres.
4. Pines de arranque/strapping y niveles al conectar en caliente;
   realimentación por líneas de datos a un píxel sin energía (debe
   seguir apagado: regla de producto).

## Tests de escritorio

```sh
cd firmware/ch32v203-node
make test
```

123 checks en 4 baterías: nodo (apagado sin energía, boot, toque,
ACK/reintentos, brillo, patrones, reenvío/dedup/TTL, vecinos,
latido, ciclo de energía), simulación TouchKey (ruido, deriva,
humedad, falsos toques, atascado), patrones/fase LED (deriva ppm,
latencia por salto, resync) y modelo de consumo. Detalle y números
en `docs/historia/validacion-esclavo.md`.

Para emular la malla completa en PC ver `firmware/host-sim/`.
