> **Documento vigente de detalle** (2026-12-31). La especificación normativa y corta es [especificacion.md](especificacion.md); si hay conflicto, manda la especificación y el registro en [../decisiones.md](../decisiones.md).

# Arquitectura v1: maestro Lua y esclavos fijos

Decisión de trabajo tras revisar el proyecto:

- El **maestro/coordinador ejecuta la aplicación** y mantiene el estado
  global.
- La aplicación se escribe en **Lua** —normalmente generada por un LLM desde
  lenguaje natural— y accede a la API `tacmag`.
- Los **esclavos llevan un firmware fijo común**: tacto, LED, vecinos,
  rutas, energía y animaciones primitivas. No ejecutan Lua ni la lógica del
  juego.
- El modo local/distribuido queda para efectos y lienzo, no como modelo
  principal para aplicaciones con estado global.
- **Energía y radio son módulos externos** (decisión de Antonio): la
  batería es un módulo solo-batería, con USB-C de carga y botón táctil
  de pulsación larga para encender/apagar, y pueden ponerse varias; el
  maestro tiene USB y funciona por corriente/USB, y para uso portátil
  debe haber una o varias baterías en el circuito; la radio
  Bluetooth/Wi-Fi es un módulo externo opcional, no incluida de
  fábrica. Sin USB ni batería encendida, el fragmento queda apagado.
  Ver `docs/actual/modulos.md`.

## Capas de arriba abajo

```text
Usuario: «quiero un tres en raya»
        │
LLM genera aplicación Lua usando la API tacmag
        │
Validador + simulador prueban la aplicación
        │
Maestro: intérprete Lua en sandbox + estado global
        │  eventos de toque/forma ↑   órdenes de luz ↓
Firmware fijo de cada píxel: tacto, LED, vecinos, rutas, energía
        │
Hardware: LED, electrodo capacitivo, imanes, contactos laterales
        + módulos externos: batería (USB-C, botón táctil), sonido, radio
```

## API Lua propuesta

```lua
tacmag.on_touch(function(pixel) end)             -- al pulsar
tacmag.on_release(function(pixel, ms) end)       -- al soltar, con duración
tacmag.on_long_touch(function(pixel, ms) end)    -- 600 ms sin soltar, una vez
tacmag.on_shape(function(shape) end)
tacmag.on_neighbor(function(event) end)
tacmag.every(ms, function() end)
tacmag.after(ms, function() end)

tacmag.shape()          -- width, height, count, is_rectangle
tacmag.pixels()         -- lista de píxeles con id, x, y, type
tacmag.pixel_at(x, y)
tacmag.region_index(pixel, x, y, width, height)

tacmag.light(pixel, color, brightness)
tacmag.blink(pixel, color, period_ms, phase_ms)
tacmag.breathe(pixel, color, period_ms)
tacmag.pattern(pixel, name)       -- sos, traffic, wave...
tacmag.off(pixel)
tacmag.all(color)
tacmag.clear()

tacmag.now_ms()
tacmag.random(min, max)
tacmag.log(message)
```

La aplicación mantiene sus variables globales en Lua: tablero, marcador,
turno, nivel, texto o temporizadores. Cada píxel mantiene solo su estado
físico local: color/animación actual, último toque, vecinos y energía.

## Protocolo maestro ↔ esclavo

Mensajes pequeños, versionados y con CRC en el enlace físico:

- Esclavo → maestro: `hola`, `toque`, `vecino-conectado`,
  `vecino-desconectado`, `latido`, `energia`, `error`.
- Maestro → esclavo: `luz`, `parpadeo`, `respiracion`, `patron`, `apagar`,
  `sincronizar-reloj`, `limite-brillo`, `actualizar-firmware`.
- Reenvío entre vecinos con origen, destino, secuencia y TTL; deduplicación
  por origen+secuencia.

El maestro no envía fotogramas continuamente: envía cambios y órdenes de
animación que el esclavo ejecuta localmente.

## Firmware fijo del esclavo

Debe caber en un microcontrolador barato y hacer solo esto bien:

1. Arrancar sin aplicación y anunciar identidad/tipo.
2. Detectar vecinos por los cuatro lados y reenviar mensajes.
3. Detectar toque capacitivo con antirrebote y calibración.
4. Controlar LED RGB por PWM con límite de corriente/brillo.
5. Ejecutar animaciones primitivas temporizadas.
6. Informar energía, errores y desconexiones.
7. Apagarse de forma segura sin alimentación o sin coordinador válido.
8. Aceptar actualización de firmware firmada cuando exista.

El maestro usa el mismo firmware de nodo más intérprete Lua,
catálogo/instalación de aplicaciones por USB y gestión de energía y
capacidades. No lleva batería ni radio: la pasarela al móvil/internet
es el módulo radio opcional, que se anuncia como capacidad; sin él,
las aplicaciones locales funcionan igual y se instalan por USB.

## Sin elegir todavía el microcontrolador

Se puede avanzar sin cerrar el chip exacto si se fijan requisitos mínimos:

- Esclavo: varios GPIO/PWM, UART o serie por software en cuatro lados,
  entrada capacitiva o ADC, temporizadores, flash/RAM suficientes para
  protocolo y animaciones, consumo bajo.
- Maestro: lo anterior más USB-C, más RAM/flash para Lua y
  almacenamiento de aplicaciones. Sin radio ni batería integradas.
- Módulo radio (opcional): chip Wi-Fi/Bluetooth con antena, pasarela
  al móvil/otro sistema e instalación inalámbrica.
- Módulo batería: celda, protección, carga USB-C, indicador y botón
  táctil de pulsación larga; varias en paralelo sin pelearse.
- Ambos deben caber en una pieza inicial de aproximadamente 25 × 25 mm junto a
  LED, electrodo, imanes y contactos.

La elección concreta se hará comparando coste, tamaño, consumo, facilidad de
programación y disponibilidad. Como maestro y esclavos ya no necesitan
radio, se reabre un chip barato sin radio para los píxeles (RP2040,
STM32, AVR, CH32… con memoria suficiente en el maestro); las familias
ESP32 quedan para el módulo radio y como comodidad de prototipo.

## Siguiente paso de implementación

1. Implementar en el simulador un **runtime coordinado** que imite esta API:
   una aplicación global en el maestro, eventos táctiles desde píxeles y
   órdenes de luz/animación hacia ellos.
2. Migrar Tres en raya y Letras a ese modelo como prueba de estado global.
3. Mantener Onda e IntelliLamp como ejemplos locales/primitivos.
4. Escribir aplicaciones Lua de ejemplo equivalentes y un validador de API.
5. Después, elegir microcontroladores y preparar prototipo físico de tres a
   cinco piezas.
