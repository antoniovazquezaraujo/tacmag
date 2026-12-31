> **Documento vigente de detalle** (2026-12-31). La especificación normativa y corta es [especificacion.md](especificacion.md); si hay conflicto, manda la especificación y el registro en [../decisiones.md](../decisiones.md).

# Presupuesto del prototipo físico TacMag

Actualizado 2026-12-29 tras la elección de chips (ver
`microcontroladores.md`):

- **Esclavo: CH32V203C8T6** — táctil capacitivo TouchKey integrado (sin
  TTP223), 4 USART (un vecino por UART hardware), sin radio, ~0,47 $ el
  chip en LCSC.
- **Maestro: RP2354A** en producto; para prototipar, **Raspberry Pi
  Pico 2** (RP2350 + flash externa, misma RAM de 520 KB).
- **Mecánica primero rígida** macho/hembra sin giro (norte/oeste macho,
  este/sur hembra, imanes de 4 × 3 × 3 mm en el macho contra acero en la hembra);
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
| 1 canal por extremo de cada `D` | Aislamiento bidireccional al apagar | Verificar `Ioff` en la ficha del componente | Por cotizar |
| 1 lote | Cables Dupont, placa perforada/protoboard, resistencias (330 Ω, 10 kΩ, 1 kΩ, 1 MΩ para tacto por software), condensadores 100 µF/100 nF, polyfuses ~500 mA | Lote surtido | 15–30 € |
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
| 100 | Bloques magnéticos de 4 × 3 × 3 mm, cuatro por píxel | Confirmar tolerancias y magnetización axial | Por cotizar |
| 1 lote | Acero de 3,6 × 3,2 × 0,8 mm, cuatro placas por píxel | Confirmar corte y acabado | Por cotizar |
| 100 | Pogo pins pequeños o láminas elásticas de contacto (alternativa a pads planos si falta presión) | AliExpress/maker | 10–25 € |
| 1 | Material impresión: PLA/PETG (si hay impresora) o servicio de impresión de 4–10 carcasas rígidas | Filamento 1 kg ~15–25 €; servicio según pieza | 15–60 € |
| 1 lote | Opal de 20 × 20 × 1 mm, muestra de 18 × 18 × 0,30 mm, adhesivo, tornillos/insertos | — | 10–25 € |
| — | Envíos fase 2 | — | 5–20 € |

El total de la fase 2 queda pendiente de cotizar los nuevos bloques y placas.

## Fase 3 — Después (no pedir aún)

- Módulo batería externo (celda, carga USB-C, botón táctil) cuando se
  conozca el consumo real. Cuántos prever, según la regla de
  alimentación distribuida de `modulos.md` (modelo 2026-12-30, celda
  650 mAh, 1 A/módulo): **1 para 3×3** (blanco pleno, ~1,6 h típicas),
  **2 para 5×5** (100 %, ~1,15 h) y **4 para 8×8** (79 %, ~0,9 h; 6
  para blanco pleno). Una sola batería no escala más allá de 4×4 sin
  recorte de brillo, así que el coste del módulo se multiplica por
  tamaño de malla: conviene que sea barato y repetible, no uno grande.
  Sin precio aún: no se ha pedido ni cotizado la celda.
- Módulo radio ESP32 y módulo sonido.
- PCB a medida de 18,4 × 18,4 mm (envolvente del CAD) (JLCPCB/PCBWay + montaje SMD) cuando el diseño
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
3. **Fase 2**: imanes de 4 × 3 × 3 mm, acero, contactos e impresión de carcasas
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
- Referencia histórica del formato anterior, imanes Ø3×2 N52 100 uds 16,40 €: https://www.super-hobby.es/products/Neodymium-Magnets-3x2mm-100-Units-N52.html
- Chip CH32V203C8T6 ~0,47 $ LCSC y resto de chips: `microcontroladores.md`.

## Compra fase 1 preparada (2026-12-30, sin comprar)

Enlaces y precios verificados en fichas el 2026-12-30; envío a España
estimado donde la tienda solo lo muestra en checkout. No se ha comprado
nada. Ojo: BricoGeek lista sin IVA (calculado +21% entre paréntesis).

| Qué | Oferta | Precio | Envío/plazo orientativo |
| --- | --- | ---: | --- |
| WeAct CH32V203**C8T6** ×5 (no G6; seleccionar variante) | AliExpress tienda oficial WeAct; ficha oficial https://www.weactstudio.com/en/products/ch32v203c8t6/ | ~3,27–3,80 $/ud | Choice 7–15 días; total ES por confirmar en ficha |
| WCH-LinkE ×1 | Olimex UE https://www.olimex.com/Products/RISC-V/WCH/WCH-LinkE/ | 6,95 € | DPD/FedEx Economy ~1 semana; coste en checkout |
| Pico 2 (sin W) ×1–2 | Bixoto ES https://bixoto.com/es/p/raspberry-pi-raspberry-pi-pico-2-b15awycx9f | 8,50 €/ud | 3,99 € envío; 12,49 € ×1 / 20,99 € ×2 puesto en casa |
| Tira WS2812B 30 LED/m 1 m | Electrónica Embajadores https://www.electronicaembajadores.com/es/Productos/Detalle/IITLZ30/iluminacion-y-senalizacion-general/retroiluminacion-led-monitores/ws2812b-tira-de-led-digital-autoadhesiva-rgb-30-leds-por-metro-equivalente-neopixel-1-m/ | 5,87 € IVA incl. | 6,75 € península, 48–72 h; pedido mínimo 12 € sin IVA |
| Dupont M-H/M-M/H-H 40 uds c/u | BricoGeek https://tienda.bricogeek.com/cables/1362-cables-dupont-macho-hembra-20-cm-40-unidades.html | ≈5,81 € los 3 tipos | 4,95 € envío <60 €, 24 h |
| Kit de resistencias de 1220 unidades (comprobar que incluya 330 Ω, 1 kΩ, 10 kΩ y 1 MΩ) | BricoGeek https://tienda.bricogeek.com/varios/1341-mega-pack-resistencias-1220-unidades-14-w-5.html | ≈14,40 € | idem |
| Kit condensadores (100 µF, 100 nF) | BricoGeek https://tienda.bricogeek.com/varios/1325-kit-de-condensadores-electroliticos-200-unidades.html | ≈5,45 € | idem; 100 nF electrolítico, no cerámico |
| Cinta cobre 5 mm×15 m | BricoGeek https://tienda.bricogeek.com/accesorios-robotica/793-cinta-de-cobre-adhesiva-5mm-15-metros.html | ≈6,96 € | idem |
| TTP223 ×3–10 respaldo maestro | BricoGeek https://tienda.bricogeek.com/pulsadores-y-teclados/2000-modulo-pulsador-tactil-ttp223.html | ≈0,30 €/ud | idem |
| Polyfuse 500 mA ×5 | TME ES https://www.tme.eu/es/details/ra050-60/fusibles-de-polimero-tht/ece/erf-ra05060z/ | 0,26 €/ud | envío 7,14 € 4–5 días; agrupar |
| Muestra de banco de metacrilato opalino de 2 mm (el CAD usa 1 mm) | PlanchasdePlastico https://planchasdeplastico.es/producto/metacrilato-xt-blanco-opalino-2-mm/ | desde 10,48 € | según medida/peso |
| Cargador 5 V/2 A (si no hay) | PcComponentes https://www.pccomponentes.com/aisens-a110-0853-cargador-usb-10w-alta-eficiencia-5v-2a-blanco | 4,53 € | envío por confirmar |
| Analizador lógico USB 8CH/24 MHz (sigrok fx2lafw) | Satkit ES https://satkit.com/analizador-logico-24mhz-8-canales-compatible-saleae | 10,90 € | envío en checkout; clon FX2, compatibilidad muy probable no declarada |

Totales orientativos puestos en casa:

- **Mínimo (1 maestro + 2 esclavos, con analizador, sin fuente ni
  difusor a medida): ~105–125 €**, según envío/IVA de AliExpress y
  Olimex y el relleno del pedido mínimo de Embajadores.
- **Recomendado (5 esclavos, 2 Pico 2, lote completo BricoGeek,
  difusor y cargador): ~140–175 €.**

La lógica de agrupar: BricoGeek en un pedido 24 h; Bixoto para Pico 2;
Olimex para WCH-LinkE; AliExpress solo para las WeAct (no hay fuente UE
clara de la C8T6); Satkit para el analizador en vez de osciloscopio.
Pendiente de navegador en vivo antes de pagar: total AliExpress con
dirección ES y variante C8T6 seleccionada, envío exacto Olimex y
Satkit, y stock Tiendatec/Kubii de Pico 2 (citadas a 5,95–6,00 € sin
verificar).
