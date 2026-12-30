> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# TacMag v0 — especificación inicial

TacMag es una plataforma de píxeles LED táctiles, magnéticos y programables.
La idea central es que el sistema tenga sentido desde **un solo píxel** y
crezca añadiendo piezas: una lamparita inteligente que puede convertirse en
señalizador, panel de letras, juego o superficie interactiva según la forma
que construya el usuario.

Esta especificación define una primera versión pequeña pero completa. No es
todavía el diseño final del hardware ni del lenguaje de aplicaciones.

## Principios

1. **Un píxel ya sirve.** Un maestro o píxel USB solo debe funcionar como
   interruptor, luz y señalizador sin necesitar una malla.
2. **La forma es parte del programa.** Añadir o retirar piezas durante la
   ejecución debe cambiar el comportamiento de forma comprensible, no romper
   la aplicación.
3. **Sin energía no hay magia.** Una componente sin maestro ni USB permanece
   apagada: no se enciende, no responde a toques y no ejecuta programas.
4. **Cada píxel es un nodo.** Aprende vecinos, coordenadas, forma y estado
   mediante mensajes con sus vecinos; no depende de un controlador central
   que conozca toda la malla.
5. **Aplicaciones pequeñas y táctiles.** La primera versión debe demostrar
   interacción, estado compartido y animación, no una tienda completa.
6. **Herencia de Boxes.** Selector de aplicaciones, widgets, texto, color
   HSB, degradados y animaciones declarativas, adaptados a una superficie
   física irregular y distribuida.

## Tipos de píxel

- **Esclavo:** pieza fina con LED RGB, sensor táctil, microcontrolador y
  conectores magnéticos en los lados. Recibe energía y datos de la malla.
- **Maestro:** pieza con batería, puerto de carga y Wi-Fi. Alimenta a sus
  vecinos, introduce aplicaciones y puede conectar la malla con el móvil o
  con internet.
- **USB:** pieza fina con conector USB para alimentar la malla desde un
  adaptador cuando no se necesita portabilidad.

En una malla grande puede haber varios maestros distribuidos para alimentar
zonas alejadas y evitar caídas de tensión.

## Alcance de la v0

### Simulador

El simulador debe permitir probar la plataforma antes de construir hardware:

- rejilla editable con esclavos, maestros y píxeles USB;
- añadir y retirar píxeles durante la ejecución;
- tocar píxeles;
- componentes sin energía completamente apagadas;
- descubrimiento de vecinos, coordenadas y forma solo por mensajes;
- estado compartido propagado de vecino en vecino;
- registro de eventos y vista de lo que sabe el píxel seleccionado;
- aplicaciones de ejemplo ejecutándose en los nodos, no como una animación
  centralizada.

### Aplicaciones de ejemplo v0

1. **Un píxel:** un maestro solo recorre apagado, luz fija, respiración,
   SOS en morse y semáforo a cada toque.
2. **Intermitente:** señalización alterna; tocar cualquier píxel enciende o
   apaga el conjunto alimentado.
3. **Onda táctil:** un toque se propaga de vecino en vecino con retardo.
4. **Letras:** texto desplazándose, calculado por cada píxel según su
   posición aprendida.
5. **Tres en raya:** juego 3×3 con turnos, casillas ocupadas, victoria,
   empate y reinicio tocando tras el final.

El ajedrez queda aparcado de momento: exige 64 píxeles y más reglas de las
que necesita la primera validación.

### Framework/API v0

El framework debe ocultar la topología y ofrecer a las aplicaciones:

- eventos de toque;
- color, brillo y animaciones declarativas;
- posición relativa y forma de la malla;
- vecinos y direcciones;
- mensajes y estado compartido versionado;
- selectores por posición, borde, grupo o capacidad;
- degradación elegante cuando la forma no basta para la aplicación;
- capacidades especiales del maestro, como Wi-Fi o batería, sin obligar a
  los esclavos a conocerlas.

La API pública todavía está por diseñar. La API interna actual del simulador
está documentada en [api.md](api.md).

### Prototipo físico inicial

Antes de miniaturizar, construir un prototipo feo y grande con tres a cinco
placas de desarrollo, LED, sensor táctil, imanes y contactos laterales. Debe
responder estas preguntas:

- ¿Los contactos mantienen energía y datos al unir, separar y flexionar?
- ¿Qué corriente puede pasar de pieza en pieza sin calentar ni caer tensión?
- ¿Cómo detecta cada píxel qué vecino tiene en cada lado y en qué orientación?
- ¿El tacto funciona a través de la carcasa sin falsos positivos?
- ¿Cuánto brillo y autonomía se consiguen con una batería razonable?
- ¿La unión magnética se siente firme pero sigue siendo fácil de desmontar?
- ¿Qué tamaño mínimo permite meter LED, tacto, microcontrolador y contactos?

## Criterios de aceptación

La v0 se considera demostrada cuando:

- un solo maestro funciona como lamparita/señalizador táctil;
- al añadir esclavos, la aplicación se propaga y la forma se aprende sin
  configuración manual;
- al retirar piezas, la parte alimentada sigue funcionando y la parte sin
  energía se apaga;
- tres en raya puede jugarse completo en una malla 3×3;
- el texto se desplaza correctamente en un panel rectangular;
- las pruebas automatizadas del modelo cubren descubrimiento, energía,
  propagación, aplicaciones y reinicio de partida;
- el prototipo físico inicial valida contactos, tacto, energía y unión
  magnética con al menos tres piezas.

## Fuera de alcance por ahora

- Ajedrez y juegos grandes de 8×8.
- Tienda de aplicaciones y cuentas de usuario.
- Lenguaje final de programación y compilador completo.
- Miniaturización por debajo del tamaño inicial de aproximadamente 2×2 cm por píxel.
- Resistencia al agua, uso en bicicleta o certificación de seguridad.
- Flexión 3D completa en el simulador.

## Decisiones pendientes

- Tamaño, grosor y coste objetivo por píxel.
- Protocolo eléctrico y de datos entre vecinos.
- Microcontrolador y lenguaje de firmware; Rust es una posibilidad.
- Lenguaje o bloques para aplicaciones de usuario.
- Cómo se cargan, firman y actualizan aplicaciones.
- Qué ocurre cuando dos maestros con aplicaciones distintas se unen.
- Cómo se resuelven conflictos de estado al separar y reunir componentes.
- Nombre comercial: **TacMag** es el nombre del proyecto; la idea de
  «lamparita inteligente» describe muy bien el modo de un solo píxel y
  podría inspirar el nombre de ese producto o modo.
