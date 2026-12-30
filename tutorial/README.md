# Tutorial visual de TacMag

Abre [`index.html`](index.html) en el navegador: sin servidor y sin
red. Seis lecciones paso a paso en español —tocar y encender,
colores/parpadeo/respiración, forma de la malla, temporizadores,
texto y un mini-juego (tres en raya)— y un **modo libre** donde
eliges el tamaño de la malla (ancho × alto, con piezas que se
pueden añadir y quitar) y partes de una plantilla comentada, de un
programa en blanco o de un ejemplo de dibujo.

El código es **Lua de verdad, sin gemelo en otro lenguaje**: la
página lleva incrustado [Fengari](https://fengari.io) 0.1.4
(intérprete Lua 5.3 en JavaScript, licencia MIT; el aviso completo
va en un comentario al principio del script en `index.html`), así
que el programa que editas y ejecutas sobre la malla tocable es el
mismo que correría en el maestro real (Lua 5.4; para la API
`tacmag` el código es idéntico). La API expuesta es la del maestro:
`on_touch`, `on_release`, `on_long_touch`, `on_shape`, `light`,
`blink`, `breathe`, `pattern`, `off`, `all`, `clear`, `shape()`,
`pixels()`, `pixel_at(x, y)`, `region_index`, `every`, `after`,
`text`, `now_ms()` y `log`. Como en el sandbox del maestro, no hay
`os` ni `io`: solo base, tabla, string, math y utf8.

El dedo tiene ciclo completo también aquí: pulsar, deslizar sin
soltar, soltar (con duración en ms) y toque largo a los 600 ms.

La guía escrita completa está en
[`docs/actual/tutorial-api.md`](../docs/actual/tutorial-api.md) y los ejemplos Lua
reales en [`simulator/lua/`](../simulator/lua/).
