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
- **Sin maestro/USB no hay energía ni programa**: un fragmento sin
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
| `0x01` | `HELLO` | cualquiera → vecinos (maestro: anuncio reenviado) | 1 (maestro 16) | rol (0 esclavo, 1 maestro, 2 USB), versión FW mayor/menor, máscara de vecinos |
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

## Descubrimiento de vecinos y coordinador

1. Al arrancar, cada esclavo envía `HELLO` por los cuatro lados y luego
   cada 5 s; `HEARTBEAT` cada 1 s. Ambos con TTL 1: no se reenvían. El
   `HELLO` del maestro es un anuncio del coordinador con TTL 16 que sí
   se reenvía (con flag `0x04`), para que lo aprendan nodos lejanos.
2. Solo una trama de enlace local sin flag de reenviada
   (`HELLO`/`HEARTBEAT`/`ACK`) marca ese lado como ocupado por el `src`
   y refresca su temporizador. Una trama reenviada conserva el `src`
   del origen lejano: tomarlo por vecino inventa aristas falsas
   (cazado en el arnés host, ver `firmware/host-lua/README.md`).
3. Sin tramas durante 3,5 s, el vecino se da por perdido. El nodo avisa al
   maestro con `NEIGHBOR` (cuando el reenvío esté activo) y, si el perdido
   era el coordinador, olvida su id hasta el siguiente `HELLO` de maestro.
4. El esclavo aprende quién es el coordinador del anuncio `HELLO` con
   rol maestro o USB, y recuerda el lado de llegada con mayor TTL como
   lado padre (camino más corto al maestro). Al aprenderlo reporta sus
   vecinos con `NEIGHBOR` dirigido por el padre; los toques también
   suben dirigidos por el padre. Sin coordinador conocido, el toque va
   en broadcast y el `NEIGHBOR` se espera a aprenderlo: en una malla
   densa, reportar vecinos en broadcast inunda la red y el
   descubrimiento no completa (panel 11×5 en el arnés host).

## Reenvío, deduplicación y TTL

- Un nodo procesa una trama si va dirigida a él o es broadcast.
- Si no va dirigida solo a él, queda TTL > 1 y **no la había visto antes**
  (caché de deduplicación por `(src, seq)`, 128 entradas en anillo), la
  reenvía por todos los lados excepto el de llegada, con TTL−1.
- La deduplicación corta los bucles de la malla; el TTL (16 por defecto)
  es la segunda red de seguridad. Una malla de más de 16 saltos de diámetro
  necesitaría subirlo.
- Al reenviar se quita el flag de ACK (es solo entre vecinos directos,
  no extremo a extremo) y se pone el flag de reenviada (`0x04`). Una
  trama dirigida al coordinador se reenvía solo por el lado padre, sin
  inundar; el resto, por todos los lados excepto el de llegada.

## ACK y reintentos

- Los mensajes importantes (`TOUCH`, órdenes de luz) llevan
  `ACK_REQUESTED`. El vecino directo responde `ACK` con la secuencia.
- Si en 120 ms no llega ACK, se retransmite la misma trama (misma
  secuencia, para que la deduplicación la reconozca) hasta 3 veces.
- En v0 hay un solo mensaje pendiente de ACK por nodo; si se envía otro, el
  anterior se da por abandonado. Suficiente para la demo; revisar cuando el
  maestro envíe órdenes a muchos píxeles seguidos.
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
