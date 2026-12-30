# Módulos TacMag: píxeles y módulos de capacidad

TacMag no es solo una pantalla de píxeles: es un sistema de piezas que se
pegan magnéticamente. Unas piezas son **píxeles de pantalla** (luz + tacto)
y otras son **módulos de capacidad** que no forman parte de la pantalla:
aportan energía, sonido, radio u otra función sin ocupar una celda luminosa.

Todas las piezas comparten la misma unión: contactos laterales simétricos
`+ D GND D +` y dos imanes por lado, para poder acoplarse en cualquier
giro de 90° sin pensar en la polaridad. La forma física inicial de todas
es cuadrada, de unos 2×2 cm; cambia el grosor según lo que lleven dentro
(ver `cad/tacmag.scad`).

## Tipos de módulo

### Píxel esclavo

- Fino (referencia CAD: 7 mm), el más barato y el más numeroso.
- LED RGB tras difusor translúcido y electrodo táctil capacitivo.
- Firmware fijo común: toque, LED, vecinos, reenvío de mensajes,
  animaciones primitivas. No ejecuta la aplicación ni Lua.
- Sin batería ni radio. Recibe energía por los contactos.
- Con ESP32-C3 inicial necesita chip táctil externo tipo TTP223, porque
  el C3 no tiene tacto capacitivo propio.

### Píxel maestro (coordinador)

- Algo más grueso (referencia CAD: 10 mm).
- También es píxel de pantalla: luz y tacto como un esclavo.
- Ejecuta la aplicación Lua y mantiene el estado global; envía órdenes
  de luz y recibe toques de los esclavos.
- **Tiene USB-C y funciona alimentado por corriente/USB** en uso fijo.
  Por USB también se instalan aplicaciones y firmware.
- **Sin batería integrada y sin radio de fábrica.** La energía portátil
  viene de módulos batería externos; la conexión inalámbrica, de un
  módulo radio opcional. Así el maestro puede ser solo cerebro.
- Para uso portátil, al quitar el USB debe haber **una o varias
  baterías en el circuito**; si no, el conjunto se apaga.
- En estructuras grandes puede haber varios maestros repartidos; uno
  coordina y los demás actúan como esclavos o relevos, según se decida
  en el protocolo.

### Píxel USB (variante del maestro, no tipo por defecto)

- El USB vive en el maestro: alimenta la malla desde un
  cargador/adaptador para uso no portátil y es puerta de instalación
  de aplicaciones por cable.
- Una pieza USB solo-fuente, sin coordinador, queda como variante
  posible de sobremesa, pero no es necesaria en el diseño por defecto:
  maestro-USB para corriente y módulos batería para portátil.

### Módulo batería (no-pantalla)

- Cuadrado como un píxel pero **sin LED de pantalla**; referencia CAD:
  12 mm de grosor, indicador de carga de 4 puntos.
- **Externa y solo batería**: celda, protección, carga y contactos de
  alimentación/datos. No lleva radio, sonido ni lógica de aplicación.
- **USB-C propio para cargarse**, desacoplada o —si el diseño eléctrico
  lo permite con seguridad— mientras está en la malla. Cargar no la
  convierte en píxel ni en coordinador.
- **Botón táctil propio**: pulsación larga apaga su salida y pulsación
  larga vuelve a encenderla. Una pulsación corta puede mostrar el
  nivel de carga en los 4 puntos. Es un control de energía, no un
  toque de aplicación: no ocupa celda ni llega a Lua como píxel.
  Debe evitar apagados accidentales al agarrar la estructura
  (tiempo de pulsación, superficie distinguible y aviso luminoso).
- Se agrega y se quita magnéticamente: cambiar energía sin desmontar la
  forma construida. **Pueden ponerse varias a la vez**; en estructuras
  grandes, repartidas alimentan a sus vecinos y equilibran peso.
  Apagar una intencionadamente con pulsación larga es una orden de
  **apagado del sistema**: las demás baterías conectadas a la misma
  malla se apagan solas, sin tener que ir una a una. En cambio, quitar
  una batería o que una se agote no apaga el conjunto: las demás deben
  seguir alimentando si pueden. Simétricamente, encender una con
  pulsación larga debe despertar también a las demás baterías
  conectadas a la misma malla, si la electrónica lo permite.
- Puede acoplarse lateralmente o detrás de la malla si el diseño final
  lo permite; en el CAD inicial va en el mismo plano.
- No cuenta como celda en la forma que ve la aplicación: un 3×3 con una
  batería pegada sigue siendo un 3×3.

### Módulo sonido (no-pantalla)

- Cuadrado, con rejilla de altavoz en la cara superior; referencia CAD:
  10 mm de grosor, altavoz mini de unos 13 mm.
- No es píxel de pantalla: no muestra luz de aplicación ni cuenta como
  celda. Puede tener un indicador mínimo propio, no programable como
  píxel.
- Se anuncia al maestro como capacidad de sonido. Sin módulo de sonido,
  la aplicación funciona en silencio o avisa de que falta, según declare.
- Pensado para avisos, notas, instrumentos y juegos; no para música de
  alta fidelidad. Varios módulos podrían dar estéreo o más volumen en el
  futuro.

### Módulo radio (no-pantalla, opcional)

- Cuadrado, sin LED de pantalla; referencia CAD: 10 mm de grosor, con
  zona de antena libre de metal/imanes en la cara superior.
- **Bluetooth/Wi-Fi solo si se acopla este módulo.** No va incluido de
  fábrica en maestro ni esclavos: quien no lo necesita no paga radio,
  antena ni consumo.
- Actúa como pasarela/capacidad anunciada: conexión con el móvil u otro
  sistema, instalación inalámbrica de aplicaciones, hora y datos
  externos con permisos. Sin módulo radio, las aplicaciones locales
  siguen funcionando y se instalan por el USB del maestro.
- Puede haber uno por conjunto; varios solo tendrían sentido como
  repetidores o radios distintas, a decidir. Quitarlo no apaga la
  malla: corta la conexión externa.
- Es el único módulo que necesita un chip con radio y diseño de antena;
  maestro y esclavos quedan libres para chips sin radio.

Módulos futuros con la misma idea: sensores (luz, temperatura,
movimiento), vibración, micrófono, cámara pequeña, motor. La regla es la
misma: si no es pantalla, no ocupa celda; se anuncia por capacidades.

## Qué anuncia cada pieza al sistema

Al acoplarse y recibir energía, cada pieza se presenta al coordinador
(mensaje `HELLO` del protocolo v0, ver `docs/protocolo-v0.md`) con:

- identificador único;
- tipo: `esclavo`, `maestro`, `bateria`, `sonido`, `radio`, …;
- capacidades: luz, tacto, radio, energía, sonido, sensores…;
- versión de firmware;
- estado relevante: nivel de batería, si está cargando, errores.

El maestro construye dos mapas distintos:

1. **Forma de pantalla**: solo píxeles con luz/tacto, con sus
   coordenadas relativas. Es lo que ve la aplicación Lua.
2. **Capacidades del conjunto**: cuánta energía hay y dónde, si hay
   sonido, radio, sensores, etc. Es lo que la aplicación puede pedir.

Así, pegar una batería o un altavoz no rompe un tres en raya ni desplaza
las letras: cambia la energía o el sonido disponible, no la pantalla.

## Reglas de energía

- **Sin USB ni batería encendida, apagado**: aunque haya maestro, un
  fragmento sin alimentación USB y sin al menos un módulo batería
  acoplado y encendido queda apagado: no se enciende, no responde a
  toques y no ejecuta ni recibe programa. Es regla de producto.
- Maestro con USB: funciona por corriente. Maestro sin USB: necesita
  una o varias baterías en el circuito para uso portátil.
- **Apagado intencional coordinado**: la pulsación larga en una
  batería no apaga solo esa batería; es la orden de apagar el sistema.
  Antes de cortar su salida, esa batería (directamente o a través del
  coordinador) avisa por los contactos de datos y **todas las demás
  baterías conectadas apagan su salida solas**. Así, apagar el
  conjunto es un solo gesto aunque haya varias baterías repartidas.
- **Quitar o agotar no es apagar**: si una batería se desacopla, se
  agota o falla, las demás baterías conectadas deben seguir
  alimentando la malla si pueden (con límite de brillo/consumo si hace
  falta). Solo si era la última fuente disponible se apaga el
  fragmento.
- El coordinador conoce qué fuentes están activas y el nivel total.
- Un módulo batería solo, sin maestro, no hace nada visible: aporta
  energía cuando hay un coordinador que organice el conjunto. (Si un
  día se quiere «batería + un píxel = lamparita», ese píxel tendría que
  ser maestro o el módulo batería llevar un mínimo de control; a
  decidir.)
- Varias fuentes a la vez (USB + batería, varias baterías) deben
  repartirse sin pelearse: protección contra corrientes inversas,
  límite de corriente por borde y negociación sencilla de quién
  alimenta. Esto hay que diseñarlo eléctricamente, no darlo por hecho.
- El maestro limita brillo y consumo según la energía disponible y
  avisa antes de quedarse sin batería.
- Quitar la última fuente apaga el fragmento; la aplicación debe poder
  pausarse o terminar con gracia, según declare cada aplicación.


## Consumo y autonomía (estimación)

Cifras orientativas habladas el 2026-12-29, a validar midiendo el
prototipo; el LED manda sobre el microcontrolador:

- **Por píxel**: microcontrolador ~10–20 mA + LED a brillo moderado
  ~10–30 mA → **~25 mA típicos**; a blanco máximo, **60 mA o más**.
- **3×3** (9 píxeles): ~225 mA a 5 V, algo más de **1 W**.
- **5×5** (25 píxeles): ~625 mA a 5 V, unos **3 W**. Un 8×8 se iría
  a ~1,6 A a ese ritmo: corriente seria para contactos magnéticos.
- **Módulo batería** de 2×2 cm × ~12 mm de grosor: celda LiPo de
  **500–800 mAh** (2–3 Wh) dejando sitio a PCB, imanes, contactos y
  USB-C. Autonomía estimada: **~2 h en un 3×3** a brillo moderado y
  **media hora larga en un 5×5** con una sola batería.
- Regla práctica: **una batería por cada 9–16 píxeles**, repartidas
  por la malla (reparten corriente y peso, sin punto caliente), antes
  que un módulo doble 2×4 cm con el doble de celda.
- El maestro aplica un **límite global de brillo** según la energía
  disponible (además del límite local de cada píxel): es la palanca
  principal de autonomía y de corriente por contacto.

### El módulo batería lleva micro y firmware

No es solo conectar la celda: cada módulo batería lleva un
microcontrolador pequeño (puede ser el mismo CH32 de ~0,47 $ o uno
menor; mismo firmware de nodo sin LED de pantalla ni aplicación) que:

- detecta la **pulsación larga** de su botón táctil;
- ejecuta el **apagado/encendido de todo el sistema** (avisa a las
  demás baterías conectadas para que apaguen/despierten a la vez);
- anuncia su **nivel de carga** al coordinador (y lo muestra en su
  indicador al pulsar corto);
- se **reparte la corriente** con las demás fuentes sin pelearse
  (sin corrientes inversas);
- **protege la celda**: no descargar de más, cargar bien por su
  USB-C, límite de corriente y temperatura.

## API Lua propuesta para batería, sonido y radio

La aplicación corre en el maestro y usa la API `tacmag`. Propuesta
inicial, coherente con `docs/arquitectura-v1.md`:

```lua
-- Energía
tacmag.power.level()        --> 0..1 o nil si no se sabe
tacmag.power.charging()     --> true/false
tacmag.power.sources()      --> lista {type="bateria"|"usb", level=...}
tacmag.on_power(function(event) end)  -- "low", "charging", "source-added"...

-- Sonido (solo si hay módulo; si no, devuelve false y no suena)
tacmag.sound.available()    --> true/false
tacmag.sound.note(freq_hz, ms, volume)  --> true/false
tacmag.sound.tone(name)     -- "ok", "error", "alarm", "click"...
tacmag.sound.stop()
tacmag.on_capability(function(cap, present) end) -- p. ej. "sound" aparece/desaparece

-- Radio (solo si hay módulo radio; si no, available() es false)
tacmag.radio.available()    --> true/false
tacmag.radio.send(message)  --> true/false, con permiso en el manifiesto
tacmag.on_radio(function(message) end)
```

Principios:

- Pedir sonido sin módulo no es un error fatal: devuelve `false` y la
  aplicación decide si avisa con luz.
- La aplicación declara en su manifiesto si el sonido es opcional u
  obligatorio; el sistema puede avisar antes de lanzarla.
- Volumen y duración con límites del sistema, para que una aplicación
  no pueda gritar ni agotar la batería.
- Nada de audio arbitrario desde Lua al principio: notas y tonos
  generados por el firmware del módulo. Muestras de audio, si llegan,
  serían un paso posterior con permisos.

## Qué pasa al quitar módulos

- **Quitar un esclavo**: la forma cambia; el maestro avisa a la
  aplicación (`on_shape`) y cada aplicación decide: seguir, pausar,
  terminar o degradarse. Un tres en raya sin 3×3 no continúa.
- **Quitar el maestro**: el fragmento pierde coordinador. Si hay otro
  maestro capaz, puede tomar el relevo; si no, el fragmento se apaga o
  queda en espera segura. El estado global puede perderse si no hubo
  copia; a diseñar.
- **Apagar una batería con pulsación larga**: es apagado intencional
  del sistema; las demás baterías conectadas se apagan solas y el
  conjunto queda apagado, aunque hubiera varias baterías con carga.
- **Quitar una batería o que se agote**: no es una orden de apagado.
  Si quedan otras fuentes (USB u otras baterías), el conjunto sigue
  alimentado y el nivel total baja; si era la última fuente, el
  fragmento se apaga por falta de energía.
- **Quitar el USB del maestro**: si hay baterías encendidas, pasa a
  portátil sin reiniciar si la electrónica lo permite; si no, se apaga.
- **Quitar la radio**: la aplicación recibe `on_capability("radio",
  false)`; sigue en local, sin móvil/internet ni instalación inalámbrica.
- **Quitar el sonido**: la aplicación recibe `on_capability("sound",
  false)` y sigue en silencio o con avisos luminosos.
- **Partir la malla en dos**: cada fragmento se evalúa por separado:
  el que tenga coordinador y energía puede seguir; el que no, se apaga.
  Las aplicaciones de lienzo/efectos pueden continuar por fragmentos;
  las de estado global, solo donde tenga sentido.

## Decisiones abiertas

- ¿La batería va en el plano de la malla, detrás, o ambas opciones?
- ¿Puede cargarse por su USB-C mientras alimenta la malla, o solo fuera?
- ¿Cuánto dura la pulsación larga y cómo se evita el apagado accidental?
- ¿Un píxel + batería sin maestro debe hacer algo (lamparita mínima)?
- ¿Radio Bluetooth, Wi-Fi o ambas en el mismo módulo? ¿Un solo módulo
  radio por conjunto o repetidores?
- ¿Sonido solo notas/tonos o también voz/muestras?
- ¿Cómo se distinguen al tacto los módulos no-pantalla? Textura, relieve
  o forma de la cara superior, para no confundirlos con píxeles.

## Impacto en la elección de chip

Al sacar batería y radio del maestro, **maestro y esclavos ya no
necesitan radio integrada**: se reabre la elección de un chip barato
sin radio para todos los píxeles (con RAM/flash suficientes en el
maestro para Lua), y el chip con Wi-Fi/Bluetooth queda confinado al
módulo radio opcional, donde la antena tiene su propio espacio. El
ESP32-C3 sigue siendo cómodo para el prototipo inicial, pero ya no es
requisito del producto; ver `docs/microcontroladores.md`.
