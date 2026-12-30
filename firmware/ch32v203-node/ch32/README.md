# Compilar el esclavo para CH32V203C8T6

Firmware fijo del píxel esclavo compilado para el chip real
(autorización de Antonio 2026-12-30 para usar el SDK de WCH).

## Dependencias (en `tools/`, fuera de git)

```sh
# Toolchain xPack riscv-none-elf-gcc 15.2.0-1 (verificar .sha antes)
mkdir -p tools/riscv-gcc
tar -xzf tools/xpack-riscv.tar.gz -C tools/riscv-gcc --strip-components=1
# SDK oficial
git clone --depth 1 https://github.com/openwch/ch32v20x tools/ch32v20x-sdk
```

## Build

```sh
make -C firmware/ch32v203-node/ch32 clean all
# -> build/tacmag_slave.elf/.bin/.hex/.map
```

Resultado 2026-12-30: text 9.944 B, data 12 B, bss 4.280 B;
`.bin` 9.956 B de 64 KB de flash; RAM estática ~4,3 KB de 20 KB
(+ pila de 2 KB del linker script). Cero warnings.

Notas de toolchain: el gcc genérico de xPack no conoce el atributo
`WCH-Interrupt-fast` ni la extensión XW de WCH; se usa
`interrupt("machine")` y `-march=rv32imac_zicsr_zifencei`. Funciona
sobre el papel (guardado/restaurado por software + `mret`), pero
con el toolchain de MounRiver se recuperaría la vía rápida con
pila hardware. Reloj: 96 MHz HSE (defecto del `system_ch32v20x.c`
del SDK); la WeAct lleva cristal de 8 MHz — confirmar en placa.

## HAL (hal_ch32v203.c)

- SysTick 1 ms; ISR solo encolan RX, el nodo corre en el bucle.
- 4 enlaces single-wire half-duplex open-drain 19200 8N1 sobre el
  pin TX (PA9/PA2/PB10/PB0; UART4 remapeo parcial), pull-up externo
  4,7 kΩ, escuchar antes de hablar, eco propio suprimido.
- LED WS2812B PA8 bit-bang ~30 µs con IRQ off, solo al cambiar.
- TouchKey PA1 (ADC canal 1) con línea base adaptativa y debounce.
- Raíl ADC PA4 (diagnóstico), id desde UID 0x1FFFF7E8.

## Validar en placa (WeAct + WCH-LinkE)

1. Arranque y grabación con WCH-LinkE; reloj real (HSE 8 MHz).
2. Enlaces con osciloscopio: niveles open-drain, eco, colisiones,
   remapeo UART4 a PB0, recepción simultánea en 4 lados.
3. TouchKey tras difusor 1-3 mm: signo/magnitud de desviación,
   umbral, falsos toques con LED encendido y al agarrar la pieza.
4. Tiempos WS2812B con osciloscopio; si fallan, TIM1+DMA.
5. Realimentación por datos a píxel sin energía (debe seguir
   apagado), consumo en reposo/animando, conexión en caliente.
6. Watchdog y sueño entre IRQ (pendientes, TODO en main).
