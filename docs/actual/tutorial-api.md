> **Documento vigente de detalle** (2026-12-31). La especificación normativa y corta es [especificacion.md](especificacion.md); si hay conflicto, manda la especificación y el registro en [../decisiones.md](../decisiones.md).

# Tutorial: programar TacMag en Lua

Guía paso a paso para escribir tu primera aplicación TacMag. No hace
falta saber mucho Lua: con variables, funciones, tablas y `if` basta.
La referencia completa de la API está en
[`firmware/rp2354-master/lua-api.md`](../../firmware/rp2354-master/lua-api.md);
esto es el camino guiado.

## 0. La idea en un minuto

TacMag tiene dos tipos de pieza:

- **Maestro**: un píxel con USB que ejecuta tu aplicación en **Lua**
  y mantiene el estado global (turnos, puntuación, texto, forma de la
  malla). Es el cerebro.
- **Esclavos**: píxeles con firmware fijo y común. No ejecutan Lua:
  detectan el toque, encienden su LED y reenvían mensajes a sus
  vecinos. Son las manos y los ojos.

Tu programa vive solo en el maestro. El patrón siempre es el mismo:

1. Registras **qué hacer cuando pase algo** (un toque, un cambio de
   forma, un temporizador).
2. En esos momentos lees el estado, lo actualizas y **ordenas luces**
   a los píxeles que quieras.

No hay bucle principal que escribir ni fotogramas que dibujar: el
maestro te llama a ti. Las animaciones (parpadeo, respiración) las
ejecuta cada píxel localmente; tú solo envías la orden una vez.

Los módulos de **batería, sonido y radio** no ocupan celda de
pantalla: son capacidades que tu app puede consultar si están
presentes (sección 7).

> Sin energía no hay magia: un fragmento sin USB ni batería encendida
> permanece apagado y no responde a toques. Un píxel solo ya sirve
> como lamparita si es el maestro.

## 1. Primera app: encender al tocar

```lua
-- Interruptor: tocar un píxel lo enciende o lo apaga.
local encendido = {}   -- estado por id de píxel

tacmag.on_touch(function(pixel)
  if encendido[pixel.id] then
    encendido[pixel.id] = false
    tacmag.off(pixel)
  else
    encendido[pixel.id] = true
    tacmag.light(pixel, "#ffb347")   -- ámbar cálido
  end
end)
```

Qué pasa aquí:

- `tacmag.on_touch(fn)` registra tu función. El maestro la llama cada
  vez que alguien pulsa un píxel. El dedo tiene ciclo completo:
  `tacmag.on_release(fn)` avisa al soltar, con la duración en ms como
  segundo argumento, y `tacmag.on_long_touch(fn)` dispara cuando el
  dedo lleva 600 ms sin soltar (sin esperar a que suelte), una sola
  vez por pulsación. Deslizar es pulsar el píxel siguiente sin haber
  soltado el anterior: así pinta `dibujo.lua` y borra con toque largo.
- `pixel` es una tabla `{id, x, y, type}`: identidad única de la
  pieza y su celda actual en la malla. El `id` es de la pieza física:
  si la mueves de sitio, sigue siendo ella pero cambia su `x,y`.
- `tacmag.light(pixel, "#rrggbb")` enciende ese píxel con ese color.
  Hay un tercer argumento opcional de brillo, de 0 a 1.
- `tacmag.off(pixel)` lo apaga.
- El estado (`encendido`) vive en tu programa, en el maestro. Los
  esclavos no saben nada de interruptores: solo obedecen órdenes.

Esto ya es una aplicación completa. Guárdala, por ejemplo, como
`interruptor.lua`.

## 2. Luces: colores, parpadeo, respiración y patrones

```lua
-- Al tocar: cada píxel recorre una paleta; el maestro respira.
local paleta = {"#ef4444", "#f59e0b", "#22c55e", "#06b6d4", "#a78bfa"}
local paso = {}

tacmag.on_touch(function(pixel)
  paso[pixel.id] = ((paso[pixel.id] or 0) % #paleta) + 1
  tacmag.light(pixel, paleta[paso[pixel.id]], 0.8)
end)

-- Animaciones que ejecuta cada píxel por su cuenta:
local primero = tacmag.pixels()[1]
if primero then
  tacmag.breathe(primero, "#06b6d4", 2400)  -- respira cada 2,4 s
end
```

El repertorio completo de luz:

```text
tacmag.light(pixel, "#rrggbb"[, brillo])     color fijo, brillo 0..1
tacmag.blink(pixel, "#rrggbb", periodo_ms[, fase_ms])
tacmag.breathe(pixel, "#rrggbb", periodo_ms)
tacmag.pattern(pixel, "off"|"warm"|"breathe"|"sos"|"traffic")
tacmag.off(pixel)
tacmag.all("#rrggbb"[, brillo])              todos los píxeles
tacmag.clear()                               apaga todo
```

Consejos:

- **Ordena cambios, no fotogramas.** Para parpadear usa `blink`, no
  un temporizador encendiendo y apagando: la orden viaja una vez y el
  píxel anima solo, ahorrando radio de enlace y batería.
- El brillo que pides se recorta al límite global según la energía
  disponible. Pedir blanco a tope en un panel grande con una batería
  no quema nada: simplemente brillará menos.
- `pattern` trae animaciones hechas: `warm` (luz cálida fija),
  `breathe`, `sos` en Morse y `traffic` (semáforo). Son las del
  ejemplo IntelliLamp de un solo píxel.

## 3. La forma de la malla

La gracia de TacMag es que la forma cambia: añades y quitas piezas
con la app en marcha. Tu programa puede preguntar la forma y
reaccionar cuando cambie.

```lua
-- Pinta un tablero de ajedrez según la forma actual y repinta
-- cada vez que alguien añada o quite una pieza.
local function render()
  for _, pixel in ipairs(tacmag.pixels()) do
    if (pixel.x + pixel.y) % 2 == 0 then
      tacmag.light(pixel, "#e2e8f0", 0.5)
    else
      tacmag.light(pixel, "#1e293b", 0.5)
    end
  end
end

tacmag.on_shape(function(shape)
  tacmag.log("forma: " .. shape.width .. "x" .. shape.height ..
             " (" .. shape.count .. " píxeles)")
  render()
end)

render()
```

Piezas de esta sección:

- `tacmag.pixels()` devuelve la lista de píxeles de pantalla, cada
  uno con `id, x, y, type`. Las coordenadas son relativas a la
  esquina superior izquierda de la forma actual.
- `tacmag.shape()` devuelve `{width, height, count, is_rectangle}`.
- `tacmag.pixel_at(x, y)` devuelve el píxel de esa celda o `nil` si
  ahí no hay pieza (formas irregulares: puede haber huecos).
- `tacmag.on_shape(fn)` avisa cuando la forma cambia. El patrón
  habitual es: **estado en variables + función `render()` que pinta
  desde el estado + `on_shape(render)`**. Así, quitar una pieza deja
  un hueco y volver a ponerla repinta sola.
- `tacmag.region_index(pixel, x, y, w, h)` convierte un píxel en
  índice dentro de una región rectangular (base 0) o `nil` si cae
  fuera. Es lo que usa el tres en raya para mapear píxeles a casillas
  sin depender de qué pieza física sea cada una.

Cada app decide qué hacer si la forma deja de valer: un tres en raya
sin 3×3 debería pausar o reiniciar; un lienzo de dibujo puede seguir
por fragmentos. La plataforma avisa; la política es tuya.

## 4. Temporizadores

```lua
-- Cuenta atrás de 10 s al tocar cualquier píxel.
local restante = 0

tacmag.on_touch(function()
  restante = 10
  tacmag.all("#22c55e")
end)

tacmag.every(1000, function()
  if restante > 0 then
    restante = restante - 1
    if restante == 0 then
      tacmag.clear()
      tacmag.after(300, function() tacmag.all("#ef4444", 0.4) end)
    end
  end
end)
```

- `tacmag.every(ms, fn)`: llama a `fn` cada `ms` milisegundos
  (periodo mínimo 10 ms). Si un tick se atrasa, dispara una sola vez,
  sin ráfaga de recuperación.
- `tacmag.after(ms, fn)`: una sola llamada dentro de `ms`.
- Máximo 16 temporizadores vivos. No hay `sleep`: si necesitas
  esperar, programa un `after` y sigue; bloquear el handler bloquea
  la app.
- `tacmag.now_ms()` da un reloj monótono (módulo 2^32): compara
  diferencias, no valores absolutos.

## 5. Texto

```lua
-- Letras desplazándose; si el texto cabe, se centra y no se mueve.
local texto = "HOLA TACMAG"
local offset = 0

local function render()
  tacmag.text(texto, offset, "#4ade80")
end

tacmag.every(220, function()
  offset = offset + 1
  render()
end)

tacmag.on_shape(render)
render()
```

`tacmag.text(texto, offset, color[, brillo])` usa una fuente 3×5:
cada letra ocupa 4 columnas (3 de dibujo + 1 de separación) y 5
filas. El maestro centra el texto sobre la caja envolvente de la
forma: vertical siempre, y horizontal si cabe (entonces `offset` se
ignora). Si no cabe, `offset` lo desplaza en ciclo. En formas
irregulares, las celdas que faltan simplemente no se encienden: la
letra tendrá un hueco donde falte la pieza.

## 6. Ejemplo completo: tres en raya

Este es el ejemplo real del repo
([`simulator/lua/tres-en-raya.lua`](../../simulator/lua/tres-en-raya.lua)),
que corre tal cual en el arnés host. Fíjate en la estructura: estado
global en el maestro, `render()` que pinta desde el estado, y
eventos que solo mutan el estado y repintan.

```lua
-- Tres en raya: el maestro mantiene el estado global.
local board = {0,0,0, 0,0,0, 0,0,0}   -- 0 vacío, "X" u "O"
local turn = "X"
local winner = nil

local lines = {
  {1,2,3}, {4,5,6}, {7,8,9},   -- filas
  {1,4,7}, {2,5,8}, {3,6,9},   -- columnas
  {1,5,9}, {3,5,7}             -- diagonales
}

local function check_winner()
  for _, line in ipairs(lines) do
    local a = board[line[1]]
    if a ~= 0 and a == board[line[2]] and a == board[line[3]] then
      return a
    end
  end
  for i = 1, 9 do
    if board[i] == 0 then return nil end
  end
  return "draw"
end

local function render()
  for _, pixel in ipairs(tacmag.pixels()) do
    -- ¿En qué casilla del 3x3 cae este píxel?
    local cell = tacmag.region_index(pixel, 0, 0, 3, 3)
    if cell == nil then
      tacmag.off(pixel)                       -- fuera del tablero
    elseif board[cell + 1] == "X" then
      tacmag.light(pixel, "#22d3ee")          -- X cian
    elseif board[cell + 1] == "O" then
      tacmag.light(pixel, "#f472b6")          -- O rosa
    else
      tacmag.light(pixel, "#334155", 0.25)    -- vacía, tenue
    end
  end
end

tacmag.on_touch(function(pixel)
  if winner ~= nil then
    -- Partida terminada: tocar cualquier píxel reinicia.
    board = {0,0,0, 0,0,0, 0,0,0}
    turn = "X"
    winner = nil
    render()
    return
  end

  local cell = tacmag.region_index(pixel, 0, 0, 3, 3)
  if cell == nil or board[cell + 1] ~= 0 then return end  -- ocupada

  board[cell + 1] = turn
  winner = check_winner()
  if winner == nil then
    turn = (turn == "X") and "O" or "X"
  end
  render()
end)

tacmag.on_shape(render)   -- si mueven piezas, repintar
render()
```

Detalles que merece la pena copiar en tus apps:

- **La casilla no es la pieza.** El estado se guarda por casilla
  (posición), no por `id`: si cambias dos píxeles de sitio, la
  partida sigue donde estaba.
- **Tocar una casilla ocupada no consume turno**: se comprueba antes
  de mutar el estado.
- **Reiniciar es tocar**: sin botones ni menús, el propio tablero es
  la interfaz.

## 7. Capacidades: batería, sonido y radio

Los módulos externos se anuncian como capacidades. Tu app debe
declararlas en su manifiesto (`capabilities=battery,sound,radio`)
para poder verlas; si no las declaras, es como si no existieran.

```lua
-- Avisar en ámbar si la batería baja del 20 %; sonar si hay módulo.
local function revisar()
  local nivel = tacmag.power.level()      -- 0..1, o nil si no se sabe
  if nivel ~= nil and nivel < 0.2 and not tacmag.power.charging() then
    tacmag.all("#f59e0b", 0.5)
  end
  if tacmag.sound.available() then
    tacmag.sound.note(440, 200, 0.5)      -- false si aún no hay mensaje
  end
end

tacmag.on_capability(function(cap, present)
  tacmag.log(cap .. (present and " conectado" or " retirado"))
  revisar()
end)

tacmag.every(30000, revisar)
revisar()
```

- `tacmag.power.level()` → 0..1 o `nil`; `tacmag.power.charging()`
  → true si el maestro va por USB.
- `tacmag.sound.available()` / `tacmag.radio.available()` → si el
  módulo está presente (y declarado).
- `tacmag.on_capability(fn)` avisa al conectar o retirar un módulo.
- Pedir sonido o radio sin módulo **no es un error**: devuelve
  `false` y tu app decide si avisa con luz o sigue sin él. Diseña
  siempre para que la app funcione sin módulos y mejore con ellos.
- Hoy `sound.note/tone/stop` y `radio.send` devuelven `false`: el
  mensaje al módulo aún no está en el protocolo v0. La API ya está
  fijada para que tu app no cambie cuando llegue.

## 8. Probar tu app

### En TacMag Studio (Lua real)

Abre [Studio](../../simulator/studio/README.md) a través de un servidor estático.
Elige o crea una malla, escribe Lua, ejecuta y observa los píxeles. La misma
fuente se empaqueta para la futura instalación vía pasarela. El intérprete
Lua 5.4.7, binding C y lógica portable del firmware corren en WebAssembly,
no en una traducción JS. Para IA externa consulta el [MCP](../../mcp/README.md).

### En el simulador web

Abre [`simulator/index.html`](../../simulator/index.html) en el
navegador: sin instalar nada. Puedes tocar píxeles, añadir y retirar
piezas en marcha y probar las escenas preparadas (tres píxeles,
rejilla 5×5, panel de letras, tres en raya 3×3, un solo píxel). El
runtime JS del simulador imita la misma API `tacmag`, así que la
lógica que pruebes ahí es la que correrá en el maestro.

Tests del simulador (con Node):

```bash
node --test simulator/tests/
```

### En el arnés host (Lua de verdad)

`firmware/host-lua` ejecuta los ejemplos Lua reales sobre el binding
del maestro y esclavos virtuales que hablan el protocolo v0: toque en
un esclavo → tu Lua decide → orden de luz → LED del esclavo. Es la
prueba de punta a punta antes de fabricar.

```bash
make -C firmware/host-lua test
```

Eso corre `test_lua_host` (los ejemplos de `simulator/lua/` de punta
a punta) y `test_lua_sandbox` (límites del sandbox, capacidades,
instalación de paquetes). Lua 5.4 se compila dentro del workspace,
sin tocar tu sistema; ver
[`firmware/host-lua/README.md`](../../firmware/host-lua/README.md).

Para trastear en local basta un compilador de C, make, Node y Python
(en CachyOS/Arch: `sudo pacman -S base-devel nodejs python git`).

## 9. Errores típicos y límites del sandbox

Tu app corre en un sandbox: si se porta mal, se la frena a ella, no
al maestro. Límites por defecto: **192 KB** de memoria Lua,
**20 000 instrucciones por evento** (200 000 al cargar), 16
temporizadores, ráfagas de órdenes de luz limitadas. Un handler que
agota su presupuesto 3 veces seguidas se desactiva y el resto de la
app sigue.

Errores que verás al principio:

- **Usar `os`, `io`, `debug`, `package` o `load`**: no existen en el
  sandbox. Solo librerías base, `table`, `string` y `math`. Nada de
  ficheros ni red desde Lua: eso va por módulos y capacidades.
- **Bucles largos en un handler**: un `while true` o un cálculo
  pesado agota las 20 000 instrucciones y el handler se desactiva.
  Trocea el trabajo entre temporizadores (`every`/`after`).
- **Esperar bloqueando**: no hay `sleep`. Programa un `after`.
- **Guardar estado por `id` cuando querías por posición** (o al
  revés): el `id` sigue a la pieza física; `x,y` es la celda. En
  juegos manda la celda; en un interruptor, la pieza.
- **Olvidar `on_shape(render)`**: sin él, añadir o quitar piezas
  deja la pantalla desactualizada.
- **Pintar fotogramas con temporizador**: para animar usa
  `blink`/`breathe`/`pattern` y deja que cada píxel anime solo.
- **Dar por hecho un módulo**: comprueba `available()` y declara la
  capacidad en el manifiesto, o no la verás aunque esté conectada.
- **`print` para depurar**: va al log con tope; usa `tacmag.log()`
  con mensajes cortos.

## 10. ¿Y ahora qué?

- Lee los tres ejemplos completos en
  [`simulator/lua/`](../../simulator/lua/): `intellilamp.lua` (un
  píxel), `letras.lua` (texto) y `tres-en-raya.lua` (juego con
  estado global).
- La referencia exacta de cada función:
  [`firmware/rp2354-master/lua-api.md`](../../firmware/rp2354-master/lua-api.md).
- Cómo encajan maestro, esclavos y módulos:
  [arquitectura v1](arquitectura-v1.md) y [módulos](modulos.md).
- Idea de app para practicar: un metrónomo (temporizador + luz que
  recorre la fila), un dado (tocar y que parpadee hasta quedarse en
  un número) o un lienzo de dibujo (cada toque cambia el color y el
  estado vive por celda, sobreviviendo a que partas la malla).
