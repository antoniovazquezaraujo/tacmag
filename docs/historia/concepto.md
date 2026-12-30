> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Concepto

## Idea original

Cada elemento de la red es un bloque de aproximadamente 2×2 cm, cómodo para tocar con el dedo y con espacio para microcontrolador, LED, sensor táctil, imanes y contactos. Contiene una luz LED, detecta toques de la mano y se une a otros bloques mediante imanes.

Los bloques pueden formar estructuras de distintos tamaños y formas. Todos se gestionan como una red y pueden programarse para reaccionar entre sí: por ejemplo, al tocar un píxel puede encenderse otro o ejecutarse una aplicación completa.

## Qué lo diferencia de una tira o panel LED

- La pantalla y la interfaz táctil se construyen físicamente pieza a pieza.
- La forma no es fija: puede ser una línea, una superficie, una letra, un objeto curvo o una estructura tridimensional.
- Desmontar una aplicación libera las piezas para construir otra.
- Una aplicación puede funcionar con dos o tres píxeles o escalar a cientos.
- La topología —qué píxel está junto a cuál— es información útil para el programa.

## Usos que no eran la idea inicial

La ropa luminosa y la señalización pueden ser aplicaciones posibles, pero no definen el proyecto. El núcleo es una plataforma general de computación tangible basada en píxeles físicos.
