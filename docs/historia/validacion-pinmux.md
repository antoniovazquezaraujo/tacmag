> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Validación pinmux (frente 6, 2026-12-30)

Verificador automático: [`scripts/pinmux_check.py`](../../scripts/pinmux_check.py).
Lee la asignación real de `firmware/ch32v203-node/board_config.h` y
`firmware/rp2354-master/board_config.h` (no una copia: si alguien cambia un
pin en el firmware, el verificador lo ve) y la contrasta con tablas de
funciones/pines de ambos chips. Comprueba existencia del pin en el
encapsulado, conflictos función/pin, remapeos válidos, canales ADC/TouchKey
y pines reservados (USB, debug, cristal, reservas de placa), y lista
alternativas libres si un pin falla.

```sh
python3 scripts/pinmux_check.py              # asignación actual: OK, exit 0
python3 scripts/pinmux_check.py --self-test  # 11 conflictos inyectados, todos detectados
python3 scripts/pinmux_check.py --inject pc10  # un conflicto: FALLO, exit 1
```

Fuentes de las tablas (las ya usadas en el proyecto): datasheet CH32V203
V3.0 tablas 2-1/3-2 (citado en el `board_config.h` del esclavo); SDK local
`tools/ch32v20x-sdk` (macros de remapeo en `ch32v20x_gpio.h` y ejemplo
TOUCHKEY/TKEY, que usa PA2 = `ADC_Channel_2`: TouchKey va sobre canales
ADC); SDK local `tools/pico-sdk` (`boards/pico2.h`) y datasheet RP2350.

## Asignación completa

### Esclavo CH32V203C8T6 (LQFP-48)

| Función | Pines | Remapeo / canal |
| --- | --- | --- |
| Vecino norte | USART1 TX=PA9, RX=PA10 | sin remapeo |
| Vecino este | USART2 TX=PA2, RX=PA3 | sin remapeo |
| Vecino sur | USART3 TX=PB10, RX=PB11 | sin remapeo |
| Vecino oeste | UART4 TX=PB0, RX=PB1 | `GPIO_PartialRemap_USART4` |
| Tacto | PA1 | TouchKey sobre ADC_IN1 |
| LED WS2812B | PA8 | GPIO / TIM1_CH1 sin remapeo |
| ADC de raíl | PA4 | ADC_IN4 |
| USB | PA11 (D−), PA12 (D+) | dedicado, reservado |
| Debug WCH-LinkE | PA13 (SWDIO), PA14 (SWCLK) | dedicado, reservado |
| Cristal HSE / LSE | PD0/PD1, PC14/PC15 | reservado, sin asignar |
| Libres | PA0, PA5, PA6, PA7, PA15, PB2–PB9, PB12–PB15 | PA0 lleva el botón KEY en la WeAct; PA15/PB3/PB4 son JTAG (exigen remapeo SWJ) |

En single-wire half-duplex el HAL usa solo el pin TX de cada USART/UART;
el RX de cada par queda reservado en el verificador (no reutilizarlo sin
revalidar el modo single-wire).

### Maestro RP2354A / Pico 2

| Función | Pin | Detalle |
| --- | --- | --- |
| Enlace norte | GP2 | PIO0 RX + PIO1 TX en el mismo pin |
| Enlace este | GP3 | PIO0 RX + PIO1 TX en el mismo pin |
| Enlace sur | GP4 | PIO0 RX + PIO1 TX en el mismo pin |
| Enlace oeste | GP5 | PIO0 RX + PIO1 TX en el mismo pin |
| LED WS2812B | GP6 | PIO2 |
| Tacto por software | GP26 | ADC0 |
| USB, SWD, XOSC, QSPI | — | pines dedicados, no compiten con GPIO |
| Reservados en Pico 2 | GP23 (SMPS), GP24 (VBUS), GP25 (LED placa), GP29 (VSYS/ADC3) | según `boards/pico2.h`; en PCB propia se liberan salvo el uso que se les dé |
| Libres | GP0, GP1 (UART0 de consola por defecto), GP7–GP22, GP27, GP28 | |

State machines: 4 RX en PIO0 + 4 TX en PIO1 + 1 LED en PIO2, dentro del
máximo de 4 por bloque.

## Conflictos evitados (y que el verificador ahora caza)

- **PC10/PC11 no existen en el C8T6 LQFP-48** (solo en LQFP64M): el UART4
  por defecto y el remapeo parcial de USART3 caen ahí, así que ambos son
  imposibles en este encapsulado. El oeste solo puede salir por el remapeo
  parcial de UART4 a PB0/PB1, que es lo que hace el firmware. Inyección
  `pc10` lo reproduce y el verificador falla.
- **PB0/PB1 son también ADC_IN8/IN9 y canales TouchKey**: usarlos para el
  oeste consume dos de los 10 canales TouchKey del C8T6 (ADC_IN0..9 =
  PA0–PA7 + PB0/PB1, los únicos ADC del LQFP-48). Por eso el tacto va en
  PA1 (ADC_IN1) y el raíl en PA4 (ADC_IN4), sin pisar los enlaces.
- **PA2 es el ejemplo TouchKey del SDK, pero aquí es USART2 TX**: el tacto
  no puede copiar el ejemplo tal cual; PA1 es el canal libre equivalente.
- **USB PA11/PA12 y debug PA13/PA14 no se roban** para vecinos/LED aunque
  estén junto a PA9/PA10; el verificador marca error si se usan.
- **Cristal PD0/PD1 (HSE) y PC14/PC15 (LSE)** quedan fuera de la asignación;
  son de los pocos pines PC/PD del encapsulado y es fácil asignarlos por error.
- **Maestro: GP25 no es un GPIO libre en la Pico 2** (LED de placa), ni
  GP23/GP24/GP29; el LED del píxel va en GP6 por PIO2. Y el tacto solo
  puede ir a GP26/GP27/GP28 (GP29 = VSYS en la Pico 2): GP7, por ejemplo,
  no tiene ADC (inyección `gp-adc`).
- **GP30+ no existe en la variante A** del RP2354 (GP0–GP29); sería
  variante B (RP2354B, 48 GPIO).

## Alternativas si un pin falla

- Norte (USART1): remapeo a **PB6/PB7** (`GPIO_Remap_USART1`), libres.
- Este (USART2), sur (USART3) y oeste (UART4): **sin alternativa dentro
  del LQFP-48** — sus otros remapeos caen en PD5/PD6, PC10/PC11, PD8/PD9,
  todos fuera del encapsulado. Si uno de esos pines muere en placa, toca
  cambiar de encapsulado/chip o pasar ese enlace a serie por software en
  un GPIO libre.
- Tacto: PA0 (botón KEY en WeAct), PA5, PA6 o PA7. ADC de raíl: PA0, PA5,
  PA6 o PA7. LED: cualquier GPIO libre (bit-bang/DMA), PA8 es el cómodo
  por TIM1_CH1.
- Maestro: enlaces y LED pueden moverse a cualquier GP libre (función PIO
  en todo el banco 0); el tacto solo a GP26/GP27/GP28 o TTP223 externo.

## Qué solo confirma la placa

El verificador prueba que la asignación *puede* existir sobre el papel;
esto sigue necesitando hardware:

1. **UART4 (y cada USART) en single-wire/open-drain**: que el modo
   half-duplex del SDK funcione igual en UART4 remapeado a PB0, con
   pull-up externo y eco gestionado; si no, unir TX+RX con resistencia.
2. **Sensibilidad TouchKey en PA1** tras el difusor (1–3 mm): signo y
   magnitud de la desviación, tiempos de carga/descarga del ejemplo TKEY
   y falsos toques al agarrar la pieza o con el LED encendido.
3. **PIO RX en un pin con función PIO1** (maestro): que la entrada del pad
   se lea desde PIO0 mientras PIO1 controla la salida open-drain del mismo
   pin GP2–GP5, sin perder bits a 19.200 baudios con los 4 enlaces activos.
4. Tacto del maestro por software en GP26/ADC0 (carga con pull-up interno)
   tras el difusor; si no es fiable, TTP223 solo en el maestro.
5. Que en la WeAct concreta todos los pines usados salen a cabecera y no
   llevan nada más conectado (PA0/KEY ya evitado).

## Resultado de la ejecución (2026-12-30)

- Asignación actual: **OK, 0 errores, 0 avisos** (exit 0).
- `--self-test`: **11/11 conflictos inyectados detectados** (PC10/PC11
  inexistentes, pin duplicado, robo de USB, remapeo imposible, TouchKey y
  ADC en pin sin canal, cristal pisado, GP25 reservado, tacto sin ADC,
  GP duplicado y GP30 inexistente).
- `--inject pc10`: FALLO con exit 1, como debe ser.
