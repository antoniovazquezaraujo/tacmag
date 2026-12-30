> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# API

## Estado actual

Todavía no existe una API pública estable para que terceros escriban aplicaciones. Hay dos cosas distintas:

1. **API conceptual del framework**: el diseño propuesto para programar aplicaciones hablando de píxeles, vecinos, sensores, luz y mensajes. Está descrita en [framework.md](framework.md), pero aún no está implementada como SDK.
2. **API interna del simulador**: las clases JavaScript que ya funcionan en `simulator/model.js`. Sirven para construir escenas, ejecutar el modelo distribuido y escribir pruebas. No son todavía la API final para autores de aplicaciones.

Esta página documenta la segunda y marca claramente qué falta para llegar a la primera.

## API actual del simulador

En el navegador, el modelo se expone como `window.PixelesModel`. En Node puede cargarse con `require`:

```js
const { Mesh, PixelNode, DIRECTIONS, TYPE_LABEL, FONT_3X5 } =
  require('./simulator/model.js');
```

### Tipos de píxel

Los tipos aceptados son:

- `'esclavo'`
- `'maestro'`
- `'usb'`

Las direcciones aceptadas son `'norte'`, `'este'`, `'sur'` y `'oeste'`.

### `Mesh`

`Mesh` representa el mundo físico del simulador: coloca piezas, enlaza aristas vecinas y transporta mensajes con retardo. No es un controlador central de la aplicación; cada `PixelNode` decide con la información que recibe.

```js
const mesh = new Mesh({
  messageDelayMs: 30,
  onLog: (message) => console.log(message)
});
```

Métodos principales:

| Método | Descripción |
|---|---|
| `addPixel(x, y, type = 'esclavo', id?)` | Añade un píxel en la posición física `(x, y)`. Devuelve el `PixelNode`, o `null` si la casilla está ocupada. |
| `removePixel(x, y)` | Retira el píxel de esa posición y avisa a sus vecinos. Devuelve el nodo retirado o `null`. |
| `nodeAt(x, y)` | Devuelve el nodo situado en esa posición física, o `null`. |
| `touchAt(x, y)` | Simula un toque sobre el píxel de esa posición. |
| `loadApp(appId, texto?)` | Introduce una aplicación por los píxeles maestro/USB. Si no hay ninguno, no se entrega a ningún píxel. Devuelve cuántos puntos de entrada se usaron. |
| `setText(text)` | Cambia el texto compartido usado por la aplicación de letras. |
| `tick(dtMs = 50)` | Avanza el tiempo simulado, entrega mensajes vencidos y actualiza todos los nodos. Devuelve el instante simulado actual. |
| `snapshot()` | Devuelve una foto del estado de todos los nodos, incluyendo su posición física en la rejilla. |
| `clear()` | Elimina todos los píxeles y mensajes en tránsito. |

Aplicaciones integradas actualmente:

- `'intermitente'`
- `'onda'`
- `'letras'`
- `'tres-en-raya'`
- `'un-pixel'`

Ejemplo mínimo:

```js
const { Mesh } = require('./simulator/model.js');

const mesh = new Mesh();
mesh.addPixel(0, 0, 'maestro');
mesh.addPixel(1, 0, 'esclavo');
mesh.addPixel(2, 0, 'esclavo');

mesh.loadApp('intermitente');
mesh.tick(1000);

console.log(mesh.snapshot());
```

### `PixelNode`

Cada `PixelNode` es un píxel independiente. Normalmente lo crea `Mesh.addPixel`, no el usuario directamente.

Propiedades útiles para inspección:

| Propiedad | Descripción |
|---|---|
| `id` | Identificador del nodo dentro del simulador. |
| `type` | `'esclavo'`, `'maestro'` o `'usb'`. |
| `coord` | Coordenada relativa aprendida por mensajes de vecinos. |
| `app` | Aplicación y versión que el nodo cree estar ejecutando. |
| `shared` | Variables compartidas replicadas, con su versión. |
| `light` | Estado luminoso calculado: `on`, `color` y `brightness`. |
| `ports` | Estado de conexión de las cuatro aristas. |
| `messageCount` | Mensajes enviados por el nodo. |

Métodos principales:

| Método | Descripción |
|---|---|
| `neighbors()` | Devuelve las direcciones en las que hay un vecino conectado. |
| `send(direction, payload)` | Envía un mensaje por una arista si hay vecino. |
| `sendToNeighbors(payload, exceptDirection?)` | Envía un mensaje a todos los vecinos, opcionalmente excluyendo una dirección. |
| `schedule(delayMs, fn)` | Programa una acción en el reloj local del nodo. |
| `touch()` | Simula que el sensor táctil detecta un toque. |
| `bounds()` | Calcula los límites y tamaño de la malla según lo que el nodo ha aprendido por gossip. |
| `snapshot()` | Devuelve una foto inspeccionable del estado local del nodo. |
| `tick(now)` | Procesa mensajes, temporizadores, latidos y luz en el instante simulado `now`. Normalmente lo llama `Mesh`. |

### Mensajes internos actuales

El protocolo del simulador usa estos tipos de mensaje entre vecinos:

- `hola`: presentación al conectar una arista; incluye identidad, tipo, coordenada, origen y aplicación.
- `coordenadas`: propagación del sistema de coordenadas relativas.
- `gossip`: replicación de aplicación, variables compartidas y nodos conocidos.
- `onda`: propagación local de la aplicación de onda táctil.

Estos mensajes son internos y pueden cambiar. No deben considerarse el protocolo definitivo entre píxeles físicos.

## API de aplicaciones pendiente

La API que debería usar quien cree una aplicación todavía hay que diseñarla e implementarla. El objetivo es que pueda expresar cosas como:

```text
al tocar:
  encender cian durante 300 ms
  enviar a los vecinos "onda" después de 90 ms

al recibir "onda":
  encender cian durante 300 ms
  reenviar "onda" a los vecinos
```

sin conocer el protocolo de gossip, el encaminamiento ni la sincronización.

Las piezas pendientes son:

- Definir la sintaxis o API en Rust y/o lenguaje sencillo.
- Separar las aplicaciones integradas del modelo para que se registren como aplicaciones externas.
- Definir eventos: toque, soltar, mantener, vecino conectado/retirado, mensaje recibido y temporizadores.
- Definir selectores: yo, vecinos, dirección, borde, interior, grupo, distancia y capacidades.
- Definir acciones: luz, mensajes, variables locales/compartidas y peticiones al maestro.
- Versionar la API y el formato del paquete de aplicación.
- Hacer que la misma API funcione en el simulador y, más adelante, en el firmware.

La propuesta de API pública para aplicaciones está en [api-v0.md](api-v0.md), con ejemplos en `simulator/examples/api-v0-examples.js`.
