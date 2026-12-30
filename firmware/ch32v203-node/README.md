# Firmware esclavo CH32V203C8T6

Esqueleto del firmware fijo del píxel esclavo para el **CH32V203C8T6**
(TouchKey integrado, 4 USART, sin radio; ver `docs/microcontroladores.md`).
Reutiliza el codec portable de `firmware/common/tacmag_protocol` y sigue
`docs/protocolo-v0.md`.

**Estado:** la lógica portable está testeada en escritorio y el
firmware **compila para el chip real** (2026-12-30, SDK oficial de
WCH + xPack riscv gcc; ver `ch32/README.md`): `.bin` de 9.956 B de
64 KB de flash, RAM estática ~4,3 KB de 20 KB, cero warnings. El
HAL es real (4 USART half-duplex, TouchKey, WS2812B, SysTick, UID)
pero **nada está probado en hardware todavía**: falta placa
(WeAct CH32V203C8T6 + WCH-LinkE) y osciloscopio.

## Estructura

```text
firmware/ch32v203-node/
  tacmag_node.h/.c    máquina de estados del nodo (portable, testeada)
  tacmag_light.h/.c   motor de luz local (portable, testeado)
  tacmag_hal.h        frontera con el chip: tx por lado, LED, reloj
  hal_ch32v203.h/.c   HAL real del chip (con -DTACMAG_TARGET_CH32V203)
  main_ch32v203.c     main en placa
  ch32/               Makefile+README de build para el chip
  board_config.h      pinmux contrastado con datasheet V3.0 y WeAct
  tests/test_node.c   tests de escritorio con HAL falso
  Makefile            make test (gcc/cc de escritorio)
```

## Qué hace la lógica portable

- **Sin energía = apagado total**: no luce, no responde a toques, no
  reenvía. Al volver la energía, boot con `HELLO` + `HEARTBEAT`.
- `HELLO` cada 5 s y `HEARTBEAT` cada 1 s (TTL 1); vecinos por lado con
  timeout de 3,5 s y aviso `NEIGHBOR` al coordinador.
- Aprende el coordinador del `HELLO` de maestro/USB vecino; si no lo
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
| Toque | TouchKey integrado, electrodo bajo difusor, calibración + debounce → `tacmag_node_touch` | TODO |
| LED | WS2812B por timer+DMA (preferido) o RGB PWM → `hal.led_set` | TODO, decidir |
| Vecinos | 4 USART half-duplex 1 hilo open-drain, 19200 8N1, pull-up 4,7 kΩ, escuchar antes de transmitir + backoff, IRQ RX → `tacmag_node_rx_byte` | TODO |
| Energía | ADC de raíl (mensaje `POWER`), watchdog, sueño entre IRQ | TODO |
| Reloj | SysTick/timer 1 ms → `hal.now_ms` + `tacmag_node_tick` | TODO |
| Id | UID de fábrica → hash 32 bits ≠ 0 | TODO |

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

Cubren: apagado sin energía, boot HELLO/HEARTBEAT, toque broadcast y
dirigido, ACK y reintentos hasta abandonar, límite de brillo local y
global, parpadeo/respiración/patrones/OFF, reenvío con dedup y TTL,
vecino perdido y olvido de coordinador, latido, y ciclo
quitar/poner energía. El HAL del chip y `main` solo se comprueban en
sintaxis C99 (`-fsyntax-only`), que no es compilar para el CH32V203.

Para emular la malla completa en PC ver `firmware/host-sim/`.
