# Maestro TacMag en Pico 2 (RP2350) con Pico SDK

Firmware real del maestro/coordinador para prototipar con una
Raspberry Pi Pico 2 (el chip final es el RP2354A, mismo silicio
RP2350 con flash en el encapsulado). Enlaza la lógica portable
`../tacmag_master.c`, el binding `../tacmag_lua.c`
(`-DTACMAG_WITH_LUA`), el protocolo `../../common/tacmag_protocol.c`
y Lua 5.4.7 de `tools/lua/src` (core + base/table/string/math;
sin `os`/`io`/`debug`/`package`, sin `lua.c`/`luac.c`/`linit.c`).
El coordinador arranca con IntelliLamp de fábrica si no hay catálogo.
Para probar aplicaciones persistentes, consulta [la reserva de flash y el
cliente USB](../../../docs/actual/usb.md) antes de activar `TACMAG_APP_FLASH`.

## Qué hace el HAL (`main.c` + `tacmag.pio`)

- **Consola USB CDC** (`stdio` por USB, sin UART): log de arranque
  con id y pines, tacto y estadísticas
  cada 10 s. Latido en el LED de la Pico 2 (GP25).
- **4 enlaces a vecinos** (N=GP2, E=GP3, S=GP4, W=GP5, de
  `../board_config.h`): un hilo semidúplex open-drain por lado,
  UART 8N1 a **19200 baudios** (`docs/actual/protocolo-v0.md`) por PIO.
  RX en PIO0 SM0–3 con ISR a anillos de 256 B por lado; TX en
  PIO1 SM0–3 modulando la *dirección* del pin (valor siempre 0:
  pindir=1 tira a masa, pindir=0 suelta y manda el pull-up;
  nunca se fuerza un 1). El pin lleva función PIO1 y PIO0 lee la
  entrada del pad, que en el RP2350 está siempre conectada.
  Cola TX de 4 tramas por lado, escucha antes de transmitir
  (espera hueco si el vecino habla, con tope de 60 ms) y descarte
  del eco propio en la ISR. Pull-up interno activado además del
  externo que pida el enlace.
- **LED local WS2812B** en GP6 por PIO2 SM0 (800 kHz, GRB), con
  motor local para las órdenes que el maestro se manda a sí
  mismo: fijo, parpadeo, respiración y patrones
  `warm`/`traffic`/`sos`/`off`.
- **Tacto por software** en GP26/ADC0: descarga el electrodo a
  masa, lo suelta con el pull-up interno y cuenta lecturas ADC
  hasta cruzar un umbral; un dedo añade capacidad y la cuenta
  sube. Línea base con EMA lenta en reposo, umbral +50 % (o +4
  cuentas), antirrebote de 3 muestras a 20 ms. **Básico y sin
  calibrar**: loguea la cuenta cruda 1 vez/s por USB para ajustar
  en placa. Si no da la talla, TTP223 externo solo en el maestro.
- **Id de nodo**: hash FNV-1a del `unique_id` de 8 bytes de la
  flash (nunca 0).
- La consola USB es de desarrollo. El presupuesto de brillo llega por
  la malla desde el módulo USB-C o la batería.
- Lua sin `LUA_32BITS`: los id son u32 y con enteros Lua de
  32 bits un id > 2³¹ se vería negativo en las apps; el RP2350
  tiene coprocesador double y 520 KB de RAM.

## Instalar dependencias (local, fuera de git)

Todo va en `tools/` del repo (ignorado por git). Versiones con
las que se compiló: Pico SDK 2.2.0, Arm GNU Toolchain 14.2.Rel1,
Lua 5.4.7 (ya estaba en `tools/lua`), CMake ≥ 3.13 y un
compilador C del host (pioasm se compila del SDK).

```sh
cd tools
git clone --depth 1 --branch 2.2.0 https://github.com/raspberrypi/pico-sdk.git
cd pico-sdk && git submodule update --init --depth 1 lib/tinyusb
cd ..
curl -fLO https://developer.arm.com/-/media/Files/downloads/gnu/14.2.rel1/binrel/arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi.tar.xz
mkdir arm-gcc
tar -xJf arm-gnu-toolchain-14.2.rel1-x86_64-arm-none-eabi.tar.xz -C arm-gcc --strip-components=1
```

(Solo hace falta el submódulo tinyusb para el stdio USB; el resto
—cyw43, lwip, mbedtls, btstack— no se usa en la Pico 2 sin Wi-Fi.)

## Compilar

```sh
cd firmware/rp2354-master/pico
./build.sh
```

`build.sh` pone `tools/arm-gcc/bin` en el PATH, apunta
`PICO_SDK_PATH` a `tools/pico-sdk` y compila en `build/`
(Release, board `pico2`). Salidas: `build/tacmag_master.uf2`
(para arrastrar a la Pico 2 en modo BOOTSEL),
`build/tacmag_master.elf` y `.bin`/`.hex`/`.map`.
A mano sería:

```sh
export PICO_SDK_PATH=$PWD/../../../tools/pico-sdk
export PATH=$PWD/../../../tools/arm-gcc/bin:$PATH
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Probar el enlace a 115200 baudios (ambos extremos a la vez):
`./build.sh -DTACMAG_LINK_BAUD=115200` (queda en la caché de
CMake; para volver a 19200, reconfigurar con
`-DTACMAG_LINK_BAUD=19200` o borrar `build/`). Pendiente de
fijar con el protocolo: `docs/historia/comunicacion-electrica.md`
menciona 115200 como margen frente a los 19200 de
`docs/actual/protocolo-v0.md`.

## Tamaños (compilación limpia, Release, 2026-12-30)

```
$ arm-none-eabi-size build/tacmag_master.elf
   text    data     bss     dec     hex
 243960       0   13376  257336   3ed38
```

- **Flash**: imagen `.bin` de 239.864 B (≈234 KiB) de los 4 MB
  de la Pico 2; `.uf2` de 480.256 B. Incluye Lua 5.4.7, TinyUSB
  CDC y el `printf` de newlib con double (`_vfprintf_r`,
  `_strtod_l`, `_dtoa_r` son de lo más grande tras `luaV_execute`).
- **RAM estática**: `.data` 11.256 B + `.bss` 13.104 B ≈ 24,6 KB
  (el `master` solo son 7.316 B por los 128 nodos). Quedan
  ≈488 KB de heap para `malloc`/Lua (de `__bss_end__` a
  `__HeapLimit`) y 2 KB de pila del núcleo 0, sobre 520 KB.
- **Warnings**: ninguno de compilación con `-Wall -Wextra` en
  nuestro código ni en Lua; solo el aviso de CMake de que no hay
  picotool instalado y lo compila de las fuentes del SDK.

## Qué falta validar en placa (nada de esto se ha probado en hardware)

1. Que el UF2 arranca en una Pico 2 real, enumera el CDC y el
   log sale (id, IntelliLamp, estadísticas, latido GP25).
2. WS2812 en GP6: orden GRB, tiempos T1/T2/T3 y que el patrón
   cambia con cada toque (o forzando `local_light`).
3. Enlaces: con osciloscopio/logic analyser, reposo en alto,
   start a masa, 8N1 a 19200, nunca se fuerza un 1; y que PIO0
   recibe por un pin con función PIO1 (entrada siempre conectada
   según datasheet). Después, hablar con un esclavo CH32V203
   real: HELLO, descubrimiento, toque reenviado, orden de luz.
4. Colisiones semidúplex: dos vecinos transmitiendo a la vez,
   eco propio descartado, escucha-antes-de-hablar suficiente.
5. Tacto ADC en GP26 con electrodo real: cuentas en reposo/con
   dedo, umbral y deriva; decidir si basta o va TTP223.
6. Consumo/límite de brillo con y sin USB, y comportamiento al
   conectar/desconectar vecinos en caliente (contactos
   magnéticos: rebotes, microcortes, resincronización COBS).
7. Pines de `board_config.h` contra el datasheet y la PCB
   18,4 × 18,4 mm del RP2354A (en la Pico 2 sobran; en la PCB habrá que
   reasignar y revisar strapping/USB).
8. Lua: tiempo de handler frente a la RX (la ISR amortigua
   256 B/lado ≈ 130 ms a 19200), memoria del intérprete con apps
   reales y límite de instrucciones/memoria (hoy sin límite).
