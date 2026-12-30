> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Validación software del esclavo CH32V203 (frente 4)

Fecha: 2026-12-30. Alcance: watchdog y sueño entre IRQ en el HAL,
simulación de calibración TouchKey, patrones LED y sincronía de
fase, y consumo estimado por estado. Todo lo de aquí es software:
compila para el chip real y pasa tests de escritorio, pero **nada
está probado en hardware** (sin placa todavía). Al final, la lista
de lo que solo puede cerrar el hardware.

## Resumen

- **Watchdog IWDG** ~2 s nominal, alimentado solo desde el bucle
  principal. **Sueño WFI** ligero entre IRQ si no hay RX/TX
  pendiente. Ambos desactivables por define para comparar en placa.
- El filtro TouchKey sale del HAL a un módulo portable
  (`tacmag_touch.c`) y se simula en host: con los umbrales actuales
  no hay falsos toques con ruido gaussiano de hasta σ=5 % de la
  base en 1 h simulada, sigue derivas de hasta 3 %/s y absorbe
  escalones de humedad de +10 %; un escalón de +20 % dispara un
  falso que la nueva recuperación de atascado suelta a los 20 s
  (antes quedaba pulsado para siempre).
- Fase LED: con cristal (deriva relativa ≤40 ppm) el desfase entre
  píxeles llega a 50 ms en ~21 min sin resincronizar; reemitir la
  orden cada 60 s lo mantiene ≤2,4 ms. La latencia por salto
  (~8 ms) desfasa los patrones, que no llevan campo de fase.
- Consumo estimado (supuestos, no medidas): reposo con LED apagado
  18,9 mA con bucle ocupado → 10,1 mA durmiendo entre IRQ; blanco
  al límite de brillo 96: 32,7 mA/píxel. 64 píxeles en blanco96
  piden ~2,09 A: superan una fuente USB 5 V/2 A.
- Tamaños: `.bin` 10.720 B (antes 9.956), text 10.708, data 12,
  bss 4.316 B. Cero warnings. Tests host: 123 checks, 0 fallos
  (nodo 35, TouchKey 37, fase LED 38, consumo 13).

## Watchdog (IWDG)

Según el SDK local (`EVT/EXAM/IWDG/IWDG`, driver `ch32v20x_iwdg`):
secuencia WriteAccess → prescaler → recarga → ReloadCounter →
Enable. El ejemplo del SDK comenta prescaler 32 × 4000 = 3,2 s, de
donde el LSI nominal es ~40 kHz. Elegido prescaler 64 × 1250 =
**2,0 s nominal**; con la tolerancia típica del LSI, del orden de
1,6–2,7 s (a medir).

Decisiones:

- Se habilita al principio de `tacmag_hal_ch32v203_init()`, para que
  también cubra cuelgues de la inicialización (p. ej. calibración
  ADC). La init dura ms, muy por debajo de 2 s.
- Se alimenta **solo en el bucle principal**, tras `poll + tick`
  completos, nunca desde una ISR: alimentar en ISR enmascararía un
  bucle colgado, que es justo lo que se quiere detectar. En reposo
  se alimenta cada ~1 ms (tras despertar de WFI); transmitiendo, en
  cada vuelta del bucle ocupado.
- `DBGMCU_IWDG_STOP | DBGMCU_SLEEP`: con el WCH-LinkE parando el
  núcleo, el watchdog se congela y la depuración no se cae en WFI.
  Sin depurador no tiene efecto.
- La causa de reset se lee antes de limpiar flags y queda en
  `tacmag_hal_ch32v203_reset_was_watchdog()` para diagnóstico.
- Una vez habilitado, el IWDG no se puede apagar hasta reset (así es
  el periférico). `TACMAG_ENABLE_WATCHDOG=0` en `board_config.h`
  (o `-D`) lo deja fuera para depurar un cuelgue concreto; esa
  variante también compila para el chip.
- Riesgo residual: `IWDG_Enable()` del driver espera sin cota a que
  el LSI esté listo; si el LSI no arrancara, el cuelgue sería ahí.
  Se acepta la secuencia del SDK tal cual.
- Junto al watchdog, las esperas de EOC/calibración del ADC pasan a
  ser acotadas: si el ADC no responde se devuelve la última lectura
  buena y se cuenta en `adc_timeouts`, en vez de colgar el nodo
  (o de entrar en bucle de resets por watchdog).

## Sueño entre interrupciones (WFI)

`tacmag_hal_ch32v203_idle()` al final de cada vuelta del bucle:

- Solo duerme si **no hay RX encolado ni TX pendiente/activo**.
  Alimentar el TXE cada 1 ms metería huecos entre bytes a 19200
  (byte = 0,52 ms); transmitiendo, el bucle sigue ocupado.
- Comprobación con IRQ globales desactivadas y `__WFI()` del SDK
  (limpia SCTLR bit 3 = sueño ligero, no STOP). Si una IRQ
  habilitada llega entre la comprobación y el WFI, queda pendiente
  y el WFI debe retornar de inmediato (semántica RISC-V); en el
  peor caso el SysTick de 1 ms acota el sueño, así que una
  carrera perdida cuesta ≤1 ms, no un cuelgue.
- Despiertan SysTick (1 ms) y RXNE de cualquier USART. Los relojes
  de periféricos siguen: USART, SysTick, ADC/TouchKey y el LED
  (WS2812B mantiene su estado solo) no se enteran. Latencia
  añadida máxima para toque/tick: 1 ms.
- **STOP/STANDBY descartados**: paran relojes, se perderían bytes
  RX, la base de tiempos y la fase de animación, y despertar
  exigiría EXTI/RTC. Para un píxel que debe escuchar 4 enlaces y
  animar en fase, el sueño útil es el ligero.
- Si el reloj viene del HSE (directo o vía PLL), se apaga el HSI
  (condición del ejemplo `PWR/Sleep_Mode` del SDK, con guarda
  extra de no tocarlo si el PLL en marcha se alimenta del HSI).
- **No** se copia la parte del ejemplo que pone todos los GPIO como
  entrada pull-down y desactiva SWJ: mataría la depuración y
  nuestros pines. Los pines realmente sin usar (incluidos los RX de
  los enlaces single-wire, hoy libres pero reserva del plan B
  TX+RX) quedan para una auditoría de pines en placa si el consumo
  en reposo lo exige.
- Diagnóstico: `sleep_count` (veces que se durmió) y `rx_drops`
  (bytes perdidos por anillo lleno/overrun) para validar en placa
  que dormir no pierde RX. `TACMAG_ENABLE_SLEEP=0` lo desactiva.

## TouchKey: filtro y simulación

El filtrado vivía dentro del HAL sin poder probarse; ahora es
`tacmag_touch.c` (portable) y el HAL solo muestrea PA1 cada 10 ms y
traduce eventos a `tacmag_node_touch`. Cambios frente al filtro
anterior, motivados por la simulación:

| Aspecto | Antes | Ahora |
| --- | --- | --- |
| Calibración | 1ª muestra = base | Media de 16 muestras (160 ms), sin eventos |
| Umbral | base/8+8, sin histéresis | Igual al pulsar; soltar a 5/8 (histéresis) |
| Deriva | `(v-base)/16` entero: banda muerta de ±15 cuentas y tau ~160 ms (absorbía dedos lentos) | Punto fijo ×256, alpha 1/256, tau ~2,6 s, sin banda muerta |
| Atascado | Escalón > umbral = pulsado para siempre | A los 20 s: soltado forzado + recalibración |
| Signo | Absoluto | Absoluto por defecto; `TACMAG_TOUCH_SIGN` ±1 al medirlo |

Simulación (`tests/test_touch_sim.c`, base nominal 1000 cuentas,
ruido gaussiano determinista; umbral de pulsación 133 cuentas =
13,3 % de la base, soltado 83):

- **Ruido**: 1 h simulada (360 000 muestras) por σ: 0 falsos con
  σ = 0,5 %, 1 %, 2 %, 3 % y 5 % de la base. Ojo: ruido
  independiente; el ruido correlado manda más (ver ráfagas).
- **Ráfagas** de interferencia +20 %: 20 ms se rechaza por el
  debounce de 3 muestras; 50 ms ya es indistinguible de un toque
  y dispara. Ningún filtro temporal distingue eso: si el LED o un
  vecino meten ráfagas ≥30 ms sobre el electrodo, habrá falsos.
- **Toque genuino**: latencia 20 ms desde la primera muestra alta
  (evento en la 3ª), duración medida con error ≤1 muestra.
  Desviación mínima: +14 % detecta, +12 % no. Pulso de 20 ms se
  pierde; 40 ms se detecta.
- **Deriva** (humedad/temperatura): rampas de 60 s a 0,1, 1 y
  3 %/s sin falsos; la base sigue con retardo tau·ritmo. La
  humedad real deriva órdenes de magnitud más despacio.
- **Escalón de humedad**: +10 % instantáneo se absorbe sin falso
  (la base lo sigue en ~segundos); +20 % dispara un falso y la
  recuperación lo suelta a los 20 s recalibando. Precio: una
  pulsación genuina >20 s se corta (si un píxel es nota sostenida
  de instrumento, subir `TACMAG_TOUCH_MAX_PRESS_MS`).
- **Aproximación lenta** hasta +30 %: en 1–2 s detecta; en 5–10 s
  la deriva la absorbe. Un dedo normal llega mucho más rápido.
- **Chatter** junto al umbral (oscilar entre +10 % y +16 %): una
  sola pulsación gracias a la histéresis.
- **Dedo al arrancar** (+30 % durante la calibración, luego
  suelta): en modo absoluto, soltar parece un toque (falso
  conocido). Con el signo fijado (+1 en la simulación) no hay
  falso y el toque real posterior se detecta. Es el argumento
  para medir el signo en cuanto haya electrodo y fijar
  `TACMAG_TOUCH_SIGN`.
- **Desensibilización transitoria**: una excursión sub-umbral
  (+12 % durante 1 s) sube la base y durante ~10 s un toque de
  +14 % puede no llegar al umbral. Inherente a la base adaptativa.
- Interferencia sinusoidal de 50 Hz muestreada a 100 Hz con
  amplitud 10 %: sin falsos (alias a offset casi constante que la
  base absorbe; con otra fase/frecuencia puede variar).
- Umbral según escala de cuentas: base 100 → 20 cuentas (20 %,
  manda el +8); base 4000 → 508 (12,7 %). Si las cuentas reales
  del TKey son pocas, el umbral relativo sube y puede comerse el
  toque tras el difusor: a comprobar con la lectura real.

Lo que la simulación **no** dice: desviación real del toque tras
1–3 mm de difusor, su signo, escala de cuentas de RDATAR, ruido
con el LED encendido/conmutando y al agarrar la pieza. Si la
desviación real es <13 %, hay que bajar el umbral (y aceptar más
falsos por humedad) o mejorar electrodo/carga-descarga TKey.

## Patrones LED y sincronía de fase

Motor local `tacmag_light.c`, sin fotogramas por el cable: cada
píxel ejecuta con su reloj de 1 ms. Verificado en
`tests/test_light_phase.c`:

- Blink/breathe llevan `phase_ms`: dos píxeles con fases 0/250 ms
  en periodo 1000 tienen flancos separados exactamente 250 ms;
  fase > periodo equivale a fase % periodo.
- **Latencia por salto**: trama ~15 B a 19200 ≈ 7,8 ms + poll ⇒
  ~8 ms/salto. Sin compensar, un píxel a 10 saltos arranca 80 ms
  desfasado; compensando `phase_ms` con la latencia estimada, el
  desfase desaparece. **PATTERN no lleva fase**: SOS/semáforo
  arrancan desfasados la latencia íntegra (80 ms a 10 saltos,
  visible en semáforo). Recomendación: añadir fase al payload de
  patrón en la próxima revisión del protocolo, o aceptar el
  desfase en patrones.
- **Deriva de reloj** (relativa entre dos píxeles), sin resync:

  | Deriva rel. | Desfase en 10 min | 50 ms a los | Periodo 1 s a los |
  | --- | --- | --- | --- |
  | 20 ppm | 12 ms | 2500 s | 50 000 s |
  | 40 ppm | 24 ms | 1250 s (~21 min) | 25 000 s |
  | 100 ppm | 60 ms | 500 s | 10 000 s |
  | 1000 ppm | 600 ms | 50 s | 1000 s |
  | 10 000 ppm (1 %) | 6 s | 5 s | 100 s |

  Con cristal HSE en ambos extremos (±20 ppm típicos) lo esperable
  es ≤40 ppm relativos. Si algún píxel corriera con HSI (error ~%),
  la sincronía se pierde en segundos: otro motivo para confirmar
  el HSE en placa.
- **Resync**: reemitir la orden temporizada recoloca la fase al
  instante de llegada (simulado). Reemitir cada 60 s mantiene el
  desfase ≤2,4 ms a 40 ppm (≤6 ms a 100 ppm), más la latencia de
  llegada de la propia orden. El maestro debe calcular
  `phase_ms = (ahora - origen) % periodo`; reemitir siempre fase 0
  también resincroniza los píxeles entre sí, pero con un salto
  visible del patrón. Coste: una trama por minuto, despreciable.
  Alternativa futura: mensaje SYNC con tiempo del maestro (decisión
  de protocolo, no tomada aquí).
- Cuantificación de fase: tick de 1 ms ⇒ ±1 ms por píxel; el sueño
  WFI no añade más (despierta con SysTick).
- Patrones: SOS periodo 6800 ms, encendido 3000 ms (44 %);
  semáforo 3×1000 ms; cálido fijo. Breathe triángulo con pico a
  medio periodo. Corregido un borde: breathe con periodo 1
  dividía por cero (ahora mínimo 2; 0 = 1000 por defecto).
- Sin gamma: a límite de brillo 8, breathe solo produce 9 niveles
  distintos. El extremo bajo es grueso; si se quiere suavidad a
  brillo bajo, tabla gamma en el esclavo o en el maestro.
- El render solo avisa al cambiar el RGB: el WS2812B (30 µs con
  IRQ desactivadas) no se reenvía en reposo; en breathe de 2 s
  cambia cada ~10 ms. 30 µs ≪ byte a 19200 (520 µs), pero con 4
  enlaces recibiendo a la vez es latencia de ISR a vigilar.

## Consumo estimado por estado

Modelo en `tacmag_power.c` (no se enlaza en el firmware; es la
calculadora de tests/documentación). **Todas las constantes son
supuestos de orden de magnitud, no datos de datasheet ni medidas**:

| Supuesto | Nominal | Rango plausible |
| --- | --- | --- |
| MCU activo 96 MHz (USART/ADC/SysTick) | 18 mA | 12–30 mA |
| MCU en WFI (PLL y periféricos con reloj) | 9 mA | 5–15 mA |
| WS2812B en reposo (a 5 V, apagado) | 0,8 mA | 0,6–1 mA |
| WS2812B por canal a 255 | 20 mA | 12–20 mA |
| Pull-up 4,7 kΩ a 3,3 V con línea en bajo | 0,70 mA/enlace | exacto (3,3/4700) |
| Reposo del LDO 3,3 V | 0,05 mA | según regulador |

Raíl de malla 5 V, LED directo a 5 V, MCU vía LDO (un LDO pasa ~la
misma corriente que entrega; con buck, la parte de 3,3 V bajaría
~×0,66–0,75). En WFI se supone despierto el 3 % del tiempo
(trabajo por tick de 1 ms; a medir). Sin energía = 0 por regla de
producto (la realimentación por datos es otra cosa).

Por píxel (CPU durmiendo entre ticks salvo donde se indica):

| Estado | mA/píxel | 64 píxeles |
| --- | --- | --- |
| Reposo, LED off, bucle ocupado | 18,9 | 1,21 A |
| Reposo, LED off, WFI entre IRQ | 10,1 | 0,65 A |
| Blanco, límite de brillo 32 | 17,6 | 1,13 A |
| Blanco, límite 64 | 25,2 | 1,61 A |
| Blanco, límite 96 (defecto) | 32,7 | 2,09 A |
| Blanco, límite 128 | 40,2 | 2,58 A |
| Blanco 255 (sin límite) | 70,1 | 4,49 A |
| Rojo, límite 96 | 17,6 | — |
| Blink blanco96 (media 50 %) | 21,4 | — |
| SOS ámbar límite 96 (media 44 %) | 15,7 | — |

Lecturas:

- Dormir entre IRQ casi parte el reposo (−47 % nominal). El LED
  en reposo (0,8 mA) y el MCU dormido (9 mA supuestos) dominan el
  suelo: bajar el reloj (96 MHz es mucho para esto; 48/24 MHz
  recortaría el MCU, pero exige recalcular tiempos WS2812B) es la
  siguiente palanca si el reposo importa.
- El límite de brillo global es el presupuesto de corriente de la
  malla: 64 píxeles en blanco96 ya superan 5 V/2 A; 16 píxeles
  piden 0,52 A. El maestro debería fijar el límite según tamaño
  de fragmento y fuente.
- Pull-ups: en reposo las líneas están en alto y no consumen;
  cada línea en bajo suma 0,70 mA (tráfico breve, despreciable;
  un vecino caído sujetando la línea, no).
- Ejemplo ilustrativo de autonomía (supuesto: celda 3,7 V/2 Ah,
  boost al 85 % ⇒ ~1,26 Ah útiles a 5 V): 16 píxeles en reposo
  WFI ~7,8 h; en blanco96 ~2,4 h. Solo para dimensionar el módulo
  batería externo cuando toque.

## Cambios y tamaños

- Nuevos: `tacmag_touch.h/.c`, `tacmag_power.h/.c`,
  `tests/test_touch_sim.c`, `tests/test_light_phase.c`,
  `tests/test_power.c`.
- HAL: watchdog, WFI, esperas ADC acotadas, filtro TouchKey
  portable, diagnósticos; `main` alimenta watchdog y duerme.
- `board_config.h`: `TACMAG_ENABLE_WATCHDOG`, `TACMAG_ENABLE_SLEEP`,
  `TACMAG_TOUCH_SIGN`.
- Build chip: drivers IWDG/DBGMCU del SDK + `tacmag_touch.c`.
  `.bin` 9.956 → **10.720 B** (+764) de 64 KB; bss 4.280 →
  **4.316 B** de 20 KB; cero warnings. Variantes sin
  watchdog/sueño y con signo TouchKey también compilan.
- Tests host (`make -C firmware/ch32v203-node test`): 123 checks,
  0 fallos, con `-Wall -Wextra -Werror`.

## Solo hardware puede cerrar esto

1. Watchdog: provocar un cuelgue y ver reset+boot en ~2 s (medir el
   timeout real del LSI); que no resetee en operación normal ni
   con el depurador parado.
2. Sueño WFI: ráfaga RX en reposo sin overruns (`rx_drops`=0),
   latencia de toque, consumo en reposo con/sin
   `TACMAG_ENABLE_SLEEP`, y que el WFI con IRQ pendiente retorna
   como se espera en el QingKe.
3. TouchKey real: signo y magnitud de la desviación tras el
   difusor, escala de cuentas, ruido con LED encendido y al agarrar
   la pieza, falsos por humedad real. Fijar `TACMAG_TOUCH_SIGN` y
   reajustar umbral/carga-descarga si la desviación es <13 %.
4. Consumo real por estado (sustituir los supuestos del modelo):
   activo, WFI, LED por niveles, y corriente por contacto en una
   malla grande.
5. Reloj real: HSE 8 MHz de la WeAct y deriva ppm entre dos
   placas (decide el periodo de resync necesario).
6. Lo ya pendiente de antes: niveles/eco/colisiones de los 4
   enlaces, remapeo UART4, tiempos WS2812B con osciloscopio,
   realimentación a píxel sin energía.
