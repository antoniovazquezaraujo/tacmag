> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Validación: centrado de texto `tacmag.text` (2026-12-30)

Pregunta de Antonio: si el panel es demasiado grande para el texto,
¿cómo lo centra el maestro? Antes el centrado vertical ya existía,
pero en horizontal el texto se anclaba a la izquierda y se
desplazaba siempre, cupiera o no. Ahora la regla es la de abajo,
implementada igual en el binding Lua del maestro
(`firmware/rp2354-master/tacmag_lua.c`, `l_text`) y en su espejo JS
del simulador (`simulator/coordinator.js`, `tacmag.text`).

## Regla exacta

La fuente es 3×5: cada carácter ocupa 3 columnas de glifo + 1 de
separación, y tras el último carácter no hay separación. Un texto de
`len` caracteres mide por tanto **`len*4 - 1` columnas × 5 filas**
(los espacios cuentan como carácter; texto vacío = `HOLA`, como
antes).

El ancla es la **caja envolvente (bounding box) de la forma** que
conoce el maestro (`tacmag_master_shape`: `min_x/min_y/width/height`
sobre los píxeles de pantalla con coordenada), no el centro de masa
ni el rectángulo de píxeles presentes. Cada llamada a `tacmag.text`
recalcula la forma, así que si se añaden o quitan píxeles el
siguiente render recentra (en `letras.lua`, `on_shape` + el
temporizador lo hacen solo).

- **Vertical, siempre** (también en scroll):
  `origen_y = floor((alto - 5) / 2)`.
  - Alto 9 → origen 2 (2 filas apagadas arriba y abajo).
  - Alto par: sobra una fila **abajo** (alto 6 → origen 0; alto 8 →
    origen 1).
  - Alto menor que 5: origen negativo y el glifo se recorta
    (alto 4 → origen −1, se ven las filas 1..4 del glifo).
- **Horizontal, si el texto cabe** (`len*4 - 1 <= ancho`):
  `origen_x = floor((ancho - (len*4 - 1)) / 2)` y **`offset` se
  ignora**: no hay desplazamiento aunque la app siga incrementándolo
  (es lo que hace `letras.lua` cada 220 ms). Si la diferencia es
  impar sobra una columna **a la derecha**. Ajuste exacto
  (`len*4 - 1 == ancho`) → origen 0, tampoco hay scroll.
- **Si no cabe**: scroll como antes,
  `columna = (x_local + offset) mod ((len + 3) * 4)`, es decir el
  texto seguido de 3 caracteres de espacio antes de repetir, pero
  manteniendo el centrado vertical. `offset` negativo equivale a
  `offset + ciclo`.

En una **forma irregular** la caja envolvente manda igual: las
celdas ausentes simplemente no reciben orden (no hay píxel que
encender) y las presentes se encienden o apagan según su posición
dentro de la caja. El texto no se deforma ni se recentra sobre la
parte que falta; un hueco dentro de una letra se ve como un píxel
apagado de esa letra.

## Ejemplos

| Panel | Texto | Resultado |
| --- | --- | --- |
| 11×9 | `HI` (7×5) | origen (2, 2), fijo |
| 7×9 | `H` (3×5) | origen (2, 2), fijo |
| 15×5 | `HOLA` (15×5) | origen (0, 0), fijo (ajuste exacto) |
| 16×6 | `HOLA` | origen (0, 0); columna 15 y fila 5 apagadas |
| 11×9 irregular (58 píxeles, hueco en (3,4)) | `HI` | origen (2, 2) como en el rectángulo; el hueco no se enciende, sus vecinos sí |
| 11×5 | `HOLA` (15 > 11) | scroll, origen_y 0 |
| 7×9 | `HOLA` (15 > 7) | scroll, origen_y 2 |
| 11×4 | `HI` | origen (2, −1): filas 1..4 del glifo |

## Qué se probó

- **Host Lua** (`firmware/host-lua`, `make test`): `test_lua_host`
  pasa de 85 a **219 checks, 0 fallos**. Escenarios nuevos con
  comparación exacta de patrón (celda a celda, no solo conteos):
  panel alto 7×9 completo con `H` centrado en (2,2) e idéntico con
  `offset` 0 y 5; el mismo panel con `HOLA` en scroll, patrones
  exactos con `offset` 0 y 1 y filas 0,1,7,8 apagadas; y forma
  irregular alta de 58 píxeles con caja envolvente 11×9 y un hueco
  dentro de la `H`, patrón exacto de `HI` en (2,2) salvo el hueco.
  El emulador de malla topa en 64 nodos (`TACMAG_SIM_MAX_NODES`),
  por eso el 11×9 completo no cabe en el arnés C: se prueba en JS y
  en C como caja 11×9 irregular. Ojo al tocar los tiempos simulados
  de estos escenarios: con pasos largos la forma que conoce el
  maestro se degrada en malla densa (nodos que expiran sin heartbeat
  a tiempo) y el patrón deja de ser el pedido; por eso son cortos.
- **Simulador** (`simulator/tests/coordinator.test.js`, 9 tests, 4
  nuevos): 11×9 con `HI` exacto e idéntico con `offset` 0, 5 y −3;
  irregular con caja 11×9 y hueco; `HOLA` en scroll en 11×9 con
  filas encendidas solo entre 2 y 6 y equivalencia de `offset`
  negativo; ajuste exacto 15×5, paridad 16×6 y recorte con alto 4.
  `model.test.js` sigue verde sin cambios.

## Alcance y límites

- `simulator/lua/letras.lua` no necesitó cambio de comportamiento:
  solo un comentario. En paneles donde `HOLA` cabe (ancho ≥ 15) ahora
  se queda fijo y centrado; donde no cabe, se desplaza como antes.
- La app distribuida antigua de letras en `simulator/model.js`
  (`letterPixelOn`, cada nodo calcula su parte sin maestro) **no** se
  ha tocado: sigue desplazando siempre. En la interfaz del simulador,
  con maestro presente manda el coordinador (órdenes externas), que
  sí centra; sin maestro se vería el comportamiento antiguo.
- Esto valida la regla en software (binding real compilado en host +
  espejo JS). No prueba legibilidad en hardware, ni el recentrado en
  caliente añadiendo píxeles con la forma cambiando a mitad de
  render, ni textos con caracteres fuera de la fuente 3×5 (se
  muestran como `?`, como antes).
