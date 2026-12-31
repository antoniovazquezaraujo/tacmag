> **Documento vigente de detalle** (2026-12-31). La especificación normativa y corta es [especificacion.md](especificacion.md); si hay conflicto, manda la especificación y el registro en [../decisiones.md](../decisiones.md).

# Microcontroladores para maestro y esclavo

Objetivo: elegir chips que quepan en una pieza inicial de aproximadamente
25 × 25 mm, con LED RGB, electrodo capacitivo, imanes y contactos laterales.

## Requisitos

### Esclavo

- Firmware fijo: tacto, LED PWM, vecinos por cuatro lados, reenvío de
  mensajes, animaciones primitivas y energía.
- Necesita varios GPIO, temporizadores, UART/serie por hardware o software,
  entrada analógica o capacitiva y consumo bajo.
- No necesita radio ni ejecutar Lua.
- Debe ser barato porque habrá muchos.

### Maestro

- Todo lo del esclavo más USB-C, intérprete Lua en sandbox y
  almacenamiento de aplicaciones. Funciona por corriente/USB; para
  portátil necesita una o varias baterías externas en el circuito.
- **Sin batería ni radio integradas** (decisión de Antonio): energía y
  Bluetooth/Wi-Fi son módulos externos opcionales.
- Necesita más RAM/flash y mejor CPU que el esclavo, pero **no radio**:
  se reabre un chip barato sin radio también para el maestro.
- Habrá pocos, así que puede costar más.

### Módulo radio (opcional)

- Único pieza con Wi-Fi/Bluetooth y antena; pasarela al móvil/otro
  sistema e instalación inalámbrica de aplicaciones.
- No incluido de fábrica: solo quien lo acopla paga radio y consumo.

### Módulo batería

- Solo batería: celda, protección, carga por USB-C propio, indicador
  y botón táctil (pulsación larga enciende/apaga su salida).
- Varias a la vez en paralelo, con reparto sin corrientes inversas.

## Candidatos a evaluar

| Rol | Familia | Ventajas | Riesgos |
| --- | --- | --- | --- |
| Maestro | RP2040 / STM32 / AVR con memoria | Sin radio: barato, sin antena, Lua si RAM/flash bastan | Verificar Lua y USB en el modelo concreto |
| Maestro (prototipo) | ESP32-C3 | Cómodo para prototipar; radio sobra y va apagada | En producto pagaría radio no usada |
| Módulo radio | ESP32-S3/C3/C6 | Wi-Fi/Bluetooth, ecosistema enorme | Consumo y antena; solo en el módulo opcional |
| Esclavo | RP2040 | Barato, muchos GPIO, PIO útil para serie/PWM, buen ecosistema | Sin radio; consumo no es el más bajo; necesita flash externa |
| Esclavo | STM32G0/C0 | Pequeño, bajo consumo, UART/timers, versiones con touch | Ecosistema menos amable; disponibilidad/precio según modelo |
| Esclavo | CH32V003 | Muy barato y pequeño | Pocos GPIO/RAM; herramientas menos maduras |
| Esclavo | ATtiny moderno | Simple, bajo consumo, touch en algunos modelos | RAM/flash justas para protocolo y animaciones |

No dar ninguno por elegido sin comprobar precio, disponibilidad, encapsulado,
consumo real, número de pines útiles y facilidad de soldadura/prototipado.

## Prototipo físico inicial

No empezar miniaturizando. Primera prueba con placas de desarrollo o PCB
grandes y feas, de tres a cinco piezas, para validar:

1. Contactos laterales simétricos `+ D GND D +` e imanes.
2. Corriente, caída de tensión y calentamiento al alimentar vecinos.
3. Serie entre vecinos con errores, reintentos y deduplicación.
4. Detección de vecino y orientación al conectar/desconectar en caliente.
5. Toque capacitivo a través de la carcasa/difusor.
6. Brillo, consumo y autonomía con una o varias baterías externas; botón táctil de pulsación larga y carga USB-C de cada batería.
7. Flexión/folding sin perder contacto ni reiniciar píxeles.
8. Tamaño real cómodo para dedo: confirmar 25 × 25 mm.

## Decisión pendiente

Elegir pareja maestro/esclavo tras comparar:

- coste por esclavo en volumen;
- tamaño de encapsulado; antena solo en el módulo radio;
- consumo en reposo y con LED;
- facilidad de firmware en Rust/C;
- disponibilidad en España/UE;
- si conviene mismo chip para ambos por simplicidad aunque el esclavo salga
  algo más caro.

## Decisión inicial: mismo chip para maestro y esclavo

Para empezar se usará el mismo microcontrolador en maestro y esclavos.
Simplifica PCB, firmware, herramientas, repuestos y depuración. El esclavo
solo ejecutará el firmware fijo de nodo; el maestro añadirá USB y Lua.
La radio, si se prueba, va en su módulo externo o apagada en prototipo.

Candidato inicial: **ESP32-C3**.

Motivos:

- barato y fácil de encontrar en módulos y placas de desarrollo;
- Wi-Fi y Bluetooth LE disponibles si hicieran falta en prototipo, aunque en producto la radio es módulo externo;
- CPU RISC-V y memoria suficiente para probar Lua en el maestro;
- GPIO/PWM/UART/ADC suficientes para LED, tacto y cuatro vecinos;
- ecosistema ESP-IDF/Arduino amplio;
- mismo firmware base para todos los píxeles.

Riesgos a validar:

- RAM para Lua en el maestro;
- consumo del esclavo y del maestro sin radio;
- antena solo en el módulo radio, con zona libre de imanes/metal;
- número de pines útiles sin conflictos de arranque;
- tacto capacitivo fiable con el periférico disponible o por ADC/software.

Si el ESP32-C3 se queda corto en el maestro, el plan B es un chip sin
radio con más memoria para maestro/esclavos y ESP32 solo en el módulo
radio. La decisión de producto ya no obliga a radio en cada píxel.

## Lista inicial de prototipo feo

Para tres a cinco piezas grandes, sin miniaturizar:

- 5 placas de desarrollo ESP32-C3 o módulos equivalentes.
- LED RGB direccionable o LED RGB con PWM por pieza.
- Electrodo capacitivo: placa de cobre/PCB bajo difusor translúcido.
- Imanes pequeños de neodimio por lado.
- Contactos laterales: pogo pins o láminas elásticas, cinco por lado en
  orden simétrico `+ D GND D +`.
- Fuente USB para el maestro y módulo(s) batería externos con USB-C de carga y botón táctil, regulador 3,3 V por pieza si hace
  falta y protección/limitación de corriente por arista.
- Resistencias serie y protección ESD en líneas de datos expuestas.
- Condensadores locales para conexión en caliente.
- Carcasa impresa o metacrilato difusor para probar tacto y luz.

Primera prueba: dos piezas que se reconocen, se alimentan y se envían un
toque; después tres en línea y un 2×2.

## Investigación 2026-12-29: radio y batería externas

Precios orientativos en USD, consultados el 2026-12-29 en distribuidores
(LCSC, ST eStore, DigiKey, Pimoroni/The Pi Hut y lista Raspberry Pi); sin
IVA/envío y sujetos a stock. «Volumen» = carrete o tramo alto publicado.

| Chip | Rol | CPU / RAM / flash | GPIO / encapsulado | Táctil integrado | Precio orientativo | Notas |
| --- | --- | --- | --- | --- | --- | --- |
| **CH32V203C8T6** (WCH) | Esclavo | RISC-V 144 MHz / 20 KB / 64 KB rápidos + resto hasta 224 KB | 37 I/O, LQFP-48 7×7 mm; 4 USART, USB | **Sí, TouchKey** (10 canales en esta variante) | LCSC ~0,47 $ (unidad/tramo bajo) | Sin radio. 4 USART = un vecino por UART hardware. Placas WeAct/QT Py (G6) ~5 $/4,70 £. Herramientas WCH-LinkE/MounRiver, ecosistema menor que STM32/RP. |
| CH32V203G6U6/G8R6 | Esclavo mini | RISC-V 144 MHz / 10–20 KB / 32–64 KB | QFN-28 4×4 mm, ~24 I/O | Sí, TouchKey | LCSC ~0,40–0,42 $ | Para miniaturizar tras validar pines/UART disponibles en el encapsulado. |
| CH32V003F4P6 | Esclavo mínimo | RISC-V 48 MHz / 2 KB / 16 KB | 18 I/O, TSSOP-20 o QFN-20 3×3 | No (ADC/software) | ~0,29 $ unidad, ~0,14 $ a 4.000 (LCSC, snapshot 2026-08) | Baratísimo, pero 2 KB RAM/16 KB flash justos para protocolo+animaciones+actualización; 1 UART. Solo si el firmware cabe holgado. |
| PY32F030K28 | Esclavo | Cortex-M0+ 48 MHz / 8 KB / 64 KB | 30 I/O, LQFP/QFN-32 | No | ~0,41 $ QFN-32; variantes ~0,16–0,19 $ en volumen | Muy barato, 1,7–5,5 V, 2 USART. Sin táctil ni USB; documentación/herramientas Puya. |
| STM32G071/G081 | Esclavo | Cortex-M0+ 64 MHz / 36 KB / 128 KB | UFQFPN-32 5×5 o 48 7×7 | **No** (G0 no lleva TSC) | ST: G081CBU6 ~1,88 $/10k; G081KBU6 ~2,05 $/10k | Ecosistema excelente y bajo consumo, pero precio ~4× CH32V203 y tacto externo/software. |
| STM32L051 | Esclavo | Cortex-M0+ 32 MHz / 8 KB / 64 KB | LQFP-32/48, WLCSP-36 | **Sí, TSC** | DigiKey 3,35 $/1, 1,76 $/500, 1,59 $/5.000 (WLCSP) | Ultra bajo consumo (88 µA/MHz, Stop 0,4 µA), pero caro y RAM justa. TSC también en L0/L4/F0/F3/U0, no en G0/C0. |
| ATtiny3217 | Esclavo | AVR 20 MHz / 2 KB / 32 KB | 22 I/O, VQFN-24 4×4 | **Sí, PTC QTouch** | Mouser ES ~1,15 €; ~0,90–1,20 $ volumen | Táctil muy bueno y 1,8–5,5 V, pero 2 KB RAM y 1 USART: firmware muy justo. |
| RP2040 | Esclavo/maestro | 2×M0+ 133 MHz / 264 KB / flash externa | 30 GPIO, QFN-56 7×7; PIO, USB | No | ~0,74 $ carrete 3.400; pack 5 por 3,80 £ | PIO ideal para 4 vecinos/WS2812; necesita flash externa y cristal; consumo mayor que STM32L0/CH32 en reposo. |
| **RP2354A** | **Maestro** | 2×M33 o RISC-V 150 MHz / **520 KB / 2 MB internos** | 30 GPIO, QFN-60 7×7; PIO, USB | No | Lista Raspberry Pi: 1,30 $ unidad, 1,00 $ carrete 3.400 | Sin radio, RAM de sobra para Lua sandbox + apps, flash interna (sin chip extra). Pico 2 (RP2350) desde 5 $/4 £ para prototipo. Tacto del maestro: software por ADC/GPIO o TTP223, a validar. |
| RP2350A (sin flash) | Maestro/esclavo único | Igual, flash externa | 30 GPIO, QFN-60 | No | 1,10 $ unidad, 0,80 $ carrete | Mismo chip en todos simplifica, pero esclavo paga RAM/flash externa y sin táctil integrado. |
| ESP32-C3 (referencia) | Prototipo/radio | RISC-V 160 MHz / 400 KB / 4 MB en variantes FH4 | ~15 GPIO útiles, QFN-32 | **No** | Chip LCSC ~1,20–1,39 $; módulo WROOM-02 3,06 $/1, 2,06 $/1.300 | Radio sobra en píxel; necesita TTP223. Bueno para prototipo ya empezado y módulo radio. |
| ESP32-S3(R8) | Maestro plan B / radio | 2×LX7 240 MHz / 512 KB (+8 MB PSRAM R8) / flash ext. o FN8 8 MB | 45 GPIO, QFN-56 7×7; USB | **Sí** | Chip ~1,71–2,81 $ según tramo/distribuidor; R8 LCSC ~2,08 $ | Lua holgado y táctil integrado, pero radio integrada no deseada en maestro y consumo alto si se enciende. |
| CH32V307WCU6/RCT6 | Maestro plan B | RISC-V+FPU 144 MHz / 64 KB (hasta 128 KB cambiando flash) / 256 KB | QFN-68 8×8 o LQFP-64 10×10; 8 UART, USB HS | **Sí, TouchKey 16** | ~3,22–3,49 $ unidad, ~2,71 $/100 (RCT6) | Misma familia que el esclavo y táctil, pero Lua justo (recomendación clásica eLua: ≥64 KB RAM y ≥256 KB flash) y encapsulado grande. |
| nRF52 | — | Cortex-M4 + BLE | — | No | — | Descartado: radio en cada píxel, justo lo que se sacó a módulo externo. |

### Recomendación

- **Esclavo: CH32V203C8T6.** Es el único barato con todo a la vez:
  TouchKey integrado (sin TTP223), 4 USART para los cuatro vecinos,
  20 KB RAM/64 KB flash rápidos, USB para depurar/actualizar, LQFP-48
  soldable en prototipo y ~0,47 $ en LCSC. Sin radio. Cuando el diseño
  se cierre, valorar G6/G8 en QFN-28 4×4 (~0,40 $) si los pines bastan.
- **Maestro: RP2354A.** 520 KB RAM y 2 MB flash internos para Lua en
  sandbox, catálogo de apps y estado global sin apreturas; USB nativo;
  PIO para vecinos/WS2812; ~1,00 $ en carrete. Su punto débil es el
  tacto propio del maestro (también es píxel): probar primero detección
  capacitiva por software (carga/descarga con GPIO+ADC) y, si no es
  fiable tras el difusor, TTP223 solo en el maestro.
- **Plan B maestro: ESP32-S3** si el tacto por software/TTP223 falla o
  Lua+API pide más: táctil integrado y ecosistema enorme, aceptando
  radio apagada en el maestro o relegándolo a módulo radio. Segunda
  alternativa: CH32V307 si se prefiere una sola familia WCH y Lua cabe
  recortado en 64–128 KB RAM.
- **Plan B esclavo:** RP2350A en todos los píxeles si se prioriza un
  solo chip/firmware y PIO, pagando ~0,80 $+flash y tacto por software;
  STM32L051 si el consumo en reposo manda sobre el precio.

### Qué validar antes de cerrar

1. TouchKey del CH32V203 tras difusor/carcasa reales: sensibilidad,
   falsos toques al agarrar, calibración con LED encendido y vecinos.
2. 4 USART half-duplex a la vez (open-drain, pull-ups, reenvío) a
   19.200 baudios y margen para subir; errores al conectar en caliente.
3. Consumo real esclavo/maestro en reposo, con LED y animando; corriente
   por contacto y caída en mallas grandes.
4. Lua en RP2354A: tamaño del intérprete+API, heap por aplicación,
   límites de instrucciones/memoria del sandbox e instalación por USB.
5. Tacto del maestro RP2354A por software frente a TTP223.
6. Herramientas WCH (WCH-LinkE, MounRiver/gcc RISC-V) en el flujo de
   trabajo; disponibilidad UE/LCSC y JLCPCB de CH32V203C8T6 y RP2354A
   (stepping A4 en RP2350/RP2354).
7. Encapsulado y altura en 25 × 25 mm con LED, electrodo, imanes y
   contactos; LQFP-48/QFN-60 caben, pero hay que rutear la PCB.

### Fuentes (consultadas 2026-12-29)

- LCSC CH32V203C8T6: https://www.lcsc.com/product-detail/C3001172.html
- LCSC CH32V203G6U6: https://www.lcsc.com/product-detail/Microcontrollers-MCU-MPU-SOC_WCH-Jiangsu-Qin-Heng-CH32V203G6U6_C5142280.html
- Datasheet CH32V203 (TouchKey, 4 USART): https://ch32-riscv-ug.github.io/CH32V20x/datasheet_en/CH32V203DS0.PDF
- Precios RP2350/RP2354 lista Raspberry Pi: https://electroniccomponent.com/rp2350-deep-dive-dual-core-cortex-m33-risc-v/
- Pico 2 desde 5 $: https://www.raspberrypi.com/products/raspberry-pi-pico-2/?ref=openhardware.directory
- RP2040 pack/precio: https://thepihut.com/products/raspberry-pi-rp2040-microcontroller
- ST eStore STM32G0: https://estore.st.com/en/products/microcontrollers-microprocessors/stm32-32-bit-arm-cortex-mcus/stm32-mainstream-mcus/stm32g0-series-page25.html?p=26
- TSC en series STM32 (L0 sí, G0 no): https://wiki.st.com/stm32mcu/wiki/Touch_sensing_overview
- DigiKey STM32L051T8Y6TR: https://www.digikey.com/en/products/detail/stmicroelectronics/STM32L051T8Y6TR/5268323
- Mouser ES ATtiny3217: https://www.mouser.es/en/ProductDetail/Microchip-Technology/ATTINY3217-MF?qs=3HJ2avRr9PKJzTr7E4eP4w%3D%3D
- LCSC ESP32-C3: https://www.lcsc.com/product-detail/C2838500.html
- LCSC ESP32-S3R8: https://www.lcsc.com/product-detail/C2913194.html
- CH32V307 precios/encapsulados: https://apr0t0.github.io/microchooser/mcu/ch32v307/
- PY32F030: https://apr0t0.github.io/microchooser/mcu/py32f030/
- CH32V003: https://apr0t0.github.io/microchooser/mcu/ch32v003/

## Investigación 2026-12-31: maestro con táctil integrado y sin radio

Pregunta de Antonio: ¿hay un chip como el ESP32-S3 (táctil capacitivo
integrado, memoria para Lua y USB) pero **sin radio**? Sí, varios. El
problema no es que no existan: es el precio y, en algunos, el
encapsulado. Todos los de abajo son sin radio.

Requisitos aplicados: táctil capacitivo por hardware, RAM suficiente
para el sandbox Lua actual (límite de 192 KB por aplicación, así que
256 KB es el suelo práctico), flash para firmware + catálogo, USB
device, cuatro vecinos serie y encapsulado que quepa en 25 × 25 mm.
Precios orientativos consultados el 2026-12-31, sin IVA/envío.

| Chip | Táctil | RAM / flash | USB / serie vecinos | Encapsulado | Precio | Veredicto |
| --- | --- | --- | --- | --- | --- | --- |
| **STM32U535CE** (ST) | TSC, hasta 20 canales familia | 274 KB / 512 KB | USB FS device/host; 5 USART/UART/LPUART familia | LQFP-48 7×7, 37 I/O | ~4,2–5,3 $ en decenas; ~8 $ unidad | **Mejor candidato sin radio**: cumple todo en encapsulado soldable. Verificar pinmux simultáneo TSC+USB+4 UART+LED en 48 pines |
| STM32L4P5CE (ST) | TSC, 9 canales en QFN-48 | 320 KB / 512 KB | USB OTG FS; 3 USART + 2 UART + LPUART familia | UFQFPN-48 7×7, 38 I/O | ~6,7 $/1.000; ~10,9 $ unidad ST | Cumple, más RAM que U535, pero más caro y QFN |
| STM32L4R5 (ST) | TSC, hasta 24 canales | 640 KB / 1–2 MB | USB OTG FS; 6 USART | BGA/WLCSP pequeños o LQFP-100 14×14 | ~8,8–10 $ volumen | Sobrado de memoria; precio y BGA/LQFP grande lo descartan salvo necesidad |
| Renesas RA6M5 | CTSU, 20 canales en BGA-144 | 512 KB / 1,5 MB | USB FS; 10 SCI/UART | LFBGA-144 7×7 (o LQFP 14×14+) | ~7,0 $ Renesas | Cumple de sobra; BGA complica PCB/soldadura y ecosistema FSP nuevo |
| Infineon PSoC 6 CY8C6247 | CapSense, de lo mejor en táctil | 288 KB / 1 MB | USB FS; SCB serie (UART/SPI/I2C) | VFBGA-124 9×9 o WLCSP-80 | ~6,3–8,4 $ según tramo | Táctil excelente; BGA/WLCSP y ecosistema ModusToolbox |
| CH32V307WCU6 (WCH) | TouchKey 16 canales | 64 KB, hasta 128 KB cambiando flash / 256 KB | USB HS+FS; 8 USART | QFN-68 8×8 | ~3,2 $ | Misma familia que el esclavo y barato, pero 128 KB no deja sitio al sandbox de 192 KB: Lua recortado |
| Renesas RA4M2 | CTSU 4–12 canales según encapsulado | 128 KB / 256–512 KB | USB FS; 6 SCI/UART | LQFP/QFN-48 7×7 | ~2,2 $/1.000; ~4,4 € unidad | Barato y pequeño, mismo problema: 128 KB RAM |
| Microchip PIC32MZ EF | CTMU (medida de tiempo de carga, no controlador táctil dedicado) | 512 KB / 2 MB | USB HS; UART múltiples | TQFP-64 10×10 | ~16–20 $ | Cumple en papel; caro, MIPS y tacto menos directo |
| NXP MCX N947 | TSI | 512 KB / 2 MB | USB FS+HS; LPUART múltiples | HLQFP-100 / VFBGA-184 | ~15 $ orden de magnitud | Sin encapsulado pequeño útil para 25 × 25 mm |

### Comparación con lo actual

- **RP2354A (maestro actual)**: 520 KB RAM, 2 MB flash, USB, PIO para
  vecinos, QFN-60 7×7, ~1,00 $ en carrete. Todo mejor y más barato
  excepto una cosa: no tiene táctil integrado.
- **ESP32-S3 (plan B)**: táctil integrado, 512 KB RAM, USB, ~2 $.
  Cumple todo menos la decisión de Antonio: lleva radio dentro.
- **STM32U535CE**: es el ESP32-S3 sin radio que se buscaba, a cambio
  de pagar ~4–8 $ en vez de ~1–2 $ y de rehacer el HAL del maestro
  (hoy Pico SDK/PIO; en STM32 sería HAL/LL y UART hardware).

### Recomendación honesta

No cambiar de maestro todavía. El RP2354A solo pierde en el tacto
propio, y eso se resuelve en orden: tacto por software (GPIO+ADC) y,
si no es fiable tras el difusor, un chip táctil dedicado solo en el
maestro, que cuesta céntimos. Cambiar a STM32U535CE multiplicaría el
precio del maestro por cuatro o más y obligaría a portar firmware,
USB y vecinos para ganar un periférico.

Si en hardware el tacto del maestro resulta inaceptable incluso con
chip dedicado, el sustituto sin radio es **STM32U535CE** (o L4P5CE si
se quiere más RAM), no el ESP32-S3: así la radio sigue siendo módulo
externo opcional, como decidió Antonio. Antes de adoptarlo habría
que verificar el pinmux completo en LQFP-48: TSC + USB + 4 UART de
vecino + LED + depuración a la vez.

### Fuentes (consultadas 2026-12-31)

- STM32U535CB/CE, TSC, 274 KB, USB, 5 USART, LQFP-48 y precios ST:
  https://estore.st.com/en/stm32u535cbt6-cpn.html
- STM32U535CET6Q precio DigiKey: https://www.digikey.com:443/en/products/detail/stmicroelectronics/STM32U535CET6Q/21349102?s=N4Ig7CBcoIYE5QIwA5EGYA0IYBcmZAAcBLKAJnQBZkBOANjAF9Gg
- STM32L4P5CEU6, 320 KB, TSC, UFQFPN-48 y precios ST:
  https://estore.st.com/en/stm32l4p5ceu6-cpn.html
- STM32L4R5, 640 KB, TSC, 6 USART y precios ST:
  https://estore.st.com/en/stm32l4r5vgt6-cpn.html
- Renesas RA6M5 BGA-144, CTSU, 512 KB y precio:
  https://www.renesas.com/en/products/ra6m5/part-details/r7fa6m5bg2cbm-bc0
- Renesas RA4M2, CTSU, 128 KB, paquetes y precio:
  https://www.renesas.com/en/products/ra4m2?prerender=1
- PSoC 6 CY8C6247, CapSense, 288 KB, BGA-124 y precios DigiKey:
  https://www.digikey.com/en/products/detail/infineon-technologies/CY8C6247BZI-D54/9829910
- CH32V307, TouchKey, 128 KB máx. y precios:
  https://apr0t0.github.io/microchooser/mcu/ch32v307/
- PIC32MZ, CTMU, 512 KB y precio TQFP-64:
  https://www.newark.com/microchip/pic32mz2048efg064-i-pt/mcu-32bit-32mhz-tqfp-64/dp/31AC1298
- NXP: LPC55 sin TSI, MCX N con TSI:
  https://www.nxp.jp/docs/en/application-note/AN14249.pdf
