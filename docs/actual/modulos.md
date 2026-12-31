> **Documento vigente de detalle** (2026-12-31). La especificación normativa y corta es [especificacion.md](especificacion.md); si hay conflicto, manda la especificación y el registro en [../decisiones.md](../decisiones.md).

# Módulos TacMag: píxeles y módulos de capacidad

TacMag no es solo una pantalla de píxeles: es un sistema de piezas que se
pegan magnéticamente. Unas piezas son **píxeles de pantalla** (luz + tacto)
y otras son **módulos de capacidad** que no forman parte de la pantalla:
aportan energía, sonido, radio u otra función sin ocupar una celda luminosa.

Todas las piezas comparten la misma unión: contactos laterales simétricos
`+ GND D GND +` (palíndromo: al girar 180°, `+` con `+`, `GND` con
`GND`, `D` central consigo mismo) y dos imanes por lado, para poder
acoplarse en cualquier giro de 90° sin pensar en la polaridad. Ver
`docs/historia/comunicacion-electrica.md`. La forma física inicial de todas
es cuadrada, de unos 2×2 cm; cambia el grosor según lo que lleven dentro
(ver `cad/actual/ (esclavo.scad, maestro.scad, extraccion.scad, comun.scad)`).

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
  Para paneles grandes fijos, esa pieza solo-fuente toma la forma del
  clip USB de borde siguiente.

### Clip USB de borde (propuesta de Antonio, 2026-12-30)

Pieza mínima de inyección de energía para uso fijo: **no es un píxel
2×2 ni ocupa celda**. Solo lleva lo justo para su trabajo: entrada
USB-C, imanes y contactos de acople. Se engancha a un borde libre de
la malla y mete 5 V por ese borde; con una regleta o alimentador
múltiple se conectan varios (cinco o seis, los que hagan falta)
repartidos por los bordes de una plancha grande o a lo largo de una
tira larga, y la corriente entra repartida en vez de por un solo
punto. Es el equivalente enchufado de repartir baterías: baterías
para portátil, clips para fijo.

- **Forma**: una lengüeta del ancho de un borde (2 cm) y apenas unos
  mm de fondo, lo que ocupe el USB-C; grosor parecido al píxel para
  apoyar plano. Sin LED, sin tacto, sin micro, sin firmware: no se
  anuncia al coordinador ni cuenta como celda. El maestro no sabe
  cuántos hay; solo nota que el raíl aguanta (ver límite de brillo
  abajo).
- **Contactos**: solo potencia. Lleva `+` y `GND` en las posiciones
  del orden `+ GND D GND +`, pero **la posición D va ciega** (sin
  contacto, o contacto aislado sin conectar a nada): el clip no debe
  tocar la línea de datos, ni cargarla, ni cortocircuitarla. Así no
  interviene en el protocolo ni en el phantom power.
- **Orientación macho/hembra**: con la convención norte/oeste macho
  y este/sur hembra, un clip no vale para los cuatro lados. Hacen
  falta **dos variantes**: clip hembra (ranura + pads + aceros) para
  enganchar a bordes norte/oeste de la malla, y clip macho (nervio +
  pogo + imanes) para bordes este/sur. Se distinguen por forma y
  color; la variante macho lleva los pogo vivos al aire cuando está
  desacoplada, así que su salida debe estar deshabilitada sin acople
  o protegida contra cortos (abajo).
- **Diodo ideal / OR-ing por clip**: varios alimentadores en paralelo
  sobre el mismo raíl se pelean si difieren en tensión (ΔV de 50–
  200 mV sobre lazos de decenas de mΩ son amperios de corriente de
  pelea, ver `sim/potencia.py`). Cada clip lleva un diodo ideal
  (MOSFET con controlador, caída de mV; un Schottky perdería
  0,3–0,4 V, demasiado sobre 5 V) para que solo inyecte y nunca
  reciba corriente de la malla ni de otro alimentador. Lo mismo
  protege si se mezcla clip con batería o con el USB del maestro.
- **Limitador/fusible por clip**: el techo práctico del clip es su
  único borde de acople: 2 contactos `+` y 2 GND a 0,5 A de diseño
  por contacto = **1 A por clip**. Fusible rearmable o eFuse fijado
  a ~1 A protege contactos, cable y alimentador ante corto al
  acoplar torcido, y de paso hace que un alimentador débil no sea
  arrastrado por los demás. Un alimentador de 2–3 A por clip no
  aporta nada por encima de ese amperio: mejor varios clips de 1 A
  repartidos que uno gordo en una esquina.
- **USB-C**: solo alimentación 5 V; resistencias de configuración CC
  (5,1 kΩ) para pedir 5 V a cualquier fuente USB-C, sin negociar
  tensiones mayores. Nada de datos por el clip: instalar aplicaciones
  sigue siendo cosa del USB del maestro.

**Cuántos y dónde** (modelo `sim/potencia.py`, tabla «Clip USB de
borde», Rc = 100 mΩ, píxel típico 15,6 mA / blanco 38 mA con LED V6
y MCU dormido; Vmin de diseño ≥ 4,2 V):

| Escenario | Típico: Vmin / A por clip | Blanco: Vmin / A por clip |
|---|---:|---:|
| 10×10, 1 clip esquina | 4,53 V / 1,56 A ✗ | 3,86 V / 3,80 A ✗ |
| 10×10, 2 clips centros lados opuestos | 4,84 V / 0,78 A ✓ | 4,61 V / 1,90 A ✗ |
| 10×10, 4 clips centros de lado | 4,92 V / 0,39 A ✓ | 4,81 V / 0,95 A ✓ |
| 10×10, 6 clips perímetro | 4,94 V / 0,29 A ✓ | 4,85 V / 0,71 A ✓ |
| 1×100, 1 clip extremo | colapso ✗ | colapso ✗ |
| 1×100, 2 clips (px 26 y 76) | 4,30 V / 0,79 A ✓ | 3,29 V / 1,92 A ✗ |
| 1×100, 4 clips cada ~25 px | 4,80 V / 0,40 A ✓ | 4,50 V / 0,97 A ✓ |
| 1×100, 5 clips cada 20 px | 4,86 V / 0,32 A ✓ | 4,66 V / 0,78 A ✓ |

Lecturas:

- **10×10**: a brillo típico bastan **2 clips** en centros de lados
  opuestos; para blanco pleno, **4 clips** (centros de lado mejor
  que esquinas: Vmin 4,81 frente a 4,76 V). Con 1 clip la tensión
  casi aguanta a típico, pero ese borde llevaría 1,56 A: manda el
  contacto, no la caída.
- **1×100**: desde un extremo colapsa incluso a típico (la caída en
  cadena crece con el cuadrado de la longitud). **2 clips** a un
  cuarto y tres cuartos dan típico; **4 clips cada ~25 píxeles**
  dan blanco pleno, y 5 cada 20 van sobrados. Regla: un clip cada
  20–25 píxeles de tira para blanco, cada ~50 para típico.
- El USB del maestro cuenta como un punto de inyección más (con su
  propio límite de borde), así que en la práctica los clips son los
  puntos extra que faltan, no necesariamente todos.
- Como el clip no se anuncia, el **límite global de brillo** del
  maestro no puede contar clips: debe estimar la energía disponible
  por la tensión del raíl que miden los píxeles (o asumir el peor
  caso). Añadir clips sube el raíl y el maestro puede relajar el
  recorte; quitarlos lo baja y recorta. Es un lazo de control nuevo
  a diseñar, o alternativamente un clip «listo» con micro que sí se
  anuncie — pero eso ya no es la piecita mínima.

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
- **Micrófono (propuesta de Antonio, 2026-12-31)**: el módulo podría
  incluir también un micrófono MEMS para que las aplicaciones reaccionen
  al sonido ambiente; caso de uso: una variante de la app `ambiente`
  que mueva el color al ritmo de la música de la habitación. No es
  decisión de hardware todavía: coste, consumo y hueco en la carcasa
  (orificio acústico junto a la rejilla) están por evaluar.
  - **Privacidad por diseño**: el micrófono no graba ni transmite
    audio. El procesado es local, en el propio módulo o en el maestro,
    y a la aplicación solo llegan magnitudes derivadas: nivel
    (0..1), energía por bandas graves/medias/agudas y eventos de
    ritmo (golpe/beat). Sin módulo radio no hay ni por dónde sacar
    audio; con radio, el manifiesto de la app tendría que declarar
    el uso del micrófono y el sistema mostraría un indicador visible
    mientras esté activo, como el indicador mínimo del módulo.
  - Sin micrófono (o sin módulo sonido), la app reactiva degrada a
    la versión lenta de `ambiente`: nunca es requisito.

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

#### Caso de uso en evaluación: avisador/timbre entre dos fragmentos

Propuesta de Antonio (2026-12-30), **caso de uso del módulo radio en
evaluación, no producto decidido**: dos fragmentos separados, cada uno
con su radio, se sincronizan juntándolos y pulsando; después, tocar el
píxel de uno enciende el otro a distancia (avisador/timbre entre
habitaciones, «ven», «la comida está», llamada silenciosa). Sirve para
poner a prueba el módulo radio en su uso más exigente en autonomía:
escuchar siempre sin gastar la batería.

**Composición mínima de cada extremo.** Con las reglas actuales no es
«un píxel suelto»: cada fragmento necesita **píxel + batería + radio**
(tres piezas de 2×2 cm, en línea o en L), o píxel maestro + radio
alimentado por USB si es un extremo fijo de sobremesa. Un esclavo solo
con batería y radio no tiene quién le ordene la luz ni recoja su toque
en el modelo actual, así que el caso de uso obliga a decidir el rol
mínimo sin maestro:

- **Rol mínimo «avisador» en firmware fijo (recomendado para este caso).**
  No hace falta Lua ni maestro: la lógica es una máquina de estados
  pequeña y fija (vinculado sí/no, aviso pendiente, entregado, visto, no
  molestar) que puede vivir en el **módulo radio** (el ESP32 ya tiene
  CPU y memoria de sobra), hablando con el píxel esclavo por los
  contactos como si fuera un coordinador mínimo: el esclavo le pasa el
  toque y ejecuta sus órdenes de luz/patrón, igual que haría con un
  maestro. El esclavo no cambia; es el radio quien asume ese rol cuando
  en el fragmento no hay maestro. Si hay maestro, manda el maestro (y
  su aplicación Lua puede usar el aviso como evento más vía
  `tacmag.radio`), y el radio vuelve a ser pasarela.
- Esto abre una excepción acotada a «sin maestro no pasa nada», del
  mismo tipo que la lamparita píxel+batería ya anotada en las reglas de
  energía: comportamientos fijos de firmware, no aplicaciones. Hay que
  decidirla como tal, no colarla: el avisador funcionaría sin que el
  usuario haya instalado ninguna aplicación.
- En espera, todo el fragmento duerme: LED apagado, esclavo en reposo
  con el tacto como fuente de despertar (TouchKey del CH32 o TTP223
  según el píxel; a validar que despierta de forma fiable sin falsos
  toques) y radio en escucha por duty-cycle (abajo). El consumo en
  espera, no el aviso, es lo que manda en la autonomía.

**Emparejamiento por contacto físico.** La gracia TacMag: vincular es
juntarlos, no teclear un PIN ni buscar en una lista Bluetooth.

1. Se acoplan los dos fragmentos (o al menos sus radios/píxeles) en una
   misma malla y se hace el gesto de vincular — propuesta: toque largo
   simultáneo en ambos píxeles, o toque largo en uno estando acoplados;
   el gesto explícito evita vincular por accidente al construir una
   forma grande con dos radios dentro.
2. Por los contactos de datos (canal fuera de banda, físicamente
   presente) intercambian identidad (id de píxel, MAC de radio), generan
   y guardan una **clave compartida de 128 bits**, el canal de radio, los
   parámetros de escucha (periodo de rendezvous) y un color/patrón
   común de confirmación. Ambos parpadean ese color: vinculados.
3. Al separarlos, cada uno escucha solo a su vinculado. La clave no viaja
   nunca por radio en claro.
4. **Desvincular**: acoplarlos y gesto distinto (p. ej. triple toque o
   toque muy largo) borra la clave en ambos. Si uno se pierde, desvincular
   en el que queda basta: rota su clave/época y el perdido deja de ser
   aceptado aunque siga transmitiendo.
5. **Varios avisadores**: un fragmento puede guardar varios vínculos
   (p. ej. cocina ↔ despacho ↔ puerta). Con clave de grupo, un toque
   avisa a todos por broadcast autenticado; con claves por pareja, avisa
   a uno concreto y cada remitente puede tener su color/patrón en el
   receptor. El ACK debe ser por receptor, para poder mostrar «entregado
   a 2 de 3». Hay que fijar un máximo razonable de vínculos guardados.
6. **Anti-suplantación básica**: la MAC sola no autentica nada (se puede
   clonar). Cada aviso va cifrado/autenticado con la clave de contacto
   (p. ej. AES-CCM o ChaCha-Poly1305 con etiqueta truncada) y lleva
   contador monótono persistente contra repetición (replay): un aviso
   grabado y reemitido por un vecino no vuelve a sonar. Límite de ritmo
   en el receptor para que nadie lo despierte en bucle y le gaste la
   batería. Esto protege contra el vecino bromista, no contra un atacante
   con acceso físico a un fragmento vinculado: quien tiene el píxel,
   tiene la clave.

**ESP-NOW frente a BLE.** El módulo radio ya sería un ESP32 (C3/C6), así
que ambas opciones están en el mismo chip; es decisión de protocolo, no
de hardware.

| | ESP-NOW (Wi-Fi) | BLE |
|---|---|---|
| Modelo | Sin conexión: tramas directas a una MAC o broadcast, sin asociación ni router | Conexión central/periférico con intervalos negociados, o advertising sin conexión |
| Emparejamiento | Ninguno que negociar: la MAC y la clave llegan por los contactos | Bonding clásico innecesario si la clave llega por contacto, pero la pila BLE sigue imponiendo roles y reconexiones |
| Simetría | Total: ambos iguales, cualquiera avisa, broadcast a varios natural | Asimétrica: uno es central y otro periférico; con varios avisadores la topología se complica |
| Confirmación | ACK de enlace en unicast (no en broadcast) + ACK de aplicación propio | La conexión confirma entrega, pero mantenerla es el coste |
| Latencia despierto | Milisegundos (trama de ~1–3 ms a 1 Mbps) | Milisegundos en el evento de conexión; el intervalo manda |
| Consumo en espera | Ventana de escucha Wi-Fi cara (RX ~84 mA en el C3): exige duty-cycle propio | Eventos de radio más cortos y rendezvous resuelto por la especificación; en teoría duerme mejor, pero en ESP32 el light-sleep con BLE hay que conseguirlo: sin él, el promedio se va a decenas de mA |
| Alcance | El del Wi-Fi 2,4 GHz, con modo LR (long range) a menor velocidad si hiciera falta | Similar en 2,4 GHz; PHY coded (S=8) si el chip lo soporta, a costa de latencia |
| Extra | Solo habla con otros ESP: no sirve para el móvil | El móvil puede ser un extremo (avisos al teléfono, configuración) |

**Recomendación: ESP-NOW para avisador TacMag↔TacMag**, porque el
emparejamiento por contacto ya resuelve lo que BLE haría con bonding, la
simetría y el broadcast encajan con varios avisadores, no hay estado de
conexión que se rompa al reiniciar un extremo, y el ACK unicast más el
ACK de aplicación dan la confirmación de entrega. BLE queda para cuando
el otro extremo sea el móvil (pasarela), no para este caso. El precio de
ESP-NOW es diseñar el duty-cycle de escucha, que es justo el problema
siguiente. Alternativa fuera de la familia ESP: una radio sub-GHz con
wake-on-radio de verdad (tipo CC1101/SX12xx) escucharía con µA y llegaría
más lejos a través de paredes, pero sería otro módulo sin Wi-Fi/BLE ni
móvil; no se recomienda abrir ese frente por este caso de uso.

**Consumo en espera y autonomía.** No hay wake-on-radio real en el
ESP32 para ESP-NOW: o escucha continua, o duty-cycle. Cifras de orden de
magnitud a confirmar midiendo (RX Wi-Fi del C3 ~84 mA a 3,3 V según
datasheet; base de píxel despierto ~15 mA a 5 V del modelo de potencia;
reposo del conjunto —radio en light-sleep, esclavo dormido con tacto,
quiescente del boost/LDO— supuesto 2–5 mW, es la cifra a medir antes de
prometer nada):

- **Escucha continua**: ~310 mW solo la radio recibiendo, ~400 mW con el
  píxel despierto. Autonomía: **~4,5–5,8 h** con la celda de 650 mAh del
  modelo (1,80 Wh útiles) y **~1,2–1,6 h** con una celda real de
  180 mAh (~0,50 Wh útiles). Solo viable enchufado por USB: es el modo
  del extremo fijo de sobremesa, no el portátil.
- **Duty-cycle con rendezvous sincronizado**: al vincular se acuerda un
  periodo; ambos despiertan a la vez unos 8–10 ms por periodo (con guarda
  para la deriva de reloj, resincronizada en cada aviso/ACK) y el resto
  duermen. Quien toca despierta al instante por el tacto y transmite en
  el siguiente rendezvous (o repite ráfagas hasta cubrirlo). La latencia
  media es medio periodo; el consumo medio lo fija la fracción de escucha:

| Periodo | Escucha | Consumo medio estimado | Latencia media | Autonomía 650 mAh (modelo) | Autonomía ~180 mAh (realista 1×1) | Barra optimizada (~7,4 Wh) |
|---|---:|---:|---:|---:|---:|---:|
| 100 ms | 8 % | ~35 mW | ~50 ms | ~2 días | ~14 h | ~9 días |
| 250 ms | 3,2 % | ~15 mW | ~125 ms | ~5 días | ~1,4 días | ~20 días |
| 500 ms | 1,6 % | ~10 mW | ~250 ms | ~7,5 días | ~2 días | ~31 días |
| 1 s | 1 % | ~7 mW | ~0,5 s | ~11 días | ~3 días | ~44 días |
| 2 s | 0,5 % | ~5 mW | ~1 s | ~15 días | ~4 días | ~62 días |

  El compromiso es directo: **latencia de timbre (≈250 ms de periodo)
  cuesta ~1,4 días con la celda realista y ~5 días con la del modelo;
  aceptar ~0,5–1 s de latencia (periodo 1–2 s) multiplica por ~2–3 la
  autonomía** porque el reposo del conjunto empieza a mandar sobre la
  radio. Un periodo adaptativo (rápido tras un aviso o de día, lento de
  noche) puede quedarse con lo mejor de ambos, a costa de complejidad.
  La barra daría semanas, pero un avisador de 2×18 cm no es un objeto que
  se lleve encima: solo tendría sentido como base fija, donde de todos
  modos habría USB. El LED del aviso en sí gasta poco (segundos a decenas
  de mA); lo que agota es esperar.
- BLE bien dormido podría bajar el consumo medio a unos pocos mW incluso
  con latencias cortas, pero es la cifra menos segura de todas en ESP32
  y no cambia el orden de magnitud mientras el reposo del conjunto
  (boost, LDO, tacto) no se mida y se apriete. Si la autonomía resultara
  ser el criterio decisivo, medir BLE con light-sleep real antes de
  cambiar la recomendación.

**Alcance y entrega.** Interior realista con antena PCB pequeña junto a
imanes y batería (que desafinan y apantallan: la zona de antena libre de
metal del módulo radio importa el doble aquí): **una vivienda típica,
10–30 m con 1–3 paredes** de ladrillo/tabique; hormigón armado, puertas
metálicas, espejos y el propio cuerpo recortan mucho. Mismo piso, sí;
entre pisos o a la otra punta de una casa grande, a probar. El canal se
fija al vincular (el menos congestionado de los 1/6/11 en ese momento);
si el Wi-Fi de casa cambia de canal y satura el elegido, habrá
reintentos, no silencio total.

Entrega en tres niveles, que la luz del emisor debe distinguir:

1. **Buscando**: al tocar, el píxel emisor pulsa en ámbar mientras
   reintenta en cada rendezvous con espera creciente (p. ej. ráfagas
   durante 10–30 s).
2. **Entregado**: ACK de aplicación del receptor (no basta el ACK de
   enlace: confirma la radio, no que el aviso se haya mostrado) → pulso
   verde breve en el emisor. Entregado no es visto.
3. **No entregado**: agotados los reintentos, el emisor parpadea en rojo
   de forma inconfundible. Un timbre que falla en silencio es peor que no
   tener timbre.

Fuera de alcance, el aviso puede quedar **en cola con caducidad corta**
(p. ej. 2 minutos): si el otro vuelve a alcance, se entrega marcado como
«aviso perdido hace X» con patrón distinto, no como si acabara de
tocarse; pasado el plazo se descarta y el emisor ya lo sabe por el
parpadeo rojo. Cola indefinida no: un «ven» de hace tres horas solo
confunde.

**Interacción.**

- Toque corto: aviso normal. Doble toque: urgente (patrón más rápido y,
  si hay módulo sonido/vibración, insistente). Toque largo: a definir
  (¿mensaje distinto, p. ej. «ven» frente a «ok»?).
- El receptor muestra el patrón (color del remitente si hay varios)
  hasta que alguien lo toca —ese toque es el «visto», que vuelve al
  emisor como confirmación final— o hasta un tiempo límite, tras el cual
  queda un recordatorio tenue en vez de parpadear para siempre.
- **No molestar**: gesto local en el receptor (p. ej. toque largo con el
  aviso apagado, o una combinación al acoplarlo a su batería) que lo deja
  en silencio luminoso tenue; el ACK lo dice («entregado, no molestar») y
  el emisor lo muestra distinto del entregado normal, para no insistir
  creyendo que no llegó. Al salir de no molestar, resumen de avisos
  perdidos si los hubo.
- Sin sonido por defecto (es un avisador luminoso); si el fragmento lleva
  módulo sonido, un tono corto opcional, con el no-molestar mandando.

**Qué habría que validar antes de decidirlo**: consumo real en reposo
del conjunto completo (la cifra que manda), despertar por tacto sin
falsos positivos, deriva de reloj entre rendezvous tras horas dormidos,
alcance en una vivienda real con la antena junto a imanes/batería, y si
tres piezas por extremo es un objeto que alguien quiere tener en la
mesilla o si el caso de uso pide en realidad una pieza integrada
avisador (píxel+batería+radio en una), que hoy no existe en el diseño.

### Módulo presencia (no-pantalla, propuesta de Antonio, 2026-12-31)

Módulo sensor que detecta que alguien pasa o está delante, para
encender luz/ambiente al paso y apagar tras inactividad. No ocupa
celda ni muestra luz de aplicación; se acopla en el perímetro
mirando a la habitación (la orientación importa: su cara sensible
no debe quedar contra la pared ni tapada por la malla). Caso de
uso: `presencia.lua`, apagado en reposo, enciende 30 s al paso y
funde los últimos 5 s.

**PIR frente a mmWave** (elección de hardware abierta):

| | PIR (infrarrojo pasivo) | mmWave (radar 24/60 GHz) |
|---|---|---|
| Detecta | Movimiento de cuerpos calientes cruzando zonas de su lente | Presencia y micro-movimiento, incluso persona quieta/respirando |
| Alcance/tamaño | ~3–7 m con lente Fresnel; sensor + lente ocupan buena parte de 2×2 cm y la lente sobresale | ~5–10 m según módulo/antena; antena PCB y zona libre de metal/imanes, como radio |
| Consumo | Muy bajo: decenas de µA el sensor (µA–mA con micro dormido); ideal batería y despertar al sistema | Alto para TacMag: decenas–cientos de mW activo; duty-cycle baja la media pero sube latencia y puede perder el paso rápido |
| Falsos/ceguera | Sol, radiadores, corrientes de aire; no ve tras cristal; persona quieta «desaparece» | Atraviesa plástico (no metal); puede ver tras tabique fino y detectar en la habitación de al lado; mascotas/ventiladores según ajuste |
| Privacidad | Solo «hubo movimiento»: lo mínimo | Puede dar distancia/velocidad y, en módulos ricos, nube de puntos: hay que recortar en firmware a nivel/evento |

Recomendación inicial: **PIR para la primera versión** (barato,
consumo compatible con batería y con despertar una malla dormida,
privacidad mínima), aceptando que detecta paso/movimiento y no
presencia quieta. mmWave solo si el caso «persona sentada sin
moverse» resulta central y se acepta su consumo, probablemente
con USB/clip o duty-cycle agresivo. Sensor exacto, lente, alcance
real junto a imanes y falsos positivos: a validar en hardware.

- **Capacidad/API**: se anuncia como `presence` (rol propuesto 6).
  `tacmag.presence.available()`, `tacmag.presence.level()` (0..1,
  último nivel) y `tacmag.presence.on_motion(function(level) end)`.
  A la app solo llega una magnitud derivada (nivel/evento), nunca
  imagen, trayectoria ni identidad. La app declara
  `capabilities=presence` en su manifiesto; sin declararla no ve
  ni disponibilidad ni eventos.
- **Privacidad**: sin cámara ni micrófono; procesado local en el
  módulo/maestro, sin grabar ni transmitir. Con módulo radio, el
  manifiesto y un indicador visible deben delatar que la app usa
  presencia, igual que con el micrófono propuesto. Varios módulos
  podrían cubrir zonas distintas; la API v0 no distingue cuál
  disparó (nivel agregado), a decidir si hace falta.
- **Degradación sin módulo**: `available()` devuelve `false`,
  `level()` 0 y `on_motion` nunca dispara; la app no finge
  detectar. `presencia.lua` degrada a luz ambiente tenue
  permanente (y el toque enciende/renueva como mando manual con
  módulo). Quitar el módulo en caliente avisa por
  `on_capability("presence", false)` y la app pasa a degradada.
- **Energía**: con PIR el módulo puede ser la fuente de despertar
  de una malla dormida; con mmWave activo puede gastar más que
  los píxeles apagados, así que su consumo entra en el presupuesto
  y en el límite de brillo/autonomía como cualquier capacidad.

Módulos futuros con la misma idea: sensores (luz, temperatura),
vibración, micrófono, cámara pequeña, motor. La regla es la
misma: si no es pantalla, no ocupa celda; se anuncia por capacidades.

## Qué anuncia cada pieza al sistema

Al acoplarse y recibir energía, cada pieza se presenta al coordinador
(mensaje `HELLO` del protocolo v0, ver `docs/actual/protocolo-v0.md`) con:

- identificador único;
- tipo: `esclavo`, `maestro`, `bateria`, `sonido`, `radio`, `presencia`, …;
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
  Incluye el acople parcial (D/GND tocan sin que toque `+`): el
  phantom power por los pull-ups de datos se bloquea con aislamiento
  power-off en cada D + supervisor de 2,93 V + guarda de raíl en
  firmware; el raíl sin energía queda a ~0,03 V típico (0,28 V peor
  caso modelado). Ver `docs/historia/comunicacion-electrica.md`.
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

Cifras habladas el 2026-12-29 y validadas por modelo el 2026-12-30
(`sim/potencia.py`, ver `docs/historia/validacion-electrica.md`); a confirmar
midiendo el prototipo. El consumo base manda casi tanto como el LED:

- **Por píxel**: base (MCU+LDO+tacto) ~15 mA + LED → ****28,6 mA
  típicos** (base 15 + LED V6 a 96/255); a blanco máximo, **51 mA**
  (15 + 36 del WS2812B-V6; recálculo al final del documento).
- **3×3** (9 píxeles): ~225 mA típicos a 5 V, algo más de **1 W**.
- **5×5** (25 píxeles): ~625 mA típicos, unos **3 W**. Un 8×8 se va
  a ~1,6 A típicos y 4,8 A en blanco: corriente seria para contactos
  magnéticos, inviable desde una sola esquina (2,36 A por el borde
  peor en blanco; 0,79 A incluso a régimen típico).
- **Módulo batería** de 2×2 cm × ~12 mm de grosor: celda LiPo de
  **500–800 mAh** (2–3 Wh) dejando sitio a PCB, imanes, contactos y
  USB-C. Con celda de 650 mAh (~1,80 Wh útiles tras DoD y boost),
  autonomía típica: **~1,6 h en un 3×3** con una batería (~2 h solo
  con la celda de 800 mAh) y **~0,58 h en un 5×5** con una sola.
- Regla práctica: **una batería por cada 9–16 píxeles** según brillo
  y autonomía buscados, repartidas por la malla (reparten corriente
  y peso, sin punto caliente), antes que un módulo doble 2×4 cm con
  el doble de celda. Detalle y tabla en la regla siguiente.
- El maestro aplica un **límite global de brillo** según las fuentes
  conectadas (además del límite local de cada píxel): es la palanca
  principal de autonomía y de corriente por contacto.

### Regla de alimentación distribuida (modelo, 2026-12-30)

Supuestos del modelo (`sim/potencia.py`, selftest en verde): rail
5 V, Rc = 100 mΩ/contacto, límite de diseño **0,5 A por contacto**
(el GND único de cada borde lleva toda su corriente), **1 A máximo
por módulo batería**, Vmin ≥ 4,2 V en el píxel lejano, celda 650 mAh.
«Brillo máx» es el techo con **todos los píxeles en blanco** (peor
caso) cumpliendo a la vez fuente, borde y tensión, con las fuentes
**repartidas e inyectando en un píxel** (batería detrás de la malla
o maestro-USB en ese píxel; el caso lateral va aparte, abajo).
Autonomía a régimen típico (25 mA/píxel):

| Tamaño | 1 batería brillo/aut. | 2 baterías | 4 baterías | Recomendado |
|---|---:|---:|---:|---|
| 3×3 (9 px) | 100 % / 1,6 h | 100 % / 3,2 h | — | **1** |
| 4×4 (16 px) | 79 % / 0,9 h | 100 % / 1,8 h | 100 % / 3,6 h | 1 típico; **2** blanco/autonomía |
| 5×5 (25 px) | 42 % / 0,58 h | 100 % / 1,15 h | 100 % / 2,3 h | **2** (4 si se quieren >2 h) |
| 6×6 (36 px) | 21 % / 0,40 h | 68 % / 0,80 h | 100 % / 1,6 h | **4** blanco; 2 solo típico |
| 8×8 (64 px) | 1 % / 0,22 h, inviable | 27 % / 0,45 h | 79 % / 0,90 h | **4** mínimo práctico; **6** blanco pleno (100 % / 1,35 h) |

En píxeles por batería, la regla se lee así:

- **≤9 px/batería**: confort — blanco pleno y ~1,6 h típicas.
- **≤13 px/batería**: blanco pleno justo (1 A / 75 mA = 13,3 es el
  techo por fuente), ~1,15 h típicas. Exige reparto equilibrado: el
  total puede bastar y aun así una batería pasar de 1 A si el reparto
  es asimétrico (p. ej. 5 baterías en 8×8: una entregaría ~1,1 A).
  Preferir conteos simétricos: 1, 2, 4, 6.
- **≤16 px/batería**: régimen típico cómodo, blanco recortado a
  ~79 %, ~0,9 h. Es el suelo práctico de la regla 9–16.
- **>16 px/batería**: solo típico flojo con recortes fuertes y
  autonomía <0,6 h (25 px/batería → 42 % y 0,58 h; 32 → 27 % y
  0,45 h). Con 64 px y una fuente ni el consumo base cabe: 0,96 A
  de base sobre 1 A de módulo.

**Distancia y posición** (tan importantes como el número):

- Malla 2D: **un bloque de ≤4×4 píxeles por fuente** y ningún píxel
  a más de **4 saltos Manhattan** de su fuente más cercana, fuentes
  en centros de cuadrante, no en esquinas. La esquina como única
  fuente duplica la corriente del borde peor frente al centro: en
  5×5 en blanco, 0,90 A desde esquina (recorte a 44 % aunque el
  cargador sea de 2 A) frente a 0,45 A desde el centro; en 8×8 la
  esquina es inviable y ni un cargador de 3 A lo arregla (recorte
  a ~1 % por el contacto GND). Más cargador no sustituye al reparto.
- Cadena o rama 1×N: **≤6 píxeles aguas abajo de la fuente en cada
  dirección** para blanco pleno (el borde junto a la fuente lleva
  todos los de aguas abajo: 6 × 75 mA = 0,45 A ≤ 0,5 A). Alimentar
  por el centro, no por el extremo: 1×13 desde el centro admite
  blanco pleno; desde el extremo recorta a 58 %. En típico la
  tensión aguanta más (hasta ~19 en cadena desde un extremo con
  Rc = 100 mΩ), pero el maestro debe recortar según la rama.
- **Batería lateral por un solo borde**: ese borde de acople lleva
  toda su salida por un único GND, así que con el límite de diseño
  cuenta como fuente de **0,5 A, no 1 A** (1 A es el techo absoluto
  a no superar, con calentamiento si Rc empeora). Ejemplos con
  baterías laterales de un borde, brillo máx como mucho: 3×3 con
  1 → 68 %; 5×5 con 2 → 42 %; 8×8 con 4 → 27 %. Para que la tabla valga tal
  cual, la batería debe inyectar detrás de un píxel, tocar dos
  píxeles a la vez, o el contacto GND debe validarse en hardware
  para 1 A sostenido. Es una decisión de diseño abierta (ver abajo).

**Límite que aplica el maestro** según fuentes anunciadas, recalculado
al acoplar o quitar una fuente (quitar una degrada el brillo, no
apaga, si quedan otras: 8×8 de 4→3 baterías baja el techo de 79 %
a ~53 %; 5×5 de 2→1, de 100 % a 42 %):

1. Presupuesto `I_disp` = suma de fuentes: 1 A por batería (0,5 A si
   inyecta por un solo borde lateral), USB según lo negociado
   (0,5/0,9/1,5 A; un cargador «2 A» sin negociar no garantiza nada).
   Con USB de 500 mA: 3×3 recorta a 68 %, 4×4 a 27 %, 5×5 a 8 % y
   desde 6×6 ni la base cabe (540 mA) sin dormir píxeles.
2. Techo por fuente: `brillo ≤ (I_disp/N − 15 mA) / 60 mA`, acotado
   a [0, 1], con N = píxeles de pantalla. En la práctica, escalar el
   frame por suma RGB real —`N·15 mA + Σ(R+G+B)/255 · 20 mA ≤ I_disp`—
   para que solo recorten los blancos y no los colores saturados.
3. Techo por borde: el maestro conoce la forma; estima el factor del
   borde peor `k = I_borde_peor / I_píxel` (modelo nodal o cota por
   rama) y exige `I_píxel ≤ 0,5 A / k`. Con reparto bueno casi
   siempre manda la fuente; con fuente en esquina o en cadena manda
   el borde. La tensión (Vmin ≥ 4,2 V) solo manda en cadenas largas
   o con contactos sucios (Rc ≥ 250 mΩ).
4. Si `N·15 mA > I_disp`, bajar el brillo no basta: hay que dormir
   píxeles o avisar. La autonomía la manda el consumo base (es el
   60 % del típico); bajar el reposo a ~2 mA/píxel vale más que
   agrandar la celda.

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

## Propuesta en evaluación: batería barra 1×9 (no decidida)

Propuesta de Antonio (2026-12-30), **en evaluación, no decidida**: en
vez de varias baterías 1×1 repartidas, una sola **barra de 9 píxeles
de largo, 2×18 cm**, que se acopla a todo un lado de la malla e
inyecta energía por los 9 segmentos a la vez. Sigue siendo módulo
externo no-pantalla, con su USB-C y su botón táctil, y podrían
acoplarse dos (una en cada lado). Números del modelo extendido en
`sim/potencia.py` (`red_con_barras`, tabla «Barra bateria 1x9» en
`sim/potencia-tablas.md`, selftest en verde). La regla de
alimentación distribuida de arriba sigue siendo la vigente; esto es
la comparativa para decidir, no un cambio de diseño.

### Capacidad: no es 9 baterías en una

La cuenta ingenua (9 × 650 mAh = 5,85 Ah, 21,6 Wh nominales) no cabe:
exigiría ~1 Wh/cm³ de celda, el doble de lo que da una pouch pequeña.
Con una densidad supuesta de 0,45–0,55 Wh/cm³ de celda (si la celda
real difiere, todo escala en proporción) y el mismo criterio de
útiles que el modelo (×0,85 DoD ×0,88 boost):

| Celda | Wh nominal | mAh | Wh útiles | Equiv. módulos 1×1 del modelo |
|---|---:|---:|---:|---:|
| Barra 12 mm conservadora, celda 150×14×6,5 mm | 6,1–7,5 | 1660–2030 | 4,6–5,6 | 2,6–3,1 |
| Barra 12 mm optimizada, celda 165×15×8 mm | 8,9–10,9 | 2410–2940 | 6,7–8,1 | 3,7–4,5 |
| Barra gruesa 16 mm, celda 165×15×11 mm | 12,3–15,0 | 3310–4050 | 9,2–11,2 | 5,1–6,2 |
| 4 módulos 1×1 (modelo, 650 mAh c/u) | 9,6 | 2600 | 7,2 | 4 |
| 6 módulos 1×1 (modelo) | 14,4 | 3900 | 10,8 | 6 |

Es decir: **una barra de 12 mm equivale en energía a unas 3–4,5
baterías del modelo, no a 9**. Su ventaja no es mágica, es de forma:
un rectángulo largo y estrecho es la forma natural de una celda
pouch, mientras que el cuadrado 2×2 cm es pésimo para una celda —
con la misma densidad, la celda de 16×14×6 mm del CAD 1×1 daría
solo ~0,6–0,7 Wh (~160–200 mAh), muy por debajo de los 650 mAh que
asume el modelo. Hay una tensión sin resolver ahí: o el módulo 1×1
crece en grosor, o su capacidad real será menor que la de la tabla
de autonomía y harán falta más módulos; en ese caso la barra sale
relativamente mejor parada, porque su geometría sí admite una celda
de verdad. Medir/conseguir una celda real de 2×2 cm es previo a
decidir entre ambas.

Una celda pouch única de 15–16,5 cm de largo probablemente sea a
medida (las estándar son más cortas); la alternativa es 2–3 pouches
en paralelo dentro de la barra, con fusible/protección por pouch y
huecos que además hacen de juntas de flexión. En serie 2S obligaría
a balancear y a cambiar boost por buck: no compensa.

### Corriente por borde: la inyección repartida resuelve el lateral

Este es el punto fuerte eléctrico de la barra. Una batería 1×1
lateral inyecta toda su salida por **un** borde; la barra la reparte
entre los segmentos que tocan la malla. Con Rc = 100 mΩ, bus interno
de la barra de 5 mΩ de lazo por segmento alimentado desde el centro
(vertidos de cobre de ~4 mm por rail; más ancho, mejor) y el orden
de contactos actual `+ GND D GND +` (dos GND por borde, 0,5 A de
diseño por contacto):

| Escenario | Régimen | Vmin | Inyección borde peor | Por contacto GND | A por barra |
|---|---|---:|---:|---:|---:|
| 3×3, 1 barra lateral centrada (tocan 3 seg.) | típico / blanco | 4,98 / 4,95 V | 0,08 / 0,23 A | 0,04 / 0,11 A | 0,23 / 0,68 |
| 3×3, 1 batería 1×1 lateral | típico / blanco | 4,96 / 4,88 V | 0,23 / 0,68 A | 0,11 / 0,34 A | 0,23 / 0,68 |
| 5×5, 1 barra lateral (tocan 5 seg.) | típico / blanco | 4,95 / 4,86 V | 0,13 / 0,40 A | 0,07 / 0,20 A | 0,63 / 1,88 |
| 8×8, 1 barra en un lado (8 seg. + 1 voladizo) | típico / blanco | 4,89 / 4,66 V | 0,23 / 0,68 A | 0,11 / 0,34 A | 1,60 / 4,80 |
| 8×8, 2 barras en lados opuestos | típico / blanco | 4,97 / 4,90 V | 0,11 / 0,34 A | 0,06 / 0,17 A | 0,80 / 2,40 c/u |
| 8×8, 1 barra cruzando entre filas 4/5 | típico / blanco | 4,96 / 4,89 V | 0,13 / 0,38 A | 0,06 / 0,19 A | 1,60 / 4,80 |
| 8×8, 4 baterías 1×1 laterales (1 por lado) | típico / blanco | 4,93 / 4,78 V | 0,40 / 1,20 A | 0,20 / 0,60 A | 0,40 / 1,20 c/u |

Lecturas:

- **Ni contactos ni caída de tensión limitan**: incluso una sola
  barra en un lado de un 8×8 en blanco deja el píxel lejano a
  4,66 V y el contacto GND peor a 0,34 A. Compárese con 4 baterías
  laterales 1×1 en blanco: 1,20 A por su único borde, 0,60 A por
  contacto GND — por encima del límite de diseño — y cada una por
  encima de su 1 A de módulo. La barra convierte la colocación
  lateral, hoy penalizada (cuenta 0,5 A por el GND único en la
  regla de arriba), en la colocación buena.
- Incluso con el orden antiguo de un solo GND por borde, dos barras
  en un 8×8 en blanco irían a 0,34 A por ese GND: dentro del límite.
  Solo la barra única en blanco (0,68 A) lo pasaría, y ahí manda
  antes el límite del boost (abajo).
- El borde píxel-píxel peor también baja: 0,55 A en 8×8 con una
  barra en blanco, 0,24 A con dos (0,33 A con 4 baterías repartidas
  detrás de la malla, la referencia de la regla actual).
- **El cuello de botella se mueve dentro de la barra**: su boost y
  su celda. Un 8×8 en blanco pide 4,80 A (24 W): una sola barra no
  debe dar eso (la celda daría ~8,5 A a 3,2 V y el boost perdería
  ~3,3 W de calor en una caja cerrada de 2×18 cm). Con un boost de
  2,5 A continuos — celda a ~4,4 A con la batería baja, ~1,7 W de
  pérdidas repartidas en 18 cm, asumible si se diseña el camino
  térmico — el maestro recortaría el 8×8 a ~40 % de brillo con una
  barra y daría **blanco pleno con dos** (2,40 A c/u). Con boost de
  2 A: 27 % con una, 79 % con dos, igual que 4 módulos 1×1. En
  régimen típico una barra basta para el 8×8 (1,60 A) y sobra para
  5×5 (blanco pleno con boost ≥1,9 A) y 3×3.
- El bus interno importa: alimentado desde un extremo o con pistas
  finas (20 mΩ/segmento), el segmento central inyecta de más
  (0,89 A en el peor caso modelado) y la tensión cae. Alimentar
  desde el centro y con vertidos anchos (≤~2 mΩ/segmento) aplana la
  inyección a casi el reparto ideal (0,60 A por segmento en 8×8
  blanco con una barra).

**Detrás de la malla, hoy no**: no hay interfaz por la cara trasera;
una barra detrás no inyectaría nada sin inventar contactos traseros
nuevos, con su calor contra los píxeles y 12 mm extra de grosor.
Detrás de un 8×8 (16 cm) casi encaja a lo ancho; detrás de un 3×3
(6 cm) sobresale 6 cm por cada lado. No se recomienda abrir ese
frente por la barra.

**Cruzando** (insertada entre las filas 4 y 5 de un 8×8) es lo mejor
eléctricamente tras las dos barras — inyecta por ambos lados,
Vmin 4,89 V en blanco — pero parte la pantalla en dos mitades de
8×4 separadas por una franja muerta de 2 cm, y el maestro vería dos
fragmentos salvo que la barra haga de puente de datos transparente,
que es protocolo nuevo. Solo tendría sentido si el producto fuese
a propósito dos medio-paneles con una espina central.

### Autonomía

Con la barra optimizada (~7,4 Wh útiles, punto medio del rango;
la conservadora, ~5,0 Wh, da un tercio menos):

| Fuente | 3×3 típico / blanco | 5×5 típico / blanco | 8×8 típico / blanco |
|---|---:|---:|---:|
| 1 módulo 1×1 (modelo) | 1,60 / 0,53 h | 0,58 / 0,19 h | 0,23 / 0,07 h |
| 2 módulos 1×1 | 3,20 / 1,07 h | 1,15 / 0,38 h | 0,45 / 0,15 h |
| 4 módulos 1×1 | 6,40 / 2,13 h | 2,30 / 0,77 h | 0,90 / 0,30 h |
| 6 módulos 1×1 | 9,60 / 3,20 h | 3,46 / 1,15 h | 1,35 / 0,45 h |
| 1 barra optimizada | 6,58 / 2,19 h | 2,37 / 0,79 h | 0,93 / 0,31 h* |
| 2 barras optimizadas | 13,16 / 4,39 h | 4,74 / 1,58 h | 1,85 / 0,62 h |

\* En 8×8 con una barra el blanco pleno no es entregable por el
boost (4,8 A); con recorte a 40 % (boost 2,5 A, 12,5 W) la
autonomía a ese brillo sería ~0,59 h. La comparación justa de
autonomía es por Wh: dos barras ocupan el área de 18 módulos y
guardan la energía de ~8 del modelo, así que su ventaja sobre
4 módulos es en parte simplemente «más batería», no eficiencia.

### Mecánica y orientación

Siguiendo la convención norte/oeste macho, este/sur hembra, la barra
horizontal (segmentos 1–9 de oeste a este) queda: **norte macho en
los 9 segmentos** (nervio + pogo + 2 imanes por segmento), **sur
hembra en los 9** (ranura + pads + 2 aceros por segmento), extremo
oeste macho y extremo este hembra. Consecuencias:

- Solo hay **dos orientaciones útiles**: horizontal tal cual (vale
  al sur de la malla, su macho en la hembra sur de los píxeles, y al
  norte, la hembra de la barra recibiendo el macho norte) y girada
  90° antihorario (macho al oeste, hembra al este: vale a ambos
  lados verticales). Girada 180° o 90° horario es macho contra macho
  y no encaja. Hay que marcarla (flecha, posición del USB/botón) y
  el usuario tiene que aprenderlo; a cambio, la posición del USB es
  predecible: en horizontal queda siempre en el mismo extremo y en
  vertical siempre arriba (si va en el extremo este) o siempre
  abajo, se ponga la barra al lado que se ponga.
- **No encaja a la medida de ninguna malla habitual**: en un 8×8
  sobra 1 segmento (2 cm en voladizo en un extremo; centrarla
  desalinéa los contactos medio píxel), en un 5×5 sobran 2 por
  lado y en un 3×3, 3 por lado — la barra es tres veces el ancho
  del 3×3. Los segmentos en voladizo llevan contactos vivos al
  aire: hay que apagarlos (detección de vecino por segmento) o
  protegerlos contra cortos, y son un saliente que se engancha.
  Dos barras en lados adyacentes se disputan la celda de la esquina
  si los voladizos caen del mismo lado (se resuelve con voladizos
  en molinete, pero hay que pensarlo). Una variante **8 segmentos
  de contacto + 1 segmento extremo ciego** con USB-C, botón e
  indicador resolvería a la vez el voladizo del 8×8 y dónde poner
  el USB, que en la barra pura no tiene sitio: los extremos son
  macho/hembra y los lados largos son contactos; quedaría la cara
  superior.
- **Peso estimado 65–110 g** según celda (la optimizada: celda de
  ~45–55 g, 20 imanes Ø4×3 ≈ 5,7 g, aceros, ~100 contactos,
  carcasa larga y PCB). Compárese: 4 módulos 14–20 g = 56–80 g y
  6 = 84–120 g, pero repartidos. En un 3×3 (48–86 g de malla) la
  barra pesa más que la pantalla y desplaza el centro de masas
  fuera de la base: como base de sobremesa al sur podría funcionar,
  como pieza de mano no. En un 8×8 (~320–580 g de malla) es un
  15–30 % extra concentrado en un borde.
- **Rigidez**: 18 cm de barra pegada por 8 interfaces endereza ese
  borde, hace de asa/base y de marco si van dos (norte+sur), y se
  quita pelando desde un extremo, interfaz a interfaz. A cambio,
  exige alinear 8–9 segmentos a la vez: la tolerancia de paso se
  acumula a lo largo de 18 cm (una contracción de impresión del
  0,3 % son 0,54 mm, del orden del ancho útil del pad), y la barra
  rígida fuerza a la fila de píxeles a estar recta aunque cada
  interfaz tenga su holgura. Es un problema de tolerancias nuevo
  que el módulo 1×1 no tiene.
- **Formas no rectas**: la barra solo sirve donde haya una recta
  larga libre; ocupa toda la fila adyacente, bloquea construir ahí,
  choca con cualquier saliente y en formas en L, anillos o letras
  la mayoría de segmentos quedan en voladizo. Los módulos 1×1 se
  meten en esquinas cóncavas y se reparten por cualquier forma.
  Donde la barra sí encaja de forma natural es en rectángulos:
  panel 8×8, marquesina 2×8 o cadena 1×N alimentada por columnas
  desde abajo.
- Grosor 12 mm frente a 7 mm del esclavo: como base apoyada en la
  mesa con los fondos coplanarios funciona; agarrada por el borde
  largo exterior, los dedos caen sobre la ranura hembra y sus pads,
  y sobre el botón si va en la cara superior cerca del borde.

### Electrónica, coste y riesgo

- **Una sola electrónica frente a N**: un micro, un cargador, un
  boost (más grande, 2–2,5 A), una protección, un USB-C, un botón,
  un indicador — que en la barra puede ser una franja de nivel a lo
  largo de la cara superior, muy legible — y un solo cable para
  cargar (~1,4 h ideales a 5 V/1,5 A para ~2,5 Ah; menos con
  USB-C de 3 A) frente a cargar 4–6 módulos. Es la gran ventaja de
  uso: un gesto de encendido, un cable, un nivel de carga.
- Pero **no ahorra contactos ni imanes**: la barra lleva
  9 segmentos × 2 lados × 5 contactos + extremos = ~100 contactos,
  20 imanes y 20 aceros, frente a 80 contactos y 16+16 en
  4 módulos (120 y 24+24 en 6). Su PCB es de ~29 cm² frente a
  ~11 cm² de 4 módulos pequeños, aunque se monta una sola vez. El
  ahorro neto frente a 4 módulos probablemente sea modesto
  (electrónica y montaje), no proporcional a «una pieza en vez de
  cuatro»; frente a 6, algo mayor.
- **Datos**: tocar 8 píxeles son 8 líneas D entrando en la barra.
  Conectarlas todas exige muchos UART o multiplexor; lo razonable
  es D solo en algunos segmentos (p. ej. 1, 4 y 7) y el resto
  solo potencia, aceptando que un acople parcial que no toque
  ningún segmento con D no se anunciaría. Hay que decidirlo.
- **Protección por segmento**: contactos vivos en voladizo y en el
  lado exterior piden detección de vecino y habilitación por
  segmento, o al menos límite de corriente rápido global. Si se
  pone interruptor/sensor por segmento (9×), parte del ahorro de
  electrónica se evapora.
- **Redundancia**: con módulos, quitar o agotar uno degrada el
  brillo y el conjunto sigue (regla de arriba); con una barra,
  quitarla o que falle su única celda/boost apaga todo. Con dos
  barras se recupera la degradación elegante (una fuera: 8×8 a
  ~40 % con boost de 2,5 A).
- **Riesgo LiPo concentrado**: 7–11 Wh en una sola caja larga que
  se agarra, se flexiona y se cae, frente a 2,4 Wh por módulo
  repartidos. La flexión de la barra no debe llegar a la pouch
  (carcasa rígida de verdad o pouches segmentadas), el hinchado de
  una pouch larga necesita sitio a lo largo de 18 cm, y un evento
  térmico es de toda la energía a la vez. Nada de esto es
  prohibitivo (<100 Wh), pero el diseño mecánico de la celda manda
  más que en el módulo pequeño.

### Comparativa y recomendación

| | Barra 1×9 | Varias 1×1 repartidas |
|---|---|---|
| Energía por pieza | ~5–7,4 Wh útiles (12 mm) | 1,80 Wh útiles (modelo) |
| Inyección lateral | Repartida en 3–9 bordes: contactos sobrados | Un borde por módulo: 0,5–1 A según GND |
| Blanco pleno 8×8 | 2 barras con boost ≥2,4 A c/u | 6 módulos |
| Autonomía 8×8 típico | 0,93 h (1) / 1,85 h (2) | 0,90 h (4) / 1,35 h (6) |
| 3×3 | Sobredimensionada: 3× el ancho, más pesada que la malla | 1 módulo, en su sitio |
| Formas libres | Solo rectas largas; bloquea una fila | Cualquier forma, esquinas cóncavas |
| Uso diario | 1 cable, 1 botón, franja de nivel, asa/marco | N cables o carga por turnos, N botones coordinados |
| Fallo / quitar una | Apaga (1 barra) o degrada (2) | Degrada y sigue |
| Peso | 65–110 g en un borde | 56–120 g repartidos (4–6) |
| Coste | 1 electrónica grande; ~100 contactos | N electrónicas; 80–120 contactos |
| Riesgos nuevos | Tolerancia en 18 cm, celda larga, voladizos vivos | Celda 2×2 cm quizá irreal; reparto y carga tediosos |

**Recomendación (a decidir por Antonio)**: mantener el módulo 1×1
como sistema general y como primera batería a prototipar — es el
que sirve para 3×3 y formas libres, y valida celda, boost y
contactos — y tratar la barra como **accesorio opcional para
paneles rectangulares grandes** (8×8 con dos barras haciendo de
marco, marquesina 2×8, 5×5 de sobremesa con la barra de base), no
como sustituta. Si el uso principal resultara ser el panel 8×8, la
barra (mejor en variante 8+1 con extremo de control) probablemente
sea mejor producto que 4–6 módulos sueltos. Antes de decidir:
confirmar qué celda cabe de verdad en el 1×1 (si los 650 mAh no
salen, la balanza se mueve hacia la barra), por qué 9 segmentos y
no 8, y si se acepta una barra más gruesa (16 mm) a cambio de
~9–11 Wh útiles. Si se hace, especificaciones que salen del modelo:
boost de 2,5 A continuos con camino térmico, alimentación del bus
desde el centro con vertidos anchos, segmentos sin vecino
deshabilitados, D solo en algunos segmentos, marca de orientación
inequívoca y celda segmentada o carcasa que no flexione sobre la
pouch.

## API Lua propuesta para batería, sonido y radio

La aplicación corre en el maestro y usa la API `tacmag`. Propuesta
inicial, coherente con `docs/actual/arquitectura-v1.md`:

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

-- Micrófono (propuesta; solo magnitudes derivadas, nunca audio)
tacmag.sound.mic_available() --> true/false
tacmag.sound.mic_level()     --> 0..1 o nil si no hay micrófono
tacmag.on_beat(function(strength) end) -- golpe de ritmo detectado en local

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
  Eléctricamente no es neutro: lateral por un solo borde cuenta como
  fuente de 0,5 A (su GND lleva toda la salida); detrás de un píxel
  o tocando dos, vale el 1 A completo de la tabla de alimentación.
- ¿Puede cargarse por su USB-C mientras alimenta la malla, o solo fuera?
- ¿Cuánto dura la pulsación larga y cómo se evita el apagado accidental?
- ¿Un píxel + batería sin maestro debe hacer algo (lamparita mínima)?
- ¿Radio Bluetooth, Wi-Fi o ambas en el mismo módulo? ¿Un solo módulo
  radio por conjunto o repetidores?
- ¿Sonido solo notas/tonos o también voz/muestras?
- ¿Micrófono en el módulo sonido (propuesta 2026-12-31)? Solo con
  procesado local y magnitudes derivadas; indicador visible y
  permiso en el manifiesto si hay radio.
- ¿Cómo se distinguen al tacto los módulos no-pantalla? Textura, relieve
  o forma de la cara superior, para no confundirlos con píxeles.

## Impacto en la elección de chip

Al sacar batería y radio del maestro, **maestro y esclavos ya no
necesitan radio integrada**: se reabre la elección de un chip barato
sin radio para todos los píxeles (con RAM/flash suficientes en el
maestro para Lua), y el chip con Wi-Fi/Bluetooth queda confinado al
módulo radio opcional, donde la antena tiene su propio espacio. El
ESP32-C3 sigue siendo cómodo para el prototipo inicial, pero ya no es
requisito del producto; ver `docs/actual/microcontroladores.md`.

## Propuesta pendiente de decisión: arquitectura de batería con celdas reales (2026-12-30)

El modelo asumía 650 mAh en un módulo 1×1 (2×2 cm, 12 mm), pero una
celda real que quepa ahí da ~180 mAh (p. ej. familia 602020, 6×20×20 mm,
200 mAh nominales, descarga máx. ~1C; interior útil menor que 20×20).
Autonomía real ≈ 1/3 de la estimada. Celdas reales de referencia
(precios orientativos de catálogo, sin envío; verificar antes de comprar):

| Formato | Celda | mAh | Descarga | Wh útiles* | 3×3 típ. | 5×5 típ. | 8×8 típ. |
|---|---|---:|---|---:|---:|---:|---:|
| 1×1, 12 mm | ~602020 recortada | ~180 | ~1C (0,18 A) | 0,50 | 0,44 h | 0,16 h | — |
| 1×1, 16 mm | pouch gruesa ~10 mm | ~260 | ~1C | 0,72 | 0,64 h | 0,23 h | — |
| 1×1, 20 mm | pouch ~14 mm | ~340 | ~1C | 0,94 | 0,84 h | 0,30 h | — |
| 2×1, 12 mm | 802040 (8×20×40) | 650 | ~1C (0,65 A) | 1,80 | 1,6 h | 0,58 h | 0,22 h |
| Barra 1×9, 12 mm | 4× 802040 en paralelo | 2.600 | ~2,6 A | 7,19 | 6,4 h | 2,3 h | 0,90 h |

*Wh útiles = mAh·3,7 V·0,85 DoD·0,88 boost. Consumo típico del modelo:
25 mA/píxel a 5 V (3×3 = 1,13 W, 5×5 = 3,13 W, 8×8 = 8 W). En blanco
máximo (75 mA/píxel) dividir por 3; el límite global de brillo manda.
Corriente por borde: una 1×1 pequeña ni siquiera puede dar 0,5 A por su
único borde (1C = 0,18 A); la 2×1 inyecta por 2 bordes largos (~0,33 A
cada uno a plena carga de celda) y la barra por 9 (~0,29 A/borde con
2,6 A totales), dentro del diseño de 0,5 A/contacto. Peso estimado del
módulo: 1×1 ~14 g, 2×1 ~28 g, barra 65–110 g. Coste de celda: 1×1
~1–3 €, 802040 ~2–4 €, barra ~8–16 € en celdas (más PCB/boost/USB-C).

**Recomendación (pendiente de decisión de Antonio):** 2×1 como batería
estándar —recupera los 650 mAh que asumía el modelo, inyecta por dos
bordes y sigue siendo una pieza manejable—; 1×1 solo como batería
mínima para un píxel/lamparita o timbre, aceptando ~0,5 Wh; barra 1×9
como accesorio de panel rectangular grande. Cambios si se aprueba: CAD
con variante batería 2×1 (40×20×12, USB-C en extremo corto, imanes y
contactos en ambos segmentos), regla de reparto recalculada (una 2×1
por cada ~18 píxeles a brillo típico) y actualizar las autonomías de
este documento y del modelo (`sim/potencia.py`, `bat_mah` por formato).

## Recálculo 2026-12-30: LED WS2812B-V6 + batería 2×1

Supuestos que cambian: LED blanco 60→**36 mA** (V6, 12 mA/canal,
`docs/actual/leds.md`); píxel blanco 75→**51 mA**; típico = base 15 mA +
LED a 96/255 = **28,6 mA** (antes 25 mA hablados); batería estándar
propuesta **2×1, 650 mAh, 1,80 Wh útiles** (1×1 real ~180 mAh/0,50 Wh;
barra 1×9 2600 mAh/7,19 Wh). Modelo `sim/potencia.py` actualizado
(`i_led_max=0,036`, `bat_mah` por formato) y selftest en verde.

Autonomía con **una** batería de cada formato (típico / blanco máx):

| Panel | 1×1 (0,50 Wh) | 2×1 (1,80 Wh) | Barra (7,19 Wh) |
|---|---:|---:|---:|
| 1 píxel | 3,5 / 2,0 h | 12,6 / 7,1 h | 50 / 28 h |
| 3×3 | 0,39 / 0,22 h | 1,40 / 0,78 h | 5,6 / 3,1 h |
| 5×5 | 0,14 / 0,08 h | 0,50 / 0,28 h | 2,0 / 1,1 h |
| 8×8 | 0,05 / 0,03 h | 0,20 / 0,11 h | 0,79 / 0,44 h |

Corriente/caída (Rc=100 mΩ): 8×8 esquina blanco peor borde
2,36→**1,61 A** (0,80 A/contacto), Vmin 3,89→**4,47 V**: sigue sin
valer desde una esquina. 8×8 con 4 baterías 2×1 repartidas: borde
peor **0,22 A**, Vmin **4,96 V**, 0,82 A por batería en blanco pleno
(antes hacían falta 6 para blanco pleno; ahora **4**). 5×5 blanco
desde esquina: borde 0,61 A, Vmin 4,84 V; con 2 baterías, 0,29 A.

Baterías 2×1 por panel y regla: 3×3 **1** (blanco pleno);
5×5 **1** a típico / **2** blanco pleno; 8×8 **4 repartidas**
(blanco pleno; 2 solo con recorte). Regla: **una 2×1 por ≤18 px**
a típico por autonomía y **≤16 px** si se quiere blanco pleno con
reparto; nunca esquina única desde 5×5. Límite global recomendado:
defecto **96/255**, techo dinámico por fuentes/contactos (5×5 con
una 2×1: 69 %; 8×8 esquina con cargador 3 A: 47 % por contacto;
3×3 incluso con USB 500 mA: 100 %).

Base MCU 15 mA/píxel = 53 % del típico: dormirla a ~2 mA deja el
típico en 15,6 mA y casi **duplica** autonomía típica (3×3 con una
2×1: 1,40→2,57 h; 1 píxel 12,6→23,2 h). El sleep vale tanto como
el cambio de LED.


## Recálculo con MCU dormido entre eventos (2026-12-30, aprobado por Antonio)

Supuesto cambiado: base por píxel **15 → 2 mA**. Técnica en
firmware esclavo (`tacmag_idle.h/c`, política portable testeada):
reloj eco permanente **16 MHz** (PLL HSE×2; Sleep datasheet
CH32V203 V3.0 tabla 4-7-1: 1,64 mA a 16 MHz con periféricos,
~5 mA a 96 MHz), WFI eco/tickless entre eventos (despierta RX
USART o temporizador, máx. 50 ms por escaneo táctil), muestreo
táctil 10→50 ms y de raíl 25→100 ms en reposo largo, heartbeat
1 s suprimido si hubo tráfico de enlace hace <700 ms. Estimación
base: 1,64 mA sueño + ráfagas + LDO/guardas anti-phantom
≈ **1,9-2,2 mA** (modelo: 2,0). Sin STOP/STANDBY (perdería RX).
Píxel típico 28,6→**15,6 mA**; blanco máx 51→**38 mA**.
`sim/potencia.py` actualizado (`i_base=0,002`), selftest verde.

Autonomía con **una** batería (típico / blanco máx), antes→ahora
en 2×1: 1 px 12,6→**23,1 h**; 3×3 1,40→**2,57 h**;
5×5 0,50→**0,93 h**; 8×8 0,20→**0,36 h** (blanco: 7,1→9,5 /
0,78→1,05 / 0,28→0,38 / 0,11→0,15 h).

| Panel | 1×1 (0,50 Wh) | 2×1 (1,80 Wh) | Barra (7,19 Wh) |
|---|---:|---:|---:|
| 1 píxel | 6,4 / 2,6 h | 23,1 / 9,5 h | 92,5 / 37,9 h |
| 3×3 | 0,71 / 0,29 h | 2,57 / 1,05 h | 10,3 / 4,2 h |
| 5×5 | 0,26 / 0,10 h | 0,93 / 0,38 h | 3,7 / 1,5 h |
| 8×8 | 0,10 / 0,04 h | 0,36 / 0,15 h | 1,45 / 0,59 h |

Corriente/caída (Rc=100 mΩ): 8×8 esquina blanco peor borde
1,61→**1,20 A** (0,60 A/contacto), Vmin 4,47→**4,60 V**: sigue
sin valer desde una esquina por contacto. 8×8 con 4×2×1
repartidas: borde peor **0,17 A**, Vmin **4,97 V**, 0,61 A por
batería en blanco pleno. Baterías 2×1: 3×3 **1**; 5×5 **1**
incluso blanco pleno (0,95 A total < 1 A de la batería, antes
69 %); 8×8 **4** blanco pleno (**2** con recorte al 81 %).
Regla nueva: **una 2×1 por ≤25 px** a típico (≈0,9 h) y reparto
en paneles ≥5×5; nunca esquina única desde 5×5. Límite global:
defecto **96/255**, techo dinámico (8×8 esquina cargador 3 A:
83 % por contacto, antes 47 %).

Pendiente de hardware: medir base real dormida, baud/SysTick/
WS2812 a 16 MHz con osciloscopio, ráfaga RX en tickless sin
overruns y latencia táctil en deep (≤50 ms + debounce).

### Corrección 2026-12-30 (revisión externa): DEEP inalcanzable y latido global

Una revisión externa del commit `288495c` encontró dos bugs reales,
reproducidos con tests y corregidos (subidos en `e47b93a` y PR #2):

1. **DEEP nunca se activaba**: el HAL marcaba actividad con cada
   byte RX/TX, incluido el heartbeat propio y el del vecino cada
   1 s; la inactividad máxima era ~1 s < 10 s exigidos. Ahora la
   actividad que gobierna el sueño es solo de usuario/aplicación
   (toque u orden no-mantenimiento, `last_user_activity_ms` en el
   nodo portable). Se excluyen `HELLO`, `HEARTBEAT`, `ACK` y los
   informes periódicos `NEIGHBOR` que reenvían los nodos intermedios.
   La prueba de reposo en `firmware/robustez` comprueba que, en 60 s
   simulados sin interacción, la política permite entrar en DEEP a
   los 63 esclavos de una malla 8×8. Una orden de luz devuelve el
   esclavo a ECO.
2. **Falsas desconexiones por latido adaptativo global**: la
   supresión del heartbeat se decidía con una marca única por
   nodo; tráfico con ACK por un lado silenciaba el latido hacia
   los demás y ese vecino nos daba por desaparecidos a los 3,5 s.
   Ahora la marca y la supresión son **por lado**
   (`last_link_tx_ms[4]`, latido solo a los lados en silencio
   ≥700 ms). Test de regresión: órdenes con ACK por el oeste cada
   200 ms durante 4 s → el este sigue recibiendo su heartbeat.

**Efecto en autonomía: las cifras de arriba se sostienen.** La
base ~2 mA sale de la corriente Sleep a 16 MHz (1,64 mA datasheet),
común a ECO y DEEP (ambos WFI; DEEP solo reduce despertares:
tick 1 ms → tickless ≤50 ms, muestreo táctil/raíl más espaciado).
Que DEEP no se activara no invalidaba la estimación, y ahora que
se activa las ráfagas en reposo largo bajan, no suben. El latido
por lado añade como mucho una trama/s por lado en silencio
(~1 % de duty): despreciable. Salvedades que siguen: es estimación
sin medir, y la base es la del **esclavo**; el maestro RP2354
consumirá más, así que la cifra de 1 píxel (que es maestro) es
optimista hasta medirlo por separado.
