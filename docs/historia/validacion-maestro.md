> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Validación maestro/Lua — sandbox, paquetes y capacidades

Frente 3 de validación software (2026-12-30): límites del sandbox
Lua en el binding portable, instalación/actualización de apps por
USB simulada, reloj/temporizadores a largo plazo y eventos de
capacidad batería/sonido/radio de principio a fin en el arnés
host. Sin placa: todo lo de tiempos reales del RP2350 queda
señalado como pendiente de medir.

## Resultado

- `firmware/host-lua/tests/test_lua_sandbox.c` (nuevo): **352
  checks, 0 fallos**. Cubre paquete/SHA-256, superficie del
  sandbox, errores, memoria, instrucciones, inundación de
  órdenes/log, temporizadores y reloj, capacidades y permisos,
  almacén/USB/persistencia, rollback de actualización y medidas
  de los ejemplos.
- `test_lua_host.c` (ejemplos reales): los 85 checks originales
  en verde con el sandbox nuevo (IntelliLamp, tres en raya,
  letras 11×5 sin cambios de comportamiento).
- La build Pico 2 **no se recompiló tras estos cambios** en esta
  sesión (bloqueo de la comprobación de seguridad de ejecución al
  final del frente); `pico/CMakeLists.txt` incluye el nuevo
  `tacmag_app_package.c` y `pico/main.c` carga la app de fábrica
  con la API con sandbox, pero eso está **sin compilar** hasta
  correr `./build.sh`. La cifra anterior (~234 KB flash) crecerá
  unos pocos KB con paquete/SHA-256 y el sandbox.

## Límites elegidos y por qué

Medidas de los ejemplos en host (pico de memoria Lua incluyendo
intérprete y librerías; instrucciones por evento, granularidad
del hook 100):

| Ejemplo | Memoria pico | Evento máx |
|---|---|---|
| intellilamp | 18 434 B | <100 instr |
| tres-en-raya 3×3 | 24 419 B | ~300 instr |
| letras 11×5 | 16 981 B | <100 instr |

| Límite | Valor | Motivo |
|---|---|---|
| Memoria Lua | 192 KB | RP2350: 520 KB SRAM, ~25 KB estáticos. 8× el ejemplo mayor y aun así deja >250 KB para pila/USB/buffers. Allocator propio con contabilidad (usado/pico/denegadas); al superar, error de memoria Lua capturable, no cuelgue. |
| Instrucciones/evento | 20 000 | El handler bloquea el bucle que drena los FIFO PIO de enlace (8 bytes a 19200 baudios ≈ 4 ms). ~60× los ejemplos y de sobra para renderizar 128 píxeles; cálculo mayor debe trocearse entre temporizadores. **Tiempo real por instrucción: a medir en placa.** |
| Instrucciones/carga | 200 000 | Construir tablas al arrancar no compite con el enlace. |
| Presupuesto agregado/tick | 40 000 (2 eventos) | 16 temporizadores pesados vencidos a la vez se reparten entre ticks, no bloquean uno solo. |
| Temporizadores | 16, `every` ≥10 ms, plazo ≤7 días | `after(0)` válido (siguiente tick). Comparación con signo: correcto tras el wrap de 32 bits (~49,7 días). |
| Strikes | 3 presupuestos agotados seguidos | Handler/temporizador que se cuelga repetidamente se desactiva; el resto de la app y el maestro siguen. |
| Órdenes de luz | ráfaga 512, 2000/s | Renderizar la malla entera de golpe sí; inundar el enlace en bucle no. `all`/`text` se descartan enteros si no caben, no a medias. |
| Log | 240 caracteres, 8 por evento | `print`/`warn` redirigidos al mismo log con tope. |
| Script | 64 KB texto fuente | Solo texto: el bytecode de Lua no es seguro con código no confiable y se rechaza (`load`/`loadfile`/`dofile`/`string.dump` fuera del sandbox). |

Superficie: base + `table` + `string` + `math`, sin
`os`/`io`/`debug`/`package`/`coroutine`/`require`/
`collectgarbage`; metatabla de `string` protegida. Estadísticas
en `tacmag_lua_app_stats()` (memoria, denegadas, presupuestos,
errores, eventos descartados, órdenes/log descartados,
instrucciones por evento, temporizadores activos) para
diagnóstico en placa vía consola USB.

Casos maliciosos probados: bucle infinito al cargar y en
handler; escape capturando el error de presupuesto con `pcall`
dentro de otro bucle (el hook pasa a saltar en cada instrucción
tras agotar, así el error acaba fuera del `pcall`); recursión
profunda; tabla gigante; `string.rep`/`string.format` enormes;
memoria retenida casi al tope (el evento se descarta contándolo
y vuelve solo al liberarla, con GC previo a descartar);
inundación de órdenes y de log; argumentos hostiles (color
`#-12345`, periodo 70000, `every(0)`, plazos negativos/enormes,
brillo NaN); bytecode; `error({})`/`error()` sin mensaje.

## Paquete, instalación y actualización (USB simulada)

Formato v1 portable en `firmware/rp2354-master/tacmag_app_package.*`
(sin Lua, reutilizable en placa): cabecera de texto con
longitudes y SHA-256 (implementación propia, vectores FIPS
180-4 probados) sobre manifiesto+payload; manifiesto
`id/name/version/api/entry/capabilities` estricto (claves
desconocidas o duplicadas, id no-slug, `entry` distinto de
`main.lua`, capacidad desconocida o `api` no soportada se
rechazan). Payload ≤64 KB, manifiesto ≤1 KB.

El hash da **integridad, no autenticidad**: quien tenga acceso
físico USB puede fabricar un paquete válido. La firma
(p. ej. Ed25519) queda para cuando haya catálogo público; de
momento la barrera es el sandbox + permisos del manifiesto
(batería/sonido/radio solo se ven y se avisan si se declaran).

Almacén simulado en `firmware/host-lua/tacmag_app_store.*`
(memoria o fichero = flash simulada): 8 slots con uno siempre
libre de colchón (catálogo máx. 7), catálogo derivado escaneando
y validando slots (un slot a medio escribir o corrupto es
invisible, no hay índice que romper), app activa en dos
registros meta alternos con generación+hash (si uno se corrompe
manda el otro), downgrade rechazado salvo `force`, y recepción
por trozos estilo CDC (`begin/feed/commit/abort`, tope de
tamaño, exceso/incompleto/corrupto rechazados sin instalar nada).

Actualización con rollback en el arnés
(`tacmag_lua_host_install_and_activate`): foto de la app activa
antes de instalar, instala, carga con permisos del manifiesto y
marca activa; si la carga falla (error o cuelgue por
presupuesto) restaura paquete, marca y ejecución de la anterior.
Probado con actualización rota y con actualización en bucle
infinito: la app anterior sigue respondiendo a toques y el
catálogo vuelve a su versión. Arranque desde almacén
(persistencia tras cerrar/reabrir el fichero) también probado.

Ojo de diseño cazado por los tests: instalar primero y activar
después pierde la versión anterior de la misma app; por eso el
camino de actualización es una sola operación con foto previa.
`activate_installed` queda para elegir otra app del catálogo.

## Temporizadores y reloj

Probado: `after`/`every` básicos, tope de 16, `after` de 1 h y
`every` de 1 min saltando el reloj del arnés, salto largo de un
`every` (un solo disparo, sin ráfaga de recuperación, siguiente
un periodo después del salto — sin deriva acumulada en régimen
normal porque se avanza desde lo programado), wrap de 32 bits
cruzando el cero, cadena `after(0)` que se re-registra (una vez
por tick, nunca dentro del mismo tick), temporizador que agota
presupuesto (strikes + desactivación, el vecino sigue) y
presupuesto agregado por tick.

## Capacidades de principio a fin

El arnés inyecta tramas reales del protocolo (`HELLO` extendido
con rol/capacidades/nivel, `POWER`, `HEARTBEAT`, reenviadas sin
ocupar celda) y la app Lua recibe `on_capability`, lee
`power.level()`/`charging()`, `sound/radio.available()` y
comprueba que `note`/`send` devuelven `false` (aún sin mensaje
en el protocolo v0: no se finge). Batería al 20 % sin USB recorta
el brillo ordenado por Lua a 170/255 y al 90 % vuelve a 255.
Al dejar de anunciar, los módulos expiran a los 6 s con evento
de desaparición y la app vuelve a `nil`/`false`. Sin permiso en
el manifiesto no hay evento ni nivel aunque el módulo esté.

## Bugs corregidos de paso

1. `every(0)` era un `after` encubierto (centinela `period=0`);
   ahora `repeat` es explícito y `every(0)`/`every(9)` son error.
2. Plazos negativos/enormes se convertían a `uint32` sin validar.
3. Temporizadores sin protección ante el wrap de `now_ms` y con
   deriva (se reprogramaban desde `now`); ráfaga de recuperación
   tras un salto largo.
4. Un handler que registraba `after(0)` podía disparar dentro
   del mismo tick y encadenarse sin fin: ahora foto de vencidos.
5. `load`/`loadfile`/`dofile`/`collectgarbage`/`string.dump`
   presentes en el sandbox; `print` sin control a la consola.
6. Error Lua sin mensaje (`error({})`) pasaba `NULL` al log.
7. Destruir la app dejaba el HAL del maestro apuntando a memoria
   liberada; ahora se restaura el HAL original (y `on_power` ya
   se reenvía, antes se perdía al envolver el HAL).
8. Color `#-12345`/`# 12345` aceptado por `strtoul`; periodo de
   `blink` con wrap a `uint16`; brillo NaN convertido a `uint8`;
   ids/coordenadas con casts sin acotar.
9. Eventos construidos fuera de `pcall` podían panicar por OOM
   con la memoria llena: reserva de 4 KB + GC antes de entregar,
   descarte contado si aun así no cabe.
10. Rollback de actualización imposible si se instalaba antes
    de fotografiar la versión anterior (ver arriba).

## Qué queda para placa

- **Recompilar Pico 2** con estos cambios y anotar flash/RAM;
  cargar una app empaquetada real por USB CDC (framing,
  timeouts, desconexión a mitad) y guardarla en flash (sectores,
  desgaste, corte de energía escribiendo un slot: el diseño de
  slots lo tolera, hay que probarlo cortando de verdad).
- **Medir** instrucciones/segundo Lua en el RP2350 y el efecto
  sobre los FIFO PIO; ajustar el presupuesto de 20 000 con datos.
  Medir también pausas de GC con el heap casi lleno y
  fragmentación del allocator tras días de funcionamiento.
- Watchdog y recuperación ante pánico Lua (hoy el handler de
  pánico loguea y Lua aborta: en placa debe reiniciar a la app
  de fábrica o a la última buena, no quedarse muerto).
- Mensajes de protocolo para sonido/radio y fijar roles/`HELLO`
  extendido en `docs/actual/protocolo-v0.md`; firma de paquetes si hay
  catálogo; interfaz para elegir app del catálogo sin PC;
  persistencia de estado de la app (hoy se pierde al actualizar
  o reiniciar); `now_ms` visible a Lua envuelve a los 49,7 días
  (documentado: comparar diferencias).
- Una app que necesita más cálculo por evento que el presupuesto
  debe trocearlo entre temporizadores; si eso se queda corto en
  la práctica, valorar un segundo núcleo para Lua (RP2350 es
  dual-core) antes de subir el presupuesto y arriesgar el enlace.
