> **Documento vigente de detalle** (2026-12-31). La especificación normativa y corta es [especificacion.md](especificacion.md); si hay conflicto, manda la especificación y el registro en [../decisiones.md](../decisiones.md).

# Aplicaciones de ejemplo

Apps Lua en `simulator/lua/`, escritas solo contra la API real del
binding C (`firmware/rp2354-master/lua-api.md`) y probadas en host
contra esclavos virtuales (`firmware/host-lua`, `make test`, suite
`test_lua_apps`). Las trece originales tienen espejo JS en el simulador web
(`simulator/coordinated-apps.js`, botones en la interfaz) para
probarla tocando sin hardware. El nuevo [TacMag Studio](../../simulator/studio/README.md)
ejecuta los archivos Lua directamente, sin necesidad de copiar la lógica a JS.
Los cuatro últimos ejemplos son exclusivos del motor Lua real.

| App | Panel | Qué hace | Toque |
|---|---|---|---|
| `intellilamp.lua` | 1 píxel | Interruptor/señalizador | Cicla modos |
| `tres-en-raya.lua` | 3×3 | Juego con estado global | Coloca X/O |
| `letras.lua` | Rectángulo 3×5 o mayor (8×5 recomendado) | Texto centrado; si no cabe, desfila una columna cada vez. Usa la API general de fotogramas RGB: prepara y presenta una imagen completa, con scroll de aproximadamente 200 ms por columna probado en Studio. | — |
| `reloj.lua` | 7×5 | HH y MM alternando cada 2 s | Izquierda +1 h, derecha +1 min |
| `temporizador.lua` | 7×6 | Cuenta atrás con barra y alarma | Izquierda +30 s, derecha arranca/pausa |
| `dado.lua` | 3×3 | Tira un dado con animación | Tirar |
| `semaforo.lua` | 1×3 o 3×3 | Verde→ámbar→rojo en ciclo | Botón de peatón: acorta el verde |
| `dibujo.lua` | cualquiera | Lienzo por celdas | Tocar cicla color/pincel, deslizar pinta, toque largo borra |
| `simon.lua` | 2×2+ con los 4 cuadrantes ocupados | Memoria de secuencia por cuadrantes, como el juguete: reposo en negro, destellos de atracción y luz solo mientras se pulsa; no empieza si falta un cuadrante ni reinicia durante el rojo de fallo | Tocar para empezar y repetir la secuencia |
| `mezclador.lua` | 3×3 | Mezclador RGB: panel con el color actual, centro marcado en blanco teñido | Arrastrar centro→izquierda +rojo, →derecha +azul, →arriba +verde, →abajo −luminosidad; contrario disminuye, abajo→centro +luminosidad |
| `metronomo.lua` | 7×5 | Péndulo, BPM y acento cada 4 | Izquierda −5 BPM, derecha +5 |
| `ambiente.lua` | cualquiera | Luz de habitación: fundido muy lento entre colores de una paleta (24 s por transición) con onda espacial suave | Toque corto cambia de paleta (atardecer/océano/bosque/noche), toque largo pausa/reanuda |
| `invaders.lua` | Rectángulo 3×4 o mayor | El Invaders más pequeño: invaders verdes bajan por las 3 filas superiores; explosión expansiva: destello blanco, ondas doradas y naranjas, brasas rojas al derribarlos, puntos/nivel en el registro, fin en rojo si llegan abajo | Extremos izquierdo y derecho y centro de la última fila (disparo); destellan al arrancar. Una tecla válida inicia; toque tras el fin reinicia. |
| `luz-derecha.lua` | 3 en línea | El vecino derecho conmuta su luz | Tocar el vecino izquierdo |
| `forma-viva.lua` | cualquiera | Adapta borde e interior a la forma descubierta | Tocar alterna encendido; añadir/retirar cambia el patrón |
| `contador.lua` | 1 píxel | Cuenta con brillo, hasta diez | Clic suma, doble clic reinicia; gesto experimental Lua |
| `snake.lua` | Rectángulo 3×3 o mayor (7×5 recomendado) | Cabeza verde clara, cuerpo verde y comida naranja; crece y acelera, colisión en rojo, victoria al llenar el tablero | Cuatro teclas azules (destellan al arrancar): dos de abajo a la izquierda = izquierda/derecha; dos inferiores de la columna derecha = arriba/abajo. No son parte del campo. Toque válido inicia, otro después del fin reinicia. |

Una futura variante reactiva de `ambiente` movería el color al
ritmo de la música si el módulo sonido lleva micrófono (propuesta,
ver [modulos.md](modulos.md)): hoy no hay API de micrófono y la app
funciona sin él.

Temporizador, Simon y metrónomo piden pitido con
`tacmag.sound.note(...)`: sin módulo sonido devuelve `false` y la
app sigue solo con luz, como manda la API.

## Huecos de API descubiertos al escribirlas

1. **No hay hora de pared.** `tacmag.now_ms()` es monótono módulo
   2³²; no hay RTC ni fecha. `reloj.lua` arranca a las 12:00, se
   pone a mano tocando y pierde la hora al apagar. Hace falta una
   fuente de hora (RTC en el maestro, radio o USB) y algo como
   `tacmag.time()` para que un reloj sea un reloj.
2. **No hay entropía.** `math.random` existe en el sandbox, pero
   tacmag no da semilla: dado y Simon siembran con `now_ms()` del
   toque que empieza, que varía con el usuario pero no es una
   garantía. Un `tacmag.random()` sembrado por el firmware (UID,
   ruido del ADC/táctil) lo resolvería; el runtime JS del simulador
   ya tiene `tacmag.random(min, max)` y el binding C no, así que
   hoy las apps Lua y JS no pueden compartir ese código tal cual.
3. ~~**El toque no avisa al soltar.**~~ Resuelto: la API expone
   `on_release(pixel, ms)` y `on_long_touch(pixel, ms)` (600 ms sin
   soltar, derivado en el maestro) en el binding C y en el runtime
   JS. `dibujo.lua` ya pinta deslizando con pincel y borra el
   lienzo con toque largo.
4. **Coordenadas JS absolutas.** En Lua los píxeles vienen relativos
   a la forma; en el simulador JS `pixel.x/y` y `pixel_at` son
   absolutos de la rejilla, así que el espejo JS convierte a local
   a mano. Igualar el runtime JS a la API C evitaría esa fricción
   en cada app nueva.

Ninguno bloquea las apps: todas funcionan hoy en simulador y en el
arnés host. Son la lista de lo que la API debería ganar antes de
que el catálogo crezca.
