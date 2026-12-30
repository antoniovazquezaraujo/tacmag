# Presupuesto del prototipo físico TacMag

Actualizado 2026-12-29 tras la elección de chips (ver
`microcontroladores.md`):

- **Esclavo: CH32V203C8T6** — táctil capacitivo TouchKey integrado (sin
  TTP223), 4 USART (un vecino por UART hardware), sin radio, ~0,47 $ el
  chip en LCSC.
- **Maestro: RP2354A** en producto; para prototipar, **Raspberry Pi
  Pico 2** (RP2350 + flash externa, misma RAM de 520 KB).
- **Mecánica primero rígida** macho/hembra sin giro (norte/oeste macho,
  este/sur hembra, imanes Ø3×2 en el macho contra acero en la hembra);
  la bisagra giratoria queda para una segunda versión.

Precios orientativos consultados el 2026-12-29, sin envío salvo que se
diga, sujetos a stock e impuestos. Verificar antes de pedir. No se ha
comprado nada.

## Fase 1 — Electrónica con cables (1 maestro + 2 esclavos, luego 4–5)

Objetivo: que dos/tres piezas se alimenten, se hablen por los vecinos,
detecten el toque y enciendan el LED, sin carcasa ni imanes.

| Cant. | Qué pedir | Dónde / referencia de precio | Presupuesto |
| ---: | --- | --- | ---: |
| 4–5 | Placa dev CH32V203C8T6 tipo WeAct BluePill Plus (USB-C, LQFP-48, todos los pines) | AliExpress/WeAct ~3,3–3,8 $/ud; revendedores hasta ~9 $ | 15–30 € |
| 1 | Programador/depurador **WCH-LinkE** | Olimex (UE) 6,95 €; LaskaKit 6,45 € | 7–10 € |
| 1–2 | **Raspberry Pi Pico 2** (maestro + repuesto) | Lista 5 $; en España ~6–8 € (idealo desde 6,00 €, tiendas ~7,99 €) | 6–16 € |
| 1 | Tira/módulo LED **WS2812B** recortable (30 LED/m) o LED RGB direccionables sueltos | Tiendas maker/AliExpress | 8–15 € |
| 1 lote | Cables Dupont, placa perforada/protoboard, resistencias (330 Ω, 4,7 kΩ, 100–220 Ω, 1 MΩ para tacto por software), condensadores 100 µF/100 nF, polyfuses ~500 mA | Lote surtido | 15–30 € |
| 1 lote | Cinta/lámina de cobre, metacrilato o lámina translúcida fina (1–3 mm) | Electrodo TouchKey + difusor de prueba | 5–15 € |
| 2–3 | Módulos TTP223 (solo como respaldo para el tacto del maestro) | Pack barato | 3–6 € |
| 1 | Cargador/fuente 5 V ≥2 A (si no hay) | — | 0–15 € |
| — | Envíos fase 1 | 2–3 tiendas | 10–25 € |

**Total fase 1: ~70–135 €** (con 2 esclavos y sin fuente nueva, hacia
70–90 €; con 5 esclavos y repuestos, hacia el techo). Si ya hay cables,
resistencias, soldador y fuente, puede bajar a ~50–80 €.

Nota sobre placas CH32: la Adafruit QT Py CH32V203 (4,95 $ Adafruit,
4,70 £ The Pi Hut) usa el CH32V203**G6** en formato pequeño: cómoda,
pero expone menos pines; para probar 4 USART + TouchKey + LED conviene
la WeAct C8T6 con todos los pines fuera. Comprar 4–5 aunque la primera
prueba sea con 2: son baratas, alguna caerá en las pruebas y hacen
falta para tres en línea y 2×2/3×3.

## Fase 2 — Carcasas rígidas e imanes

Solo cuando la fase 1 funcione con cables.

| Cant. | Qué pedir | Dónde / referencia | Presupuesto |
| ---: | --- | --- | ---: |
| 100 | Imanes neodimio **Ø3×2 mm** (4 por píxel en la rígida: 2 por borde macho; 100 dan para ~25 píxeles y pérdidas) | Green Stuff World N52 100 uds 16,40 € / N35 16,02 € (super-hobby.es); AliExpress más barato | 8–17 € |
| 1 lote | Placas/lámina de **acero** fino (placas Ø3,4 mm o lámina 0,5–1 mm para recortar) para el fondo hembra | Ferretería/maker | 5–15 € |
| 100 | Pogo pins pequeños o láminas elásticas de contacto (alternativa a pads planos si falta presión) | AliExpress/maker | 10–25 € |
| 1 | Material impresión: PLA/PETG (si hay impresora) o servicio de impresión de 4–10 carcasas rígidas | Filamento 1 kg ~15–25 €; servicio según pieza | 15–60 € |
| 1 lote | Difusor translúcido (lámina acrílica/PC 1 mm), adhesivo, tornillos/insertos | — | 10–25 € |
| — | Envíos fase 2 | — | 5–20 € |

**Total fase 2: ~55–160 €**, según se imprima en casa o fuera. Con
impresora propia y AliExpress, ~55–90 €.

## Fase 3 — Después (no pedir aún)

- Módulo batería externo (celda, carga USB-C, botón táctil) cuando se
  conozca el consumo real.
- Módulo radio ESP32 y módulo sonido.
- PCB a medida 2×2 cm (JLCPCB/PCBWay + montaje SMD) cuando el diseño
  se cierre; ahí el coste por esclavo tiende al chip de 0,47 $ más
  LED, imanes, contactos y carcasa.

## Herramientas (si no las hay, no incluidas)

Soldador y estaño, multímetro, cables USB-C/micro-USB (Pico 2),
pelacables/alicates/pinzas. Muy recomendable: fuente de laboratorio con
límite de corriente para probar alimentación entre píxeles sin quemar
placas. Opcional: impresora 3D o acceso a una.

## Orden de compra recomendado

1. **Fase 1 mínima**: 1 Pico 2, 2 placas CH32V203C8T6, 1 WCH-LinkE,
   LED WS2812B y material básico. Probar 1 maestro + 2 esclavos con
   cables (ver plan en `prototipo-fisico.md`).
2. Si el enlace funciona: las placas CH32 restantes hasta 4–5 para
   tres en línea y 2×2.
3. **Fase 2**: imanes Ø3×2, acero, contactos e impresión de carcasas
   rígidas; probar acople macho/hembra con las manos.
4. Batería/radio/sonido al final, con consumo medido.

Así no se gasta en mecánica antes de validar que TouchKey, los 4 USART
y Lua funcionan.

## Fuentes de precios (2026-12-29)

- WeAct CH32V203C8T6 ~3,27–3,80 $: https://apr0t0.github.io/microchooser/board/weact-ch32v203/
- QT Py CH32V203 4,95 $ / 4,70 £: https://thepihut.com/collections/adafruit-development-boards/usb-style_usb-c?page=3
- WCH-LinkE Olimex 6,95 €: https://www.olimex.com/Products/RISC-V/WCH/WCH-LinkE/
- WCH-LinkE LaskaKit 6,45 €: https://www.laskakit.cz/en/usb-programator-a-debug-adapter-wch-linke-ro-1v3/
- Pico 2 en España desde 6,00 €: https://www.idealo.es/precios/207563406/raspberry-pi-pico-2-h-microcontrolador-rp235x-cortex-m33-microusb-sc1632.html
- Pico 2 ~7,99 €: https://bixoto.com/es/p/raspberry-pi-raspberry-pi-pico-2-b15awycx9f
- Imanes Ø3×2 N52 100 uds 16,40 €: https://www.super-hobby.es/products/Neodymium-Magnets-3x2mm-100-Units-N52.html
- Chip CH32V203C8T6 ~0,47 $ LCSC y resto de chips: `microcontroladores.md`.
