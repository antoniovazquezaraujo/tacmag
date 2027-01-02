# API Lua `tacmag` del maestro

La aplicación corre en Lua en el maestro (RP2354), en sandbox, y
mantiene el estado global. Los esclavos no ejecutan Lua. Esta es la
API que implementa `tacmag_lua.c` sobre la lógica portable de
`tacmag_master.c`; el runtime JS del simulador
(`simulator/coordinator.js`) imita la misma superficie.

## Eventos

```lua
tacmag.on_touch(function(pixel) end)        -- al pulsar; pixel = {id,x,y,type}
tacmag.on_release(function(pixel, ms) end)  -- al soltar; ms = duración
tacmag.on_long_touch(function(pixel, ms) end) -- 600 ms sin soltar, una vez
tacmag.on_shape(function(shape) end)        -- {width,height,count,is_rectangle}
tacmag.on_capability(function(cap, present) end) -- "sound"|"radio"|"battery"
tacmag.every(ms, function() end)
tacmag.after(ms, function() end)
```

El dedo tiene ciclo completo: `on_touch` al pulsar, `on_release`
al soltar con la duración en ms (la que mide el esclavo, o la que
ha visto el maestro si el esclavo no la manda) y `on_long_touch`
cuando lleva 600 ms pulsado sin soltar — dispara en el tick del
maestro, con el dedo aún puesto, una sola vez por pulsación, y
solo cuando el propio esclavo confirma haber alcanzado los
600 ms (repite el pulsado cada 200 ms con la duración ya pulsada;
la frescura sola no basta, porque retirar a los 401 ms dejaba un
refresco de 400 ms aún fresco a los 600 ms). Retirar el píxel
pulsado corta la repetición y no dispara un toque largo fantasma.
Deslizar el dedo es la secuencia natural: pulsar en un píxel,
pulsar en el siguiente sin haber soltado el anterior, soltar el
anterior; `dibujo.lua` pinta así con pincel y borra con toque
largo. El runtime JS del simulador imita los tres eventos.

Temporizadores: máximo 16, `every` con periodo ≥10 ms, plazos
hasta 7 días; `after(0)` dispara en el siguiente tick. Un
`every` atrasado (salto de reloj, handler largo) dispara una
sola vez, sin ráfaga de recuperación.

## Forma y píxeles

```lua
tacmag.shape()                  --> {width,height,count,is_rectangle}
tacmag.pixels()                 --> lista de píxeles con celda
tacmag.pixel_at(x, y)           --> pixel o nil
tacmag.region_index(pixel, x, y, w, h) --> índice base 0 o nil
```

Solo cuentan los píxeles de pantalla: batería, sonido y radio son
capacidades y no ocupan celda ni desplazan coordenadas
(`docs/actual/modulos.md`). Las coordenadas son relativas a la esquina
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
ordena luces píxel a píxel (como el runtime JS). El texto mide
`len*4-1` columnas × 5 filas y se centra sobre la caja envolvente
de la forma: vertical siempre (`origen_y = floor((alto-5)/2)`) y
horizontal si cabe en el ancho (`origen_x =
floor((ancho-(len*4-1))/2)`, con `offset` ignorado, sin scroll).
Si no cabe, `offset` lo desplaza en ciclo de `(len+3)*4` columnas
(3 caracteres de espacio tras el texto), centrado vertical igual.
En formas irregulares las celdas ausentes simplemente no se
encienden. Regla completa y tests en `docs/historia/validacion-texto.md`;
probado en host con `firmware/host-lua`.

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
y la aplicación decide si avisa con luz. Además, cada capacidad
solo se ve (nivel, disponibilidad y evento `on_capability`) si
la aplicación la declara en su manifiesto
(`capabilities=battery,sound,radio`).

## Utilidades y sandbox

```lua
tacmag.now_ms()   -- monótono módulo 2^32: comparar diferencias
tacmag.log(mensaje)
```

Sandbox implementado y probado en host
(`docs/historia/validacion-maestro.md`): solo librerías base, `table`,
`string` y `math`; sin `os`, `io`, `debug`, `package`,
`coroutine`, `load`/`loadfile`/`dofile` (solo texto fuente,
nunca bytecode) ni `collectgarbage`; `print`/`warn` van al log
con tope. Límites por defecto: 192 KB de memoria Lua, 20 000
instrucciones por evento (200 000 al cargar), 16 temporizadores,
órdenes de luz con ráfaga 512 y 2000/s, log de 240 caracteres y
8 por evento. Un handler que agota su presupuesto 3 veces
seguidas se desactiva; el maestro y el resto de la app siguen.
Quien necesite más cálculo por evento debe trocearlo entre
temporizadores.

Las aplicaciones se instalan por USB como paquete con manifiesto
y SHA-256 (`tacmag_app_package.h`); el hash da integridad, no
autenticidad — la firma queda para cuando haya catálogo público.

## Ejemplos

Los tres ejemplos de `simulator/lua/` (tres-en-raya, intellilamp y
letras) corren contra esta API en el arnés host
`firmware/host-lua`.

## Fotogramas RGB (firmware 0.2, experimental)

`tacmag.frame(coloresPorId[, brillo]) -> aceptado[, explicación]` construye
una imagen completa para todos los píxeles alcanzables. Las claves son los
IDs de `tacmag.pixels()`, no coordenadas ni índices de pantalla; los
valores son colores RGB `#rrggbb`. Un ID omitido queda negro. No hay
límite de paleta para la API; el transporte elige paleta compacta o RGB
directo por fragmentos. Respeta los límites normales de energía.

```lua
local phase = 0
tacmag.every(50, function()
  local colors = {}
  for _, p in ipairs(tacmag.pixels()) do
    if (p.x + phase) % 4 == 0 then colors[p.id] = "#4ade80" end
  end
  if tacmag.frame(colors) then phase = phase + 1 end
end)
```

`true` significa aceptado para preparar y presentar, no confirmación de
recepción de cada píxel físico. Si devuelve `false`, reintenta ese mismo
cuadro y **no** avances la animación. La asignación inicial y los cambios
de malla requieren tiempo; no bloquees Lua. Una orden individual de luz,
`clear` o `text` cancela la preparación pendiente. Para animación, usa
solo `frame` y calcula todos los colores juntos. Una trama perdida
conserva el color anterior en ese nodo; el siguiente cuadro completo
recupera la imagen. El maestro refresca también el último cuadro fijo
mientras sigan presentes los mismos IDs. Ante cambio de forma, vuelve a
calcular el cuadro en `on_shape` o en el siguiente tick.

Requiere maestro y esclavos actualizados a 0.2. Se rechazan nodos antiguos
si su versión ya fue anunciada; la ausencia de anuncio no es prueba de
compatibilidad. Las primitivas anteriores siguen disponibles.
Ver [fotogramas](../../docs/actual/fotogramas.md) para el protocolo.
