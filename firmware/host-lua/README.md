# Arnés host Lua + maestro + emulador de malla

Ejecuta los ejemplos Lua reales (`simulator/lua/`) sobre el
binding del maestro (`firmware/rp2354-master/tacmag_lua.c`,
compilado con `-DTACMAG_WITH_LUA`), la lógica portable del
maestro (`tacmag_master.c`) y los esclavos virtuales del
emulador (`firmware/host-sim`), que hablan el protocolo v0
(COBS+CRC) por enlaces virtuales. Es la prueba de punta a punta
antes de fabricar: toque en un esclavo → Lua decide → orden de
luz → LED del esclavo.

## Lua en local

Lua 5.4 se compila dentro del workspace, sin instalar nada en el
sistema (fuente oficial lua.org):

```sh
cd tools
curl -LO https://www.lua.org/ftp/lua-5.4.7.tar.gz
tar xzf lua-5.4.7.tar.gz && mv lua-5.4.7 lua
cd lua && make generic   # o lo hace el Makefile del arnés
./src/lua -v             # Lua 5.4.7
```

`tools/lua/` y el tarball están en `.gitignore`: son una
dependencia descargable, no código del proyecto. En el RP2354,
Lua irá vendorizado en el firmware del maestro.

## Tests

```sh
make -C firmware/host-lua test
```

Dos baterías:

- `test_lua_host` (219 checks): ejemplos reales de punta a
  punta — IntelliLamp en un píxel (off → warm → breathe al
  tocar), tres en raya 3×3 completo con maestro en el centro,
  letras 11×5 con `tacmag.text` desplazándose con `every(220)`
  y centrado de texto con patrón exacto (panel alto 7×9: corto
  fijo centrado y largo en scroll centrado vertical; forma
  irregular con caja envolvente 11×9 y un hueco dentro de la
  letra; ver `docs/historia/validacion-texto.md`).
- `test_lua_sandbox` (352 checks): límites del sandbox
  (memoria/instrucciones/errores/app maliciosa), temporizadores
  y reloj a largo plazo con wrap de 32 bits, capacidades
  batería/sonido/radio inyectando tramas `HELLO`/`POWER` reales,
  y paquete/instalación/actualización por USB simulada con
  almacén persistente en fichero y rollback. Ver
  `docs/historia/validacion-maestro.md`.

## Qué cazó este arnés

Al conectar maestro y esclavos reales aparecieron tres fallos
que los tests por separado no veían, ya corregidos:

1. El esclavo tomaba el `src` de tramas reenviadas por vecino
   físico, inventando aristas falsas en el grafo. Ahora solo
   marcan vecino las tramas de enlace local sin flag
   `TACMAG_FLAG_FORWARDED` (nuevo, 0x04).
2. El evento `NEIGHBOR` no salía con el HELLO de arranque, así
   que las aristas tardaban ~1 s en reportarse.
3. En una malla densa (11×5), `NEIGHBOR` en broadcast inundaba
   la red y el descubrimiento no completaba. Ahora el maestro
   anuncia el coordinador reenviado (antes TTL 1, limitación v0
   conocida), cada esclavo aprende su lado padre y reporta
   vecinos y toques dirigidos hacia el maestro; la caché de
   deduplicación sube de 32 a 128 entradas.

## Qué no prueba

El chip RP2354/CH32V203, TouchKey tras el difusor, la parte
analógica, consumo ni tiempos exactos de enlace. Eso sigue
necesitando placas.
