# TacMag Studio (prototipo 0.1)

El simulador clásico y el laboratorio de un píxel siguen disponibles. Studio
es el nuevo entorno de creación: una malla editable y un editor Lua que
ejecutan la aplicación **real**. No reescribe los ejemplos en JavaScript.

## Probarlo

Desde la raíz del repositorio:

```sh
python3 -m http.server 8000
# http://localhost:8000/simulator/studio/
```

Se necesita HTTP(es), porque el navegador debe cargar módulos JS, un Web
Worker y WebAssembly. La página puede servirse estáticamente, sin servidor
de aplicaciones ni acceso a redes privadas.

1. Vacía la malla y pulsa una posición para colocar el maestro, luego añade
   esclavos; también hay escenas preparadas. La cuadrícula tiene 8×8 posiciones.
2. Elige un ejemplo, edita su código o abre tu propio archivo Lua. Los cambios
   se guardan localmente en el navegador (no se sincronizan entre dispositivos).
3. Ejecuta Lua. En modo Tocar, pulsa los píxeles y observa su estado. Puedes
   añadir y retirar esclavos también durante la ejecución; no se puede retirar
   el maestro sin vaciar la malla.
4. Si carga bien, descarga el paquete .tacmag con el mismo código y manifiesto
   que se ejecutaron. Modificar el código o metadatos invalida esa descarga.
   Un paquete que carga no garantiza que la aplicación sea correcta: pruébala.
   El botón no escribe en el dispositivo.

## Creación desde el móvil con tu propia IA

Studio no llama a modelos ni pide claves: el usuario elige y utiliza su propia
cuenta de IA. La sección **Diseña con tu propia IA** permite escribir o dictar
mediante el teclado del teléfono, copiar o compartir una petición preparada
con la API y malla, y pegar después el JSON/Lua. No se envía el código actual
sin marcar la casilla de mejora. La respuesta se previsualiza antes de
importarla; no se ejecuta automáticamente, ni se comunica con hardware.
Los proyectos se pueden exportar como JSON e importar en otro navegador
o mediante un enlace MCP (fragmento URL con código y malla).

El servidor MCP local anterior conserva la simulación real y construcción
de paquetes. El nuevo conector remoto stateless (ver [MCP](../../mcp/README.md))
permite a un cliente compatible consultar la API y preparar enlaces clicables
de proyecto. No usa inferencia, no comparte datos de otros usuarios y no
almacena proyectos. La prueba Lua sigue siendo local en Studio. Si un
asistente no admite MCP, el intercambio manual de texto es universal.

## Transferencia USB

Conecta explícitamente una pasarela, elige el dispositivo, comprueba los IDs
de pasarela y maestro, y envía el paquete de la versión ejecutada. Se verifica
el SHA-256 y el catálogo, y la activación requiere un segundo consentimiento.
No se sobrescribe una aplicación activa. El transporte Web Serial se ha
probado con el arnés de firmware C en host; Android WebUSB es experimental.
Consulta [USB](USB.md), incluido el método PC de respaldo. No se ha conectado
hardware físico todavía (#30).

## Arquitectura

`runtime/bridge.c` utiliza directamente el arnés host-lua, el binding Lua,
el maestro, el simulador de enlaces y el firmware portable de los esclavos.
Compilados junto con Lua 5.4.7 mediante Emscripten 3.1.74, ejecutan en WASM
la API, los límites del sandbox, las tramas COBS/CRC, temporizadores y
máquinas de estados existentes. No es una segunda implementación Lua/JS.
El worker mantiene separado el cálculo del hilo de interfaz; el tiempo
virtual se limita a 100 ms por tick y se ralentiza si la pestaña se suspende.
La aplicación se detiene si falla la carga, sin prometer rollback de sus
efectos en la simulación; ejecutar reinicia la malla virtual.

La fuente y el manifiesto pasan por el constructor y parser C de paquetes.
El fichero descargado es binario v1, con hash SHA-256 y sin capacidades
opcionales (sonido, radio y batería). La transferencia USB del navegador
utiliza el mismo paquete; también se conserva el cliente Python como respaldo.
La pasarela aún debe validarse físicamente (#30).

### Límites
- El protocolo portable es real, pero el enlace virtual no reproduce los
  tiempos exactos, cortos, caídas de tensión o fallos de contacto. La energía
  es binaria y depende de la conexión ortogonal al maestro. La malla virtual
  anuncia periódicamente el límite de brillo común (255 con alimentación ideal),
  sin modificar los límites del firmware físico.
- Un único maestro en esta interfaz; hasta 64 posiciones, sin capacidades
  opcionales. La geometría puede diferir si hay huecos o se modifica la malla.
- RGB virtual, sin óptica ni corriente. El propio LED maestro se visualiza con
  el motor de luz portable de esclavo; los patrones y colores del HAL Pico
  tienen pequeñas diferencias de tiempo y tono.
- El laboratorio de un píxel (clic/doble clic/potencia) sigue siendo una
  propuesta separada; no se ha integrado ese selector en el firmware.
- No hay inferencia integrada ni coste de modelo para TacMag. El cliente
  MCP remoto prepara el proyecto; el MCP local puede simular automáticamente.
  La compatibilidad USB de cada dispositivo se debe validar físicamente.
- No se ha medido el rendimiento en todos los móviles ni se ha probado
  hardware físico.

## Recompilar y probar

Descarga Lua 5.4.7 siguiendo firmware/host-lua/README.md; instala/activa
[Emscripten 3.1.74](https://emscripten.org/docs/getting_started/downloads.html).
Después:

```sh
sh simulator/studio/runtime/build.sh
node --test simulator/tests/studio.test.mjs
node --test simulator/tests/*.test.js 3d/tests/*.test.js
```

Se incluyen JS y WASM compilados para poder alojar Studio sin compilador.
`LICENSE-LUA.txt` conserva la licencia MIT del intérprete; la licencia Emscripten se incluye junto al binario, y sus autores están en el [repositorio oficial](https://github.com/emscripten-core/emscripten/blob/3.1.74/AUTHORS).

### Pantalla completa
Ejecuta la aplicación y pulsa **Pantalla completa** junto a la malla.
Solo se muestran los píxeles: ni títulos, ni botones, ni editor.
Los píxeles conservan su forma cuadrada, los gestos y la aplicación en curso.
En el móvil utiliza Atrás (en PC, Esc) para volver sin reiniciar Lua.
Si el navegador bloquea la pantalla completa nativa, Studio amplía la malla
al área visible y añade una entrada de historial para que Atrás cierre
la vista sin navegar a otra página. También se puede hacer doble toque
en el margen vacío.
