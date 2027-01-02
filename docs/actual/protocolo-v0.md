> **Documento vigente de detalle** (2026-12-31). La especificación normativa y corta es [especificacion.md](especificacion.md); si hay conflicto, manda la especificación y el registro en [../decisiones.md](../decisiones.md).

# Protocolo binario TacMag v0

Protocolo entre píxeles vecinos y, por reenvío salto a salto, entre cada
esclavo y el maestro/coordinador. Implementación de referencia en
`firmware/common/tacmag_protocol.h/.c` (C99 portable, sin dependencias),
con tests en `firmware/tests/test_protocol.c`.

## Principios

- **Un hilo de datos por lado**, semidúplex open-drain, reposo en alto con
  pull-up a 3,3 V. Nadie fuerza un 1: quien transmite tira a masa para los
  ceros y suelta para los unos. Dos vecinos hablando a la vez no se pelean
  eléctricamente; como mucho, la trama se corrompe y se reintenta.
- **Velocidad inicial: 19200 baudios** (8N1, bit-banging con interrupción).
  Es prudente para contactos magnéticos y para muestrear 4 lados con un
  solo núcleo. Una orden de luz completa son ~20 bytes ≈ 10 ms en el cable;
  sobra para toques y animaciones, que se ejecutan localmente.
- **El maestro no envía fotogramas**: envía cambios y órdenes de animación
  temporizadas (parpadeo, respiración, patrón) que el esclavo ejecuta solo.
- **La energía depende de la pasarela o batería**: un fragmento sin
  alimentación está apagado y no participa. El protocolo no necesita
  estados "dormido sin coordinador" para esclavos sin energía; sí debe
  tolerar que un fragmento alimentado pierda al coordinador (deja de
  recibir órdenes y conserva/apaga su luz según la aplicación).

## Formato de trama

Antes de la codificación de línea:

| Bytes | Campo | Notas |
| ---: | --- | --- |
| 0 | versión (4 bits altos) + flags (4 bajos) | versión = 0 |
| 1 | tipo de mensaje | ver tabla |
| 2–5 | origen `src` | uint32 LE; derivado de la MAC eFuse; 0 = sin asignar |
| 6–9 | destino `dst` | uint32 LE; 0 = broadcast |
| 10–11 | secuencia `seq` | uint16 LE, contador por origen |
| 12 | TTL | saltos restantes; 1 = solo enlace local |
| 13 | longitud de payload | 0–48 |
| 14… | payload | según tipo |
| últimos 2 | CRC-16/CCITT-FALSE | big-endian, sobre todo lo anterior |

En el cable la trama va **codificada con COBS y terminada en `0x00`**. COBS
garantiza que ningún byte interno es cero, así que el receptor se
resincroniza tras ruido, rebotes de contacto o microcortes buscando el
siguiente `0x00`. El parser de referencia (`tacmag_parser_feed`) consume
byte a byte, descarta tramas corruptas y cuenta buenas/malas para
diagnóstico.

Flags: `0x01` = se pide ACK de enlace; `0x02` = esta trama es un ACK;
`0x04` = trama reenviada por un nodo intermedio (su `src` es el
origen, no el vecino físico por el que llega). `0x08` reservado.

## Tipos de mensaje

| Tipo | Nombre | Dirección | TTL típico | Payload |
| ---: | --- | --- | ---: | --- |
| `0x01` | `HELLO` | cualquiera → vecinos (maestro y USB se reenvían) | 1 (maestro y USB 128) | rol (0 esclavo, 1 maestro, 2 USB), versión FW mayor/menor, máscara de vecinos |
| `0x02` | `HEARTBEAT` | cualquiera → vecinos | 1 | uptime s (u32 LE), máscara de vecinos |
| `0x03` | `ACK` | vecino → vecino | 1 | secuencia confirmada (u16 LE), origen confirmado (u32 LE) |
| `0x04` | `NEIGHBOR` | esclavo → maestro | 16 | lado (0 N, 1 E, 2 S, 3 O), conectado 0/1, id del vecino (u32 LE) |
| `0x05` | `ERROR` | esclavo → maestro | 16 | código, detalle (u16 LE) |
| `0x06` | `POWER` | esclavo → maestro | 16 | tensión de raíl mV (u16 LE), batería % (255 = n/a) |
| `0x07` | `CLOCK_SYNC` | maestro → todos | 16 | tiempo del coordinador (a definir) |
| `0x20` | `TOUCH` | esclavo → maestro | 16 | pulsado 0/1, duración previa ms (u16 LE) |
| `0x21` | `SHAPE` | maestro → todos | 16 | resumen de forma (reservado) |
| `0x40` | `LIGHT` | maestro → píxel | 16 | r, g, b, brillo |
| `0x41` | `BLINK` | maestro → píxel | 16 | r, g, b, brillo, periodo ms (u16 LE), fase ms (u16 LE) |
| `0x42` | `BREATHE` | maestro → píxel | 16 | igual que `BLINK` |
| `0x43` | `PATTERN` | maestro → píxel | 16 | id de patrón (1 SOS, 2 semáforo, 3 cálido), brillo |
| `0x44` | `OFF` | maestro → píxel | 16 | — |
| `0x45` | `BRIGHTNESS_LIMIT` | maestro → píxel/todos | 16 | límite 0–255 |
| `0x46` | `FRAME_MAP` | maestro → todos | 128 | asignar índices por ID |
| `0x47` | `FRAME_DATA` | maestro → todos | 128 | preparar fragmento de fotograma RGB |
| `0x48` | `FRAME_PRESENT` | maestro → todos | 128 | presentar cuadro preparado |

La extensión de fotogramas del firmware 0.2 se describe en [fotogramas.md](fotogramas.md).

## Descubrimiento de vecinos y coordinador

1. Al arrancar, cada esclavo envía `HELLO` por los cuatro lados y luego
   cada 5 s; `HEARTBEAT` cada 1 s. Ambos con TTL 1: no se reenvían. El
   `HELLO` del maestro es un anuncio del coordinador con TTL 128 que sí
   se reenvía (con flag `0x04`), para que lo aprendan nodos lejanos.
2. Solo una trama de enlace local sin flag de reenviada
   (`HELLO`/`HEARTBEAT`/`ACK`) marca ese lado como ocupado por el `src`
   y refresca su temporizador. Una trama reenviada conserva el `src`
   del origen lejano: tomarlo por vecino inventa aristas falsas
   (cazado en el arnés host, ver `firmware/host-lua/README.md`).
3. Sin tramas durante 3,5 s, el vecino se da por perdido y se avisa al
   maestro con `NEIGHBOR` de desconexión. El coordinador también expira
   si deja de anunciarse 3,5 s, sea vecino directo o remoto.
4. El esclavo aprende quién es el coordinador del anuncio `HELLO` con
   rol maestro. Entre maestros vigentes gana el id menor. Las pasarelas
   USB quedan fuera de la elección. Las órdenes de los demás maestros
   se ignoran. El lado padre se reelige en cada época de anuncio (la
   primera copia en llegar marca el camino más corto) y si el padre cae
   el toque inunda hasta reparentar. Al aprender coordinador se reportan
   las aristas este/sur (cada arista la cuenta un extremo) con `NEIGHBOR`
   dirigido por el padre, acompasado, con repetición a los 3 s y refresco
   cada 30 s; sin coordinador, el toque va en broadcast y el `NEIGHBOR`
   espera, porque en broadcast inundaría la malla densa.
5. En el maestro, un nodo lejano con aristas en el grafo no caduca por
   silencio (su heartbeat TTL 1 nunca llega); sale cuando los informes de
   desconexión borran sus aristas. Las aristas directas caducan a los
   3,5 s sin `HELLO`/`HEARTBEAT` del vecino físico.

### Maestro secundario

Un maestro que pierde la elección conserva su id y sigue anunciando su
rol para poder recuperar la coordinación. Mientras tanto se comporta como
píxel y relevo. Solo acepta órdenes de luz del ganador. Si son para él,
entrega al LED el payload sin la ruta. Si son para otro píxel, consume un
salto de la ruta y reenvía la trama. El límite de brillo difundido por el
ganador se aplica también al LED local.

Los toques locales y los de otros píxeles suben por el lado desde el que
llegó el anuncio del ganador. Una pulsación local usa los mismos refrescos
de duración que en el esclavo. Solo el coordinador notifica a Lua. El
secundario anuncia sus vecinos al cambiar de coordinador, al detectar
cambios físicos y cada 5 s. Así el ganador puede descubrir un esclavo
situado detrás del secundario aunque el esclavo solo tenga vecino al oeste.

Al cambiar el ganador se descartan las órdenes pendientes de la elección
anterior y se apaga la escena local antes de aceptar la primera orden nueva.
Cuando el secundario recupera la coordinación vuelve a usar su propio
catálogo y presupuesto de brillo.

## Presencia de vecinos directos

Un ACK de enlace local válido de un vecino ya identificado por ese lado
renueva su presencia en el maestro, igual que un HELLO o HEARTBEAT. Los
esclavos pueden omitir temporalmente el HEARTBEAT de un lado cuando
acaban de transmitir un ACK. Sin esa renovación simétrica, una malla
activa de 64 piezas podía perder falsamente sus aristas directas por
timeout. Los ACK reenviados, desconocidos o de otro lado no crean ni
sustituyen una arista.

## Reenvío, deduplicación y TTL

- Un nodo procesa una trama si va dirigida a él o es broadcast.
- Si no va dirigida solo a él, queda TTL > 1 y **no la había visto antes**
  (caché de deduplicación por `(src, seq)`, 128 entradas en anillo que
  caducan a los 10 s), la reenvía con TTL−1. La dedup va antes de aplicar:
  una copia tardía no reaplica una orden vieja, pero sí se re-ACKa. La
  secuencia se siembra al boot para no reutilizar `(src, seq)` tras un
  reinicio.
- La deduplicación corta los bucles de la malla; el TTL (128 por
  defecto, subido desde 16 el 2026-12-30) es la segunda red de
  seguridad y cubre el diámetro de cualquier malla que el maestro
  admite (128 nodos): una tira 1×100 o la diagonal de un 10×10
  (18 saltos) ya no cabían en 16. La ruta por origen empaquetada a
  2 bits/salto cabe en el payload de 48 B hasta ~156 saltos en la
  orden más ancha. El coste es latencia, no alcance: a 19200
  baudios cada salto añade ~10 ms, así que el extremo de una tira
  larga responde en ~1 s; las órdenes dirigidas van por ruta BFS,
  no inundando, y la caché de dedup (128 entradas, 10 s) sigue
  acotando las inundaciones de broadcast.
- Al reenviar se pone el flag de reenviada (`0x04`) y se **conserva**
  `ACK_REQUESTED`: el ACK es salto a salto (ver abajo). El destino del
  reenvío, por orden de preferencia: ruta por origen adjunta a la orden
  (el maestro añade tras el payload los lados BFS empaquetados a 2 bits y
  cada esclavo consume su salto), lado padre si va al coordinador, ruta
  aprendida `(dst → lado)` de tramas anteriores, o inundación por todos
  los lados excepto el de llegada.

## ACK y reintentos

- Durante el primer segundo con el dedo puesto, el esclavo repite
  el `TOUCH` pulsado cada 200 ms **sin** `ACK_REQUESTED` (la
  repetición lleva la duración ya pulsada, >0; un pulsar nuevo
  lleva 0, y los 4 bits altos de la duración son la época de
  arranque del esclavo, para ignorar tramas reordenadas de antes
  de un reinicio): es la señal de vida
  que el maestro exige para derivar el toque largo: la repetición
  debe confirmar una duración >=600 ms (y ser fresca, <350 ms);
  un refresco de 400 ms aún fresco a los 600 ms no basta, porque
  la pieza pudo retirarse a los 401 ms. Retirar el píxel con el dedo puesto lo
  deja sin energía y corta la repetición mucho antes de que el
  timeout de vecino (3,5 s) note la desaparición, así que no hay
  toque largo fantasma (p. ej. borrado accidental del dibujo). El
  maestro trata la repetición como refresco, no como toque nuevo.
- Los mensajes importantes (`TOUCH` de pulsar/soltar, `NEIGHBOR`,
  órdenes de luz) llevan `ACK_REQUESTED`. Responde `ACK` el vecino físico que entregó la trama,
  vaya dirigida a él, a otro o en broadcast, con la secuencia y el origen
  confirmados en el payload: es un ACK **salto a salto**, no extremo a
  extremo, y cada salto reintenta el suyo.
- Si en 120 ms no llega ACK, se retransmite la misma trama (misma
  secuencia, para que la deduplicación la reconozca) hasta 7 veces
  (ventana ~1 s: cubre microcortes y rebotes largos).
- Hay un solo mensaje pendiente de ACK por nodo: un mensaje propio
  sustituye al anterior y un reenvío nunca pisa un pendiente. El maestro
  además encola órdenes (64) con ritmo por lado de salida, fusión por
  destino y caché de última orden, para que una ráfaga de panel entero
  no desborde las colas TX ni un re-render idéntico genere tráfico.
- Antes de transmitir se escucha la línea: si está baja, se espera; y se
  añade un backoff aleatorio de 0–1,5 ms para deshacer colisiones. Durante
  la transmisión, si al soltar la línea para un 1 esta sigue baja, hay
  colisión y se aborta el byte.

## Límites y seguridad

- Payload máximo 48 bytes; trama máxima en el cable 66 bytes. Todo lo que
  exceda se descarta sin procesar.
- CRC incorrecto, versión desconocida o longitud incoherente: trama
  descartada en silencio (solo se cuenta para diagnóstico).
- El brillo tiene límite local por defecto (96/255) además del que pida la
  orden: un maestro confundido no debe poder pedir corriente ilimitada.
- Este protocolo no autentica: cualquiera con acceso físico a un contacto
  puede inyectar tramas. Aceptable en prototipo; la actualización de
  firmware y las aplicaciones necesitarán firma, como ya estaba previsto.

Validación software de todo lo anterior, con números y límites:
`docs/historia/validacion-protocolo.md` (herramienta en `firmware/robustez/`).

## Qué falta validar en hardware

- Tasa de errores real a 19200 baudios con contactos magnéticos, al unir,
  separar y flexionar.
- Si el muestreo en ISR (bloqueo ~0,5 ms por byte) afecta al LED WS2812B
  (que también es sensible a tiempos) o al tacto.
- Colisiones reales cuando dos vecinos transmiten a la vez y eficacia del
  backoff.
- Tiempo de descubrimiento y de propagación toque→maestro→luz en 2, 3 y
  2×2 piezas.
- Si 19200 se queda corto para letras desplazándose con muchas órdenes, o
  si basta porque las animaciones son locales.

## Extensión de aplicaciones por USB-C

La [pasarela](usb.md) anuncia cada 1,5 s un HELLO de 9 bytes con TTL 128.
Tras los cuatro bytes básicos añade capacidades u16 (bit 3, fuente),
porcentaje de batería 255 y presupuesto neto de ruta en mA u16. El maestro
deja de contar el presupuesto tras 4,5 s sin anuncio. Solo los maestros
compiten por coordinar, con preferencia por el identificador menor.
El maestro deja de considerar a un candidato tras 4,5 s de silencio.

Los maestros guardan la última secuencia de HELLO aceptada para cada
pasarela, incluso cuando anuncia 0 mA. Los esclavos y maestros secundarios
guardan por separado la de BRIGHTNESS_LIMIT para el coordinador que les
envía el límite. Un cambio de origen inicia su propia referencia. Los
límites dirigidos a terceros en tránsito no modifican la referencia local.

Durante 4,5 s desde la última aceptación, solo se admite un avance de
1 a 32767 módulo 65536. El paso de 65535 a 0 es válido. Ni un duplicado
ni una trama anterior por otro borde renuevan ese plazo. El receptor
descarta la actualización antes de aplicarla o retransmitirla.

Estos mensajes de v0 carecen de identificador de arranque. Si un reinicio
resemilla el contador hacia atrás, al vencer la ventana se toma como
referencia la siguiente trama que pase la deduplicación. Durante ese
intervalo puede persistir el límite anterior. Una trama inédita retrasada
más allá de la ventana puede confundirse con un nuevo arranque. La
protección física de corriente de cada entrada sigue siendo necesaria.

El PC usa el mismo formato v0 sobre CDC. Un HELLO vacío a destino 0 se
resuelve localmente. La respuesta conserva la secuencia, lleva como origen
el id de la pasarela y como payload el id u32 del maestro elegido (0 si
todavía no se conoce). Para los ficheros, el PC fija ese destino. La
pasarela sustituye origen y secuencia, pone TTL 128 y pide ACK. Rechaza
otros destinos y órdenes ajenas al servicio. Los relevos solo ven tramas.

Los enteros del payload son little-endian. Cada operación empieza por una
sesión u32 distinta de cero, incluida en los 48 bytes máximos. BEGIN, DATA,
END y CANCEL de una instalación comparten sesión. Para consultas
independientes el cliente elige una sesión nueva.

| Tipo | Tras la sesión | Datos de éxito en RESULT |
|---|---|---|
| 60h BEGIN | tamaño u32 y SHA-256 binario del paquete completo | siguiente offset u32 |
| 61h DATA | offset u32 y 1–40 bytes | siguiente offset u32 |
| 62h END | vacío | vacío tras verificación y publicación |
| 63h CANCEL | vacío | vacío |
| 64h LIST | índice u8 desde 0 | activa u8, longitud u32, versión 3 × u16, id de 1–31 bytes |
| 65h GET | índice u8 y offset u32 | offset u32 y hasta 38 bytes |
| 66h ACTIVATE | id en ASCII | vacío |
| 67h RESULT | tipo original u8, estado u8 y datos opcionales | — |

GET con offset 0xffffffff devuelve longitud u32 y SHA-256 de los bytes
almacenados. LIST termina con estado 8. Los estados 0–9 significan, en orden,
éxito, petición incorrecta, ocupado, offset incorrecto, hash incorrecto,
paquete o versión rechazados, catálogo lleno, fallo de flash, ausente y
error de ejecución Lua.

El PC espera RESULT antes del siguiente fragmento. Reintenta hasta cuatro
envíos con nueva secuencia, manteniendo el origen, sesión, offset y datos.
La espera por intento es de tres segundos. Los duplicados de DATA deben
coincidir con lo recibido. El maestro recuerda la última operación final
confirmada. El ACK de enlace solo confirma ese salto. Tras 15 s sin progreso
o al perder la elección se libera la sesión. Otro origen recibe ocupado
durante la escritura. Un corte antes de END descarta la copia temporal.
