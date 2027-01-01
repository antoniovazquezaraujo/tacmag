> **Documento vigente de detalle** (2026-12-31). La especificación normativa y corta es [especificacion.md](especificacion.md); si hay conflicto, manda la especificación y el registro en [../decisiones.md](../decisiones.md).

# Prototipo físico TacMag: CH32V203 + Pico 2, rígido primero

Actualizado 2026-12-31. Objetivo: validar con placas de desarrollo y
cables, antes de carcasa e imanes, que las piezas elegidas hacen lo que
el diseño promete. Prototipo feo y grande; la miniaturización a 25 × 25 mm
viene después con PCB a medida.

Para el primer montaje, consultar la [guía visual y el plano eléctrico de banco B0](../../hardware/banco/README.md). Son una propuesta de interconexión de las placas de desarrollo, pendiente de revisión y ensayo físico.

Decisiones que esto respeta:

- **Esclavo CH32V203C8T6**: TouchKey capacitivo integrado, 4 USART,
  sin radio, ~0,47 $ el chip. Firmware fijo de nodo.
- **Maestro RP2354A** en producto; prototipo con **Pico 2** (RP2350,
  520 KB RAM, flash externa): ejecuta la aplicación Lua y mantiene el
  estado global. Sin radio ni batería integradas (módulos externos).
- **Mecánica rígida primero**: macho norte/oeste, hembra este/sur,
  orientación fija, píxeles pegados. La bisagra giratoria, después.
- Sin USB ni batería encendida, el fragmento queda apagado: no se
  enciende ni responde al toque.
- Funciona desde un píxel (maestro solo = lamparita); tres en raya sí,
  ajedrez aparcado.

Lista de compra y fases: `presupuesto-prototipo.md`. Elección de chips
y fuentes: `microcontroladores.md`. Mecánica rígida/bisagra:
`peso-y-mecanica.md`.

## Qué cambia respecto al prototipo ESP32-C3 anterior

- Ya **no hace falta TTP223 por píxel**: el CH32V203 trae TouchKey. Solo
  quedan 2–3 TTP223 como respaldo para el tacto del maestro.
- Ya no es el mismo chip en maestro y esclavos: dos firmware (nodo
  CH32 en C/RISC-V y maestro RP2350 con Lua), dos herramientas
  (WCH-LinkE/MounRiver o gcc RISC-V; Pico SDK).
- El esclavo tiene **un UART hardware por vecino** (4 USART): no hay
  que bit-banguear cuatro lados como en el plan C3, si el pinmux deja
  sacar los 4 USART a la vez junto a TouchKey y LED (a verificar).
- El maestro pierde el tacto integrado: hay que probar detección
  capacitiva por software en el RP2350 (carga/descarga GPIO+ADC) o
  TTP223 solo en él.

## Asignación de funciones a verificar en el pinmux

No fijar pines hasta contrastar datasheet y placa concreta (WeAct
BluePill Plus CH32V203C8T6 y Pico 2). Funciones necesarias:

### Esclavo CH32V203C8T6

| Función | Necesidad | A verificar |
| --- | --- | --- |
| Vecino norte/este/sur/oeste | 4 USART, half-duplex 1 hilo por lado si el USART lo soporta (modo single-wire/open-drain) o TX+RX unidos con resistencia | Que los 4 USART coexistan con TouchKey, LED y USB; niveles y pull-ups |
| Toque | 1 canal TouchKey a electrodo de cobre bajo difusor | Canal libre tras asignar USART; sensibilidad tras 1–3 mm de plástico |
| LED | WS2812B (timer/DMA o bit-bang) o RGB PWM | Que no rompa la recepción USART (interrupciones) |
| Depuración | WCH-LinkE (SWD-like de WCH) + USB si queda libre | Pines de depuración no robados por vecinos |
| Energía | Medida de raíl por ADC (opcional) | Divisor y canal ADC libre |

### Maestro Pico 2 (RP2350)

| Función | Necesidad | A verificar |
| --- | --- | --- |
| Vecinos | PIO para 4 enlaces serie half-duplex (o UART hardware + PIO) | PIO suficiente junto a WS2812 |
| Toque propio | GPIO+ADC por software (electrodo + resistencia ~1 MΩ) o TTP223 | Fiabilidad tras difusor, falsos toques, ruido del LED |
| LED | WS2812B por PIO | — |
| Lua | Intérprete + API `tacmag` en sandbox, apps en flash | Tamaño, heap por app, límites de instrucciones |
| USB de Pico 2 | Programación y consola | Las apps llegan por la [pasarela](usb.md) |

## Alimentación y protección

El montaje con placas de desarrollo es una prueba de banco. El USB de
la Pico 2 sirve para programar y depurar. La [pasarela USB-C](usb.md)
gestiona la entrada de alimentación y la instalación de aplicaciones
en el formato de 25 mm. No combinar VBUS de las placas con el raíl
alimentado por la pasarela.

- Raíl común de **5 V** entre piezas (contactos `+` duplicados en el
  borde `+ GND D GND +`) y masa común; cada placa regula sus 3,3 V.
  WS2812B-V6 a 5 V, con el traductor SN74LVC1T45 del plano B0 para
  independizarse del umbral de entrada de la revisión del LED.
- Para el banco sin pasarela, usar una **única fuente externa regulada de
  5 V CC, con corriente limitada**, y masa común. Cada rama lleva un
  polyfuse candidato de 500 mA. En la Pico 2 conectar los 5 V protegidos
  a VSYS (pin físico 39) mediante D1 Schottky, ánodo hacia el raíl y
  cátodo hacia VSYS. **VBUS (pin 40) queda sin cable; nunca alimentar los
  esclavos desde VBUS de la Pico.** USB de Pico únicamente para depuración
  con banco activo; retirarlo antes de apagar la fuente.
- Cada WeAct recibe 5 V en su propia cabecera 5V y GND. No conectar su
  USB ni VCC del WCH-LinkE durante el ensayo; grabar cada placa por
  separado y desconectada del banco. No unir los 3V3 locales entre sí.
- Protección de cada rama: polyfuse ~500 mA, 100 µF + 100 nF cerca del
  LED, 330 Ω en serie con DIN; el límite de corriente de la fuente
  es la protección inicial. Apagar antes de cambiar cables.
- En **cada extremo de cada línea `D`**, coloca un pull-up externo de
  **10 kΩ** a los 3,3 V locales del lado del microcontrolador. Entre ese
  nodo y el contacto intercala un interruptor bidireccional con aislamiento
  al apagar y, del lado del contacto, una resistencia de **1 kΩ en serie**.
  Comprueba que el interruptor especifica la fuga `Ioff` sin alimentación.
  Véase la [guía del CH32](../../firmware/ch32v203-node/ch32/README.md).
- **Realimentación por datos**: una pieza sin energía unida a otra
  encendida no debe encenderse «a medias» por los pull-ups/protecciones
  del pin. Es regla de producto: comprobarlo explícitamente.
- El WS2812B-V6 consume hasta ~36 mA a blanco máximo; otras revisiones
  pueden alcanzar 60 mA. Limitar brillo por firmware y dimensionar la
  fuente de banco según el consumo medido. No usar USB del PC como
  fuente del raíl común.

## Cableado de la primera prueba (1 maestro + 2 esclavos)

Por pieza: placa (Pico 2 o WeAct CH32V203), LED WS2812B, electrodo de
cobre bajo lámina translúcida, resistencias/condensadores de arriba;
polyfuse en cada rama. Los números físicos del WS2812B-V6 (5050) son
1 VDD, 2 DOUT (libre), 3 VSS y 4 DIN; si se usa una tira o módulo
montado, cablear por sus etiquetas, no por esos números.

Distribuir alimentación en estrella desde la fuente y simular únicamente
las líneas D de los bordes. Los contactos físicos `+ GND D GND +`
duplicados se prueban después, en la fase 2.

| Desde | Hasta | Notas |
| --- | --- | --- |
| Fuente externa 5 V | Pico VSYS 39 vía F1 y D1 | VBUS 40 sin cable |
| Fuente externa 5 V | WeAct S1 5V vía F2, S2 5V vía F3 | Ramas independientes |
| M GP3 (E) | S1 PB0 (O) | D12 |
| S1 PA2 (E) | S2 PB0 (O) | D23 |
| GND de la fuente | GND de cada placa | Masa común imprescindible |

En los dos extremos de cada D, aplicar pull-up de 10 kΩ a 3,3 V local
del lado MCU → aislamiento al apagar → serie de 1 kΩ → D, según el
plano B0. No conectar ninguno de los D a 5 V.

Antes de alimentar: multímetro entre 5 V y GND en cada pieza (sin
corto), y revisar que ningún electrodo/LED está a 5 V por error.

## Firmware

- `firmware/common/`: codec del protocolo v0 en C99 portable con tests
  (reutilizable en CH32 y RP2350).
- El [firmware del esclavo CH32V203](../../firmware/ch32v203-node/README.md)
  implementa el reenvío, la deduplicación y las animaciones. La
  [adaptación a la placa](../../firmware/ch32v203-node/ch32/README.md)
  incluye TouchKey, cuatro enlaces serie y el LED. Queda medir en placa
  la sensibilidad, los tiempos y las colisiones.
- Maestro RP2350: Pico SDK + Lua sandbox + API `tacmag`; al principio,
  demo mínima (toque en esclavo → cambia su color) y luego las apps
  Lua de ejemplo (tres en raya, IntelliLamp, letras).

## Plan de pruebas paso a paso

### Fase 1a — Una placa de cada, solas

1. **Esclavo solo**: grabar con WCH-LinkE, consola/depuración viva,
   parpadeo LED local. Confirmar herramientas (MounRiver/gcc) y tiempos.
2. **TouchKey solo**: electrodo de cobre + lámina 1–3 mm; toque con
   dedo, falsos toques al agarrar, calibración al encender sin tocar,
   con LED encendido al lado (ruido).
3. **Maestro solo**: Pico 2 con Lua mínimo y API `tacmag` recortada;
   IntelliLamp de un píxel. Medir tamaño intérprete+API y heap.
4. **Tacto del maestro por software**: electrodo + ~1 MΩ, medida
   carga/descarga GPIO+ADC tras difusor; si no es fiable, TTP223 y
   anotar el coste en sitio/céntimos solo en el maestro.

### Fase 1b — Dos y tres piezas con cables

5. **Maestro + 1 esclavo, fuente externa común y D12**: con la fuente
   apagada conectar masa y datos. Encender con corriente limitada y
   comprobar HELLO/HEARTBEAT, vecino detectado, toque en esclavo →
   orden de luz del maestro. Contar errores de trama a 19.200 baudios.
6. **Dos ramas de alimentación protegidas** (Pico por VSYS a través de
   D1, WeAct por su 5V; sin USB en la WeAct): medir tensión, corriente,
   calentamiento y resets. Apagar para separar o unir. Dejar las
   pruebas de conexión en caliente para un ensayo posterior instrumentado.
7. **Regla de oro**: esclavo sin alimentación: apagado, no
   responde. El ensayo de aislamiento de una rama apagada debe comprobar
   después, con instrumentación, que D no la realimenta a medias.
8. **Tres en línea** (maestro + 2 esclavos): el toque del extremo
   llega por reenvío; la orden vuelve; sin tormentas de duplicados.
9. **4 USART a la vez**: esclavo central con vecinos en varios lados
   (o 2×2 con la cuarta placa): descubrimiento por lado, orientación
   macho/hembra coherente, tiempos toque→luz, subir velocidad si sobra
   margen.
10. **Lua de verdad**: tres en raya y letras corriendo en el maestro
    sobre la malla cableada; instalar una app por la pasarela USB-C; límites del
    sandbox (una app que se cuelga no tumba el maestro).

### Fase 2 — Carcasas rígidas

11. Imprimir 2 carcasas rígidas de 25 × 25 × 10 mm (sondas `marco` y `marco-maestro` del [CAD](../../cad/README.md), con las lengüetas de la sonda `lengueta`),
    imanes de 4 × 3 × 3 mm en el macho, acero en la hembra, pads/pogo de
    contacto: fuerza de acople, pelado, presión de contacto, guía del
    nervio con holgura de 0,30 mm por lado, separar a mano sin arrancar difusores.
12. Repetir pruebas 5–8 con piezas en carcasa: TouchKey tras el
    difusor real, microcortes al acoplar torcido, cortos entre pads,
    ciclos de acople hasta que un contacto falle.
13. 3×3 rígido si hay placas: consumo total, caída de tensión por
    salto, calentamiento de contactos `+`.

### Después

14. Módulo batería externo (carga USB-C, pulsación larga enciende/
    apaga el sistema, varias en paralelo) con consumo ya medido.
15. Módulos radio y sonido; bisagra giratoria como segunda mecánica.

## Riesgos principales

- **Pinmux CH32V203**: que 4 USART + TouchKey + LED + depuración no
  quepan a la vez en la placa C8T6 (mitigación: la variante es la de
  48 pines; si un lado va por software, que sea uno solo).
- **TouchKey tras difusor real**: sensibilidad, falsos toques al
  agarrar la malla, deriva con temperatura/humedad, ruido del LED.
- **Tacto del maestro** sin periférico: el método por software puede
  ser frágil; plan B TTP223 en el maestro o maestro ESP32-S3.
- **Herramientas WCH**: ecosistema menor que RP/STM32; WCH-LinkE y
  MounRiver/gcc deben encajar en el flujo antes de enamorarse del chip.
- **Realimentación y cortos** al acoplar: datos, USB simultáneo,
  contactos expuestos tocados con dedos, acople torcido en la rígida.
- **Corriente por contacto** y caída al crecer la malla; verificar el
  traductor de nivel y el pinout del LED/módulo concreto.
- **Fuerza del bloque de 4 × 3 × 3 mm contra acero**: puede quedarse corta para presión
  de contacto/pelado (objetivos en `peso-y-mecanica.md`); palancas:
  imanes mayores, más cerca de esquinas, láminas elásticas.
- **Lua en RP2350**: tamaño/heap y sandbox; si aprieta, bytecode
  precompilado y límites más estrictos antes que cambiar de chip.
- **Disponibilidad**: placas WeAct y WCH-LinkE vienen de AliExpress/UE
  con plazos; pedir repuestos en la misma compra.

## Checklist antes de pedir (fase 1)

- [ ] 4–5× placa WeAct CH32V203**C8T6** (no G6) USB-C.
- [ ] 1× WCH-LinkE.
- [ ] 1–2× Raspberry Pi Pico 2 (sin W: la radio es módulo externo).
- [ ] Tira/módulo WS2812B 5 V recortable.
- [ ] Resistencias 330 Ω / 10 kΩ / 1 kΩ / 1 MΩ, condensadores
      100 µF y 100 nF, polyfuses ~500 mA.
- [ ] Un canal de aislamiento bidireccional con `Ioff` especificada por cada
      extremo de línea `D` utilizado.
- [ ] Cables Dupont, placa perforada/protoboard, estaño.
- [ ] Cinta/lámina de cobre + lámina translúcida 1–3 mm.
- [ ] 2–3× TTP223 de respaldo (solo maestro).
- [ ] Fuente de banco regulada de 5 V, con límite de corriente y D1 Schottky
      para VSYS de la Pico; no usar VBUS para el banco.
- [ ] Fase 2 después: imanes de 4 × 3 × 3 mm, acero fino, pogo/láminas,
      material o servicio de impresión de carcasas rígidas.
