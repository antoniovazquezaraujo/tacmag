> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# TacMag API v0 — propuesta

Esta es la propuesta de API pública para escribir aplicaciones TacMag. La
idea es que una aplicación se escriba una vez y funcione igual en un solo
píxel, en una fila, en un panel 3×3 o en una forma irregular, degradándose
con elegancia cuando la malla no basta.

No es la API final ni está implementada en firmware, pero ya tiene una
primera implementación en el simulador: `simulator/framework.js` define
`defineApp` y la luz, `simulator/apps.js` contiene IntelliLamp,
Intermitente, Onda táctil y Tres en raya escritos con esta API, y
`simulator/model.js` crea el `ctx` de cada píxel. Letras sigue de momento
como aplicación interna del modelo. La API interna está en [api.md](api.md).

## Modelo mental

Cada píxel ejecuta la misma aplicación como un nodo independiente. La
aplicación no dibuja una pantalla central: cada píxel decide su luz y su
comportamiento a partir de:

- su posición relativa aprendida;
- la forma y tamaño de la malla;
- sus vecinos;
- toques locales;
- mensajes de vecinos;
- estado compartido versionado;
- tiempo local;
- capacidades propias, como ser maestro, tener batería o Wi-Fi.

El framework oculta descubrimiento de vecinos, coordenadas, rutas,
replicación y sincronización.

## Definir una aplicación

```js
export default defineApp({
  id: 'intellilamp',
  name: 'IntelliLamp',
  version: '0.1.0',

  setup(ctx) {
    ctx.state.mode = 0;
  },

  onTouch(ctx) {
    ctx.state.mode = (ctx.state.mode + 1) % 5;
  },

  render(ctx) {
    const modes = ['off', 'warm', 'breathe', 'sos', 'traffic'];
    return ctx.light.preset(modes[ctx.state.mode]);
  }
});
```

### Ciclo de vida

- `setup(ctx)`: se ejecuta al instalar o activar la aplicación en el píxel.
- `onTouch(ctx)`: toque local.
- `onNeighbor(ctx, event)`: vecino conectado, desconectado o cambiado.
- `onShape(ctx, shape)`: la forma aprendida de la malla ha cambiado.
- `onMessage(ctx, message)`: mensaje de otro píxel o del maestro.
- `onShared(ctx, key, value)`: cambió una clave de estado compartido.
- `render(ctx)`: devuelve la luz actual del píxel. Debe ser rápido y sin
  efectos secundarios.
- `tick(ctx, dt)`: opcional, para lógica temporal que no sea solo render.

## Contexto `ctx`

### Identidad y capacidades

```js
ctx.self.id
ctx.self.type        // 'slave' | 'master' | 'usb'
ctx.self.powered
ctx.self.battery     // null si no aplica
ctx.self.hasWifi
ctx.self.touching
```

### Posición y forma

```js
ctx.pos.x
ctx.pos.y
ctx.shape.width
ctx.shape.height
ctx.shape.count
ctx.shape.bounds
ctx.shape.isRectangle
ctx.shape.contains(x, y)
ctx.shape.index      // índice estable dentro de la forma aprendida
```

Las coordenadas son relativas a la malla aprendida. Una aplicación no debe
suponer que el origen es un píxel concreto ni que la forma es rectangular.

### Vecinos

```js
ctx.neighbors.north
ctx.neighbors.east
ctx.neighbors.south
ctx.neighbors.west
ctx.neighbors.count
ctx.neighbors.list()
```

Cada vecino expone id, tipo, dirección y capacidades básicas. No expone su
estado interno salvo que lo comparta mediante mensajes o estado compartido.

### Luz

```js
ctx.light.off()
ctx.light.color('#f59e0b')
ctx.light.hsb({ h: 0.1, s: 1, b: 0.8 })
ctx.light.brightness(0.5)
ctx.light.blink({ periodMs: 900, duty: 0.5, color: '#f59e0b' })
ctx.light.breathe({ periodMs: 2400, color: '#22d3ee' })
ctx.light.pattern('sos', { color: '#f59e0b' })
ctx.light.gradient({ type: 'linear', from: '#000000', to: '#ffffff' })
```

`render(ctx)` devuelve una descripción de luz; el framework la convierte a
PWM/LED respetando límites de brillo, potencia y corrección de color.

### Tiempo

```js
ctx.time.nowMs
ctx.time.sinceStartMs
ctx.time.phase(periodMs) // 0..1
```

Los relojes de los píxeles pueden derivar. Para animaciones conjuntas, el
framework debe ofrecer una fase compartida aproximada, no prometer
sincronización perfecta.

### Estado local y compartido

```js
ctx.state.mode = 2;                 // local a este píxel
ctx.shared.set('activo', true);     // compartido por la malla
ctx.shared.get('activo');
ctx.shared.update('partida', game => nextGame(game));
```

El estado compartido se versiona y se propaga de vecino en vecino. Si la
malla se separa, cada componente alimentada conserva su copia; al reunirse,
gana la versión más reciente según las reglas de conflicto de la aplicación.

### Mensajes

```js
ctx.send.neighbors({ type: 'onda', id: ctx.messageId() });
ctx.send.master({ type: 'aviso', text: 'puerta abierta' });
ctx.broadcast({ type: 'reset' });
```

Los mensajes deben ser pequeños. Para estado duradero, usar
`ctx.shared`; para eventos efímeros, mensajes.

### Selectores

Los selectores ayudan a expresar reglas sin coordenadas absolutas:

```js
ctx.select.edge('north')
ctx.select.border()
ctx.select.corners()
ctx.select.checkerboard()
ctx.select.region({ x: 0, y: 0, width: 3, height: 3 })
ctx.select.type('master')
ctx.self.matches(selector)
```

Ejemplo: intermitente alterno.

```js
export default defineApp({
  id: 'intermitente',
  setup(ctx) { ctx.shared.setDefault('activo', true); },
  onTouch(ctx) { ctx.shared.update('activo', v => !v); },
  render(ctx) {
    if (!ctx.shared.get('activo')) return ctx.light.off();
    const phase = Math.floor(ctx.time.nowMs / 450) % 2;
    const parity = Math.abs(ctx.pos.x + ctx.pos.y) % 2;
    return parity === phase ? ctx.light.color('#f59e0b') : ctx.light.off();
  }
});
```

## Ejemplo: tres en raya

La aplicación usa una región 3×3 y estado compartido para el tablero. Si la
malla es menor, los píxeles muestran un aviso tenue; si es mayor, solo la
región del tablero juega.

```js
export default defineApp({
  id: 'tres-en-raya',
  requires: { minWidth: 3, minHeight: 3 },
  setup(ctx) {
    ctx.shared.setDefault('partida', emptyGame());
  },
  onTouch(ctx) {
    const cell = ctx.select.region({ x: 0, y: 0, width: 3, height: 3 })
      .indexOf(ctx.self);
    if (cell < 0) return;
    ctx.shared.update('partida', game => play(game, cell));
  },
  render(ctx) {
    const game = ctx.shared.get('partida');
    const cell = ctx.select.region({ x: 0, y: 0, width: 3, height: 3 })
      .indexOf(ctx.self);
    if (cell < 0) return ctx.light.off();
    if (game.board[cell] === 'X') return ctx.light.color('#22d3ee');
    if (game.board[cell] === 'O') return ctx.light.color('#f472b6');
    return ctx.light.color('#334155', { brightness: 0.25 });
  }
});
```

## Requisitos y degradación

Una aplicación declara qué necesita:

```js
requires: {
  minPixels: 1,
  minWidth: 3,
  minHeight: 3,
  touch: true,
  master: false,
  wifi: false
}
```

El selector de aplicaciones puede avisar si la forma actual no basta. La
aplicación también puede ofrecer modos reducidos: por ejemplo, letras en un
panel ancho, una sola letra en 3×5 y un destello en un solo píxel.

## Paquete de aplicación

```text
mi-app/
  tacmag.json
  main.js
  icon.png
  README.md
```

`tacmag.json` declara id, nombre, versión, autor, permisos y requisitos.
Los permisos importan cuando una aplicación quiere usar Wi-Fi, enviar avisos
al móvil, leer sensores especiales o actuar fuera de la malla.

## Relación con Rust y firmware

La API de aplicaciones puede ser JavaScript-like, bloques visuales o un DSL
pequeño compilado a bytecode. El firmware y el runtime, en cambio, encajan
bien con Rust por seguridad de memoria y control del hardware.

La frontera importante no es el lenguaje, sino el contrato:

- eventos pequeños y deterministas;
- render local sin red;
- estado compartido versionado;
- mensajes acotados;
- límites de CPU, memoria, brillo y potencia;
- mismo comportamiento en simulador y hardware.

## Siguiente implementación

1. Migrar también Letras a la API v0.
2. Añadir eventos de vecino y cambio de forma (`onNeighbor`, `onShape`).
3. Añadir pruebas de que una aplicación no puede acceder a la rejilla global
   ni a otros píxeles salvo por vecinos, mensajes y estado compartido.
4. Definir paquete, permisos y compilación a bytecode para firmware.
