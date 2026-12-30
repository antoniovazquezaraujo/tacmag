# API Lua `tacmag` del maestro

La aplicación corre en Lua en el maestro (RP2354), en sandbox, y
mantiene el estado global. Los esclavos no ejecutan Lua. Esta es la
API que implementa `tacmag_lua.c` sobre la lógica portable de
`tacmag_master.c`; el runtime JS del simulador
(`simulator/coordinator.js`) imita la misma superficie.

## Eventos

```lua
tacmag.on_touch(function(pixel) end)        -- pixel = {id,x,y,type}
tacmag.on_shape(function(shape) end)        -- {width,height,count,is_rectangle}
tacmag.on_capability(function(cap, present) end) -- "sound"|"radio"|"battery"
tacmag.every(ms, function() end)
tacmag.after(ms, function() end)
```

`on_touch` avisa al pulsar. Avisar también al soltar (con duración)
queda por decidir; el protocolo ya transporta ambas cosas.

## Forma y píxeles

```lua
tacmag.shape()                  --> {width,height,count,is_rectangle}
tacmag.pixels()                 --> lista de píxeles con celda
tacmag.pixel_at(x, y)           --> pixel o nil
tacmag.region_index(pixel, x, y, w, h) --> índice base 0 o nil
```

Solo cuentan los píxeles de pantalla: batería, sonido y radio son
capacidades y no ocupan celda ni desplazan coordenadas
(`docs/modulos.md`). Las coordenadas son relativas a la esquina
superior izquierda de la forma actual.

## Luz

```lua
tacmag.light(pixel, "#rrggbb", brillo)   -- brillo 0..1, defecto 1
tacmag.blink(pixel, "#rrggbb", periodo_ms, fase_ms)
tacmag.breathe(pixel, "#rrggbb", periodo_ms)
tacmag.pattern(pixel, "off"|"warm"|"breathe"|"sos"|"traffic")
tacmag.off(pixel)
tacmag.all("#rrggbb", brillo)
tacmag.clear()
```

El maestro recorta el brillo al límite global vigente según la
energía disponible, además del límite local de cada esclavo. Las
animaciones se ejecutan localmente en cada píxel: el maestro envía
órdenes, no fotogramas.

`tacmag.text(texto, offset, color[, brillo])` está en el binding C
con la fuente 3×5 del simulador: el maestro calcula el texto y
ordena luces píxel a píxel (como el runtime JS), centrado
verticalmente y con 3 columnas de espacio tras el texto al
desplazar. Probado en host con `firmware/host-lua`.

## Energía y capacidades

```lua
tacmag.power.level()       --> 0..1 o nil si no se sabe
tacmag.power.charging()    --> true si el maestro va por USB
tacmag.sound.available()   --> true/false
tacmag.sound.note(hz, ms, volumen) --> false por ahora (sin mensaje en v0)
tacmag.sound.tone(nombre)  --> false por ahora
tacmag.sound.stop()        --> false por ahora
tacmag.radio.available()   --> true/false
tacmag.radio.send(mensaje) --> false por ahora (sin mensaje en v0)
```

Pedir sonido/radio sin módulo no es error fatal: devuelve `false`
y la aplicación decide si avisa con luz.

## Utilidades y sandbox

```lua
tacmag.now_ms()
tacmag.log(mensaje)
```

Sandbox: solo librerías base, `table`, `string` y `math`. Sin
`os`, `io`, `debug`, `package` ni `coroutine` hasta que el
manifiesto de la aplicación dé permisos. Faltan por implementar el
límite de memoria e instrucciones por evento y la instalación de
aplicaciones por USB con manifiesto firmado.

## Ejemplos

Los tres ejemplos de `simulator/lua/` (tres-en-raya, intellilamp y
letras) corren contra esta API en el arnés host
`firmware/host-lua`.
