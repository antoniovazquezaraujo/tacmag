# Firmware maestro RP2354 / Pico 2

Esqueleto del maestro/coordinador tras la elección de chips del
2026-12-29: esclavo CH32V203C8T6, maestro RP2354A (prototipo con
Pico 2). Ver `docs/actual/microcontroladores.md`.

## Qué hay

- `tacmag_master.h/.c` — lógica portable del coordinador, sin
  dependencias del chip:
  - grafo físico desde `HELLO` (vecino directo) y `NEIGHBOR`
    (aristas reportadas, llegan reenviadas);
  - forma de pantalla por BFS solo entre píxeles: batería, sonido
    y radio son capacidades, no celdas, y no desplazan coordenadas;
  - toques deduplicados hacia la aplicación, con su píxel/celda;
  - órdenes de luz encaminadas por el siguiente salto BFS, o por
    todos los lados si aún no hay ruta;
  - límite global de brillo según USB/baterías conocidas y nivel,
    recortado en cada orden y difundido con `BRIGHTNESS_LIMIT`;
  - expiración de nodos silenciosos y aviso de forma/capacidades.
- `tacmag_lua.h/.c` — binding Lua 5.4 de la API `tacmag`
  (`lua-api.md`) con sandbox completo: librerías recortadas,
  tope de memoria vía allocator, presupuesto de instrucciones
  por evento, límites de temporizadores/órdenes/log y permisos
  por manifiesto. Solo compila con `-DTACMAG_WITH_LUA` y headers
  de Lua; sin eso queda vacío. Ver `docs/historia/validacion-maestro.md`.
- `tacmag_app_package.h/.c` — paquete de app instalable por USB
  (manifiesto + SHA-256, formato v1), portable y sin Lua.
- `board_config.h` — pines propuestos, **sin verificar**.
- `main_rp2354.c` — orden de arranque y bucle principal como
  esqueleto con TODOs; no compila sin Pico SDK.
- `tests/test_master.c` + `Makefile` — tests de escritorio de la
  lógica portable con HAL falso.

## Extensión de protocolo propuesta

Los roles de módulo (batería=3, sonido=4, radio=5) y el `HELLO`
extendido con capacidades/nivel no están aún en
`docs/actual/protocolo-v0.md` ni en el firmware esclavo: el maestro ya los
entiende, pero hay que fijarlos en la especificación y en el
firmware de cada módulo. Igual con los mensajes para ordenar
sonido/radio: la API devuelve `false` hasta que existan.

## Qué NO está hecho / no se ha podido probar

- **No compila para el chip**: falta Pico SDK, PIO de enlaces,
  tacto por software GPIO+ADC (el RP2354 no tiene periférico
  capacitivo), LED local, USB e id único.
- **Lua real en host no se ha ejecutado**: en esta máquina no hay
  intérprete ni headers de Lua, así que el binding está escrito
  contra la API C de Lua 5.4 pero sin compilar ni correr los
  ejemplos `simulator/lua/*.lua`. Con Lua instalado:
  `make test LUA_CFLAGS="-DTACMAG_WITH_LUA ..."` compila el
  binding; falta además un arnés host que conecte maestro virtual
  y emulador de malla (`firmware/host-sim`) para correr los
  ejemplos de punta a punta.
- `tacmag.text` no está en el binding C (sí en el runtime JS):
  `letras.lua` aún no correría en el maestro real.
- Limitación v0: `HELLO`/`HEARTBEAT` TTL 1. Un nodo lejano entra
  en el grafo cuando llega un `NEIGHBOR`/`TOUCH`/`POWER` suyo
  reenviado; si expira por silencio y luego toca, reaparece sin
  celda hasta que una arista lo reconecte. La solución prevista
  (anuncio del coordinador reenviado) sigue pendiente en el
  protocolo.
- Instalación de aplicaciones por USB real (CDC + flash) y
  firma de paquetes: el formato, el almacén simulado y el
  rollback están validados en host; falta el transporte en
  placa. Igual con medir el presupuesto de instrucciones en el
  RP2350 real y la recuperación ante pánico Lua (watchdog).
