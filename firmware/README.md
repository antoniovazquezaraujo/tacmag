# Firmware TacMag

Primera versión del firmware de nodo para el prototipo físico con
ESP32-C3. Todavía no hay hardware para probarlo: lo que está verificado y
lo que no se dice explícitamente abajo.

## Estructura

```text
firmware/
  common/
    tacmag_protocol.h   codec del protocolo binario v0 (C99 portable)
    tacmag_protocol.c
  tests/
    test_protocol.c     tests del codec para escritorio
    Makefile
  historia/esp32c3-node/  (plan superado)
    tacmag_node.ino     sketch Arduino del nodo (maestro o esclavo)
    tacmag_config.h     rol, pines y parámetros del enlace
```

Especificación del protocolo: `docs/actual/protocolo-v0.md`.
Cableado y plan de pruebas: `docs/actual/prototipo-fisico.md`.

## Por qué C99 para el codec y Arduino para el nodo

- El codec es la parte que debe ser idéntica en maestro, esclavos y tests:
  C99 sin dependencias se compila en escritorio para testear y en el
  ESP32-C3 sin cambios, y seguiría sirviendo si el esclavo final cambia de
  chip. Un codec en JS habría encajado con los tests del simulador, pero
  no se podría reutilizar en el firmware real.
- Arduino-ESP32 es lo más simple para el primer prototipo: grabar por
  USB-C, consola serie y `neopixelWrite()` (driver RMT del core) sin
  librerías externas. ESP-IDF daría más control (tareas, RMT, UART por
  hardware) y es el destino probable cuando entre Lua en el maestro, pero
  para validar enlace/tacto/LED solo añade fricción.

## Tests del codec

```sh
cd firmware/tests
make test
```

Cubren CRC con vector conocido, ida y vuelta con payloads con ceros y de
tamaño máximo, corrupción detectada, parser de flujo con ruido y
resincronización, deduplicación y constructores de payload.

## Compilar y grabar el nodo (cuando haya placas)

1. Instalar Arduino IDE o `arduino-cli` con el core **Arduino-ESP32 3.x**.
2. Copiar `common/tacmag_protocol.h` y `common/tacmag_protocol.c` junto a
   `historia/esp32c3-node/  (plan superado)tacmag_node.ino` (el sketch los incluye como archivos
   locales). Alternativa: añadir `firmware/common` a la ruta de includes
   si se usa PlatformIO.
3. En `tacmag_config.h`, poner `TACMAG_IS_MASTER 1` para la placa maestro
   y `0` para los esclavos. Grabar cada placa por separado, sin unirlas.
4. Placa: "ESP32C3 Dev Module" (o la que corresponda al clon), con
   **USB CDC On Boot: Enabled** para ver la consola por el USB-C nativo.
5. Cablear según `docs/actual/prototipo-fisico.md` y seguir su plan de pruebas.

## Qué está verificado y qué no

Verificado en esta sesión, sin hardware:

- Tests del codec en escritorio: pasan (ver salida de `make test`).
- Sintaxis C++ del sketch comprobada con `g++ -fsyntax-only` contra un
  stub mínimo de Arduino.h, en variante maestro y esclavo. Esto caza
  errores de sintaxis y de nombres, **no** es una compilación Arduino.

No verificado (requiere placas o toolchain ESP32):

- Que el sketch compile con Arduino-ESP32 3.x tal cual: nombres exactos
  (`neopixelWrite`, `attachInterruptArg`, `ESP.getEfuseMac`) y ajustes de
  placa del clon SuperMini concreto.
- Tiempos reales del bit-banging a 19200 baudios, recepción en ISR por
  cuatro lados y convivencia con el LED WS2812B.
- Tacto con TTP223 a través de difusor, alimentación entre piezas,
  realimentación por datos y demás riesgos de `docs/actual/prototipo-fisico.md`.

## Qué hace esta primera versión

- Anuncia `HELLO`, late cada segundo, detecta vecinos por lado y su
  pérdida por timeout.
- Envía toques al coordinador (o en broadcast si aún no lo conoce), con
  ACK de enlace y reintentos.
- Reenvía tramas salto a salto con deduplicación y TTL.
- Ejecuta órdenes de luz locales: color fijo, parpadeo, respiración,
  patrones SOS/semáforo/cálido, apagado y límite de brillo.
- Maestro demo: cada toque (propio o de un esclavo) cambia el color del
  píxel tocado, rotando una paleta. Es el sustituto temporal del runtime
  Lua: valida el transporte completo toque → maestro → orden → LED.

Pendiente después de la primera prueba con hardware: intérprete Lua y API
`tacmag` en el maestro, anuncio de coordinador reenviado para esclavos a
más de un salto, mensaje `NEIGHBOR` hacia el maestro para construir la
forma, y medida de energía (`POWER`).
