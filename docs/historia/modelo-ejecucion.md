> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Modelo de ejecución: coordinador y píxeles

Hay dos formas de ejecutar una aplicación TacMag:

1. **Distribuida:** cada píxel ejecuta la misma aplicación y decide localmente
   a partir de su posición, vecinos, mensajes y estado compartido.
2. **Coordinada:** un píxel coordinador —normalmente el maestro— ejecuta la
   lógica global de la aplicación y los demás píxeles actúan como entrada
   táctil y salida luminosa.

La segunda encaja mejor con muchas aplicaciones reales: juegos con marcador,
variables globales, turnos, niveles, textos, menús y estado que debe ser
único. Programar eso como reglas locales en cada píxel es posible, pero más
difícil de entender y depurar.

## Propuesta: híbrido

La plataforma debería ofrecer ambos modos, con el **coordinado como modo
principal para aplicaciones con estado global** y el distribuido/local para
efectos que se benefician de reaccionar sin pasar por un centro.

### Modo coordinado

- El maestro, o un coordinador elegido, ejecuta la aplicación.
- Mantiene variables globales: marcador, turno, nivel, texto, temporizadores.
- Recibe eventos táctiles con la identidad/coordenada del píxel tocado.
- Envía a cada píxel órdenes de luz: color, brillo, parpadeo, respiración,
  patrón o animación.
- Los esclavos no ejecutan la lógica del juego; ejecutan firmware de nodo:
  tacto, LED, vecinos, rutas, energía y animaciones primitivas.

Ejemplo de API para quien programa:

```js
export default defineApp({
  id: 'tres-en-raya',
  setup(app) {
    app.state.board = Array(9).fill('');
    app.state.turn = 'X';
  },
  onTouch(app, pixel) {
    const cell = app.region({ width: 3, height: 3 }).indexOf(pixel);
    if (cell < 0 || app.state.board[cell]) return;
    app.state.board[cell] = app.state.turn;
    app.state.turn = app.state.turn === 'X' ? 'O' : 'X';
    app.render();
  },
  render(app) {
    app.pixels.forEach((pixel) => {
      const mark = app.state.board[pixel.index];
      pixel.light(mark === 'X' ? '#22d3ee' : mark === 'O' ? '#f472b6' : '#334155');
    });
  }
});
```

Esto se parece más a Boxes: una aplicación central con widgets y estado,
pero la pantalla es física, reconfigurable y cada píxel también es entrada.

### Modo local/distribuido

Útil cuando la reacción debe ser inmediata o la forma partida debe seguir
viva:

- onda táctil;
- lienzo donde cada píxel guarda su color;
- señalización e intermitentes;
- respiración y efectos decorativos;
- aplicaciones sin estado global complejo.

En este modo cada píxel ejecuta reglas locales o animaciones primitivas sin
esperar al coordinador.

## Qué sigue haciendo un esclavo

Aunque no ejecute la lógica global, un esclavo no es un LED tonto. Su
firmware debe:

- detectar toques y enviar eventos;
- encender su LED con color, brillo y animaciones temporizadas;
- descubrir vecinos y mantener enlaces;
- reenviar mensajes entre vecinos;
- informar de conexión, desconexión, energía y errores;
- ejecutar patrones locales para no recibir un fotograma completo cada
  pocos milisegundos;
- apagarse o entrar en estado seguro si pierde energía o coordinador.

Esto permite esclavos más baratos: microcontrolador pequeño, sin radio y sin
necesidad de ejecutar aplicaciones completas ni guardar estado global.

## Problemas del modo coordinado y cómo tratarlos

### Si se retira el maestro

Si el maestro es también la única fuente de energía, la componente sin
energía se apaga. Si quedan otros maestros/USB, uno puede convertirse en
coordinador. Para no perder la partida, el coordinador puede replicar
puntos de control pequeños del estado global a otros píxeles.

### Si hay varios maestros

Se elige un coordinador principal; los demás alimentan, repiten mensajes y
pueden tomar el relevo. La elección debe ser visible y estable para que la
aplicación no salte de un maestro a otro sin motivo.

### Latencia y ancho de banda

No conviene enviar fotogramas completos continuamente. El coordinador envía
cambios y órdenes de animación: «parpadea en ámbar cada 900 ms», «respira en
cian», «muestra SOS». Cada esclavo ejecuta la animación localmente con su
reloj y una fase sincronizada aproximada.

### Malla partida

Cada componente alimentada puede elegir coordinador y seguir o pausar según
la aplicación. Un lienzo puede seguir por separado; un tres en raya debería
pausar si ya no hay 3×3 válido.

### Un solo píxel

Con un solo maestro, coordinador y píxel son el mismo objeto: la
IntelliLamp. Con un solo esclavo sin energía, no hay aplicación porque no
hay alimentación.

## Relación con el simulador actual

El simulador actual implementa primero el modelo distribuido: cada nodo
ejecuta la aplicación con `ctx` y estado compartido. Sirve para validar
vecinos, coordenadas, gossip y apagado sin energía.

El siguiente paso de diseño es añadir el modo coordinado a la API: una
aplicación global ejecutada por el maestro/coordinador, eventos táctiles
desde los esclavos y órdenes de luz/animación hacia ellos. Así se podrán
comparar ambos modelos con las mismas aplicaciones de ejemplo.
