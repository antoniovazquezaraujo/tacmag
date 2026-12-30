> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Antecedente: Boxes (2014)

Boxes es un proyecto anterior de Antonio, publicado en
[github.com/antoniovazquezaraujo/boxes](https://github.com/antoniovazquezaraujo/boxes).
Su descripción original lo presenta como un pequeño «sistema operativo» y un
framework gráfico minimalista para trabajar con una pantalla de **8×8
píxeles**, con una API para escribir aplicaciones.

TacMag no es una continuación directa del código de Boxes: Boxes supone una
pantalla fija y un programa central, mientras que TacMag es una malla física
de forma variable, distribuida y reconfigurable en caliente. Aun así, Boxes
contiene ideas muy aprovechables para definir TacMag v0, su framework y sus
primeras aplicaciones.

## Qué ya exploraba Boxes

- **Selector de aplicaciones:** una aplicación principal permite recorrer y
  abrir otras aplicaciones o demostraciones.
- **Widgets táctiles:** botones, interruptores, selectores, rotadores,
  barras de desplazamiento, diálogos y contenedores anidados.
- **Layouts y recorte:** listas horizontales y verticales, contenedores y
  regiones con posición y tamaño relativos.
- **Texto y entrada:** varias fuentes pixeladas de distintos tamaños, cajas
  de texto, editor y teclados numéricos y de texto, incluido un teclado por
  bloques.
- **Color:** modelo HSB, transparencia y composición por capas, selector de
  color y degradados lineales, radiales y cuadrados.
- **Animación declarativa:** comandos componibles para cambiar posición,
  tamaño y color a lo largo del tiempo, agrupados en lotes y procesos.
- **Juegos:** un prototipo de ajedrez (`Cheso`) con tablero 8×8, piezas
  diferenciadas por tono y patrones de brillo, posibles movimientos y
  desplazamiento de piezas arrastrando.
- **Ideas anotadas en 2014:** teclados, fuentes, selectores anidados, sonido,
  paneles desplazables, selector de color, herramienta de dibujo y más
  juegos.

## Ideas que TacMag debería heredar

### 1. Un sistema operativo mínimo, no solo aplicaciones sueltas

Boxes ya apuntaba a una plataforma: selector de aplicaciones, diálogos,
controles y configuración sobre la propia superficie de píxeles. TacMag
podría ofrecer un lanzador táctil equivalente, aunque la gestión principal
también pueda hacerse desde el móvil. Esto refuerza la sensación de objeto
autónomo y permite usarlo sin depender siempre de una pantalla externa.

### 2. Widgets adaptados a la forma

Botones, interruptores, selectores, controles giratorios o deslizantes,
diálogos y teclados tienen sentido en TacMag, pero no pueden suponer un
rectángulo fijo. El framework debería permitir declarar regiones y controles
que se adapten a la forma disponible, se degraden con elegancia o avisen de
que la malla actual es demasiado pequeña para esa aplicación.

### 3. Animaciones como comandos componibles

Los comandos de Boxes para mover, escalar y cambiar color, brillo o tono son
una buena base conceptual para una API de animación de TacMag: pulsos,
respiraciones, ondas, degradados, parpadeos con patrón y secuencias. Si se
expresan de forma declarativa y compacta, podrán compilarse a bytecode y
ejecutarse localmente en cada píxel sin enviar un fotograma completo desde el
maestro.

### 4. Color, capas y degradados

El uso de HSB, alfa y degradados encaja muy bien con píxeles LED. En TacMag
habrá que añadir límites de brillo y potencia, corrección de color entre
piezas y una forma de representar capas o prioridades cuando varias
aplicaciones o efectos quieran usar el mismo píxel.

### 5. Texto y comunicación

Las fuentes de varios tamaños y los teclados de Boxes son directamente
relevantes para mensajes, relojes, contadores, comunicación y accesibilidad.
En una malla irregular, el texto podría desplazarse, adaptarse a la anchura
disponible o usar una fuente más pequeña según la forma construida.

### 6. Juegos como demostración principal

El ajedrez de Boxes sugiere una demostración muy potente para TacMag: montar
físicamente un tablero 8×8, tocar una pieza, ver sus movimientos posibles y
tocar la casilla destino. La identidad de cada pieza podría codificarse con
color y patrón temporal de brillo, como ya exploraba Boxes.

Otros juegos y aplicaciones heredables o inspirados por Boxes:

- marcianitos, serpiente y juegos de reflejos;
- parchís y otros juegos de tablero;
- secuenciador musical y caja de ritmos;
- herramienta de dibujo con selector de color;
- relojes, temporizadores y contadores;
- teclados y sistemas de comunicación por letras.

Un 8×8 completo exige 64 píxeles, así que el ajedrez queda aparcado de
momento. Como primer juego se ha implementado **Tres en raya** en una malla
3×3 del simulador: suficiente para validar turnos, estado compartido,
victoria y reinicio sin exigir todavía una superficie grande.

## Qué no conviene copiar tal cual

- La pantalla fija de 8×8 y el modelo centralizado de pantalla.
- La dependencia de Java/LibGDX y de un único proceso que conoce todos los
  píxeles.
- Widgets que solo funcionan si existe una geometría rectangular exacta.
- Animaciones que dependan de actualizar centralmente cada fotograma.

En TacMag, cada píxel debe poder decidir localmente a partir de su posición
aprendida, sus vecinos, la forma de la malla, mensajes y estado compartido.
La herencia de Boxes debería ser de **conceptos, interacción y aplicaciones**,
reimplementados para una arquitectura distribuida.

## Consecuencia para TacMag v0

Boxes ayuda a concretar el primer objetivo: no basta con encender LED; hay
que demostrar una pequeña plataforma. Una v0 convincente debería incluir:

1. selector o carga sencilla de aplicaciones;
2. al menos un widget táctil reutilizable;
3. texto o una fuente pixelada;
4. una animación declarativa o degradado;
5. un juego o aplicación interactiva que aproveche la forma;
6. comportamiento correcto al añadir, retirar o dejar sin energía parte de
   la malla.
