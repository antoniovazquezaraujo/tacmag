# Bytecode TacMag: aplicaciones generadas por LLM

La mayoría de usuarios no programará TacMag en JavaScript. Pedirá a un LLM:
«quiero que al tocar este píxel pase esto», probará el resultado en el
simulador y lo enviará a la malla. Por eso el formato que viaja al maestro
puede ser directamente **bytecode**: compacto, validable y ejecutable en una
máquina virtual pequeña.

La clave es que el bytecode sea el formato canónico de la aplicación, no
necesariamente lo único que se guarda. Conviene conservar también una
representación legible —código fuente, DSL o descripción— para depurar,
modificar y regenerar la aplicación.

## Capas propuestas

```text
Lenguaje natural del usuario
        │  LLM
        ▼
Fuente legible / DSL / JavaScript-like
        │  compilador + validador + pruebas en simulador
        ▼
Paquete TacMag: manifiesto + bytecode + recursos
        │  móvil / Wi-Fi / USB
        ▼
Maestro/coordinador: VM que ejecuta la lógica global
        │  eventos táctiles ↑   órdenes de luz/animación ↓
        ▼
Esclavos: firmware de nodo y animaciones primitivas
```

El maestro ejecuta el bytecode de la aplicación. Los esclavos no necesitan
la VM completa: reciben órdenes pequeñas de luz y animación y envían eventos
táctiles y de vecindad.

## Qué debe expresar el bytecode

- Variables globales y locales: marcador, turno, nivel, temporizadores.
- Arrays pequeños: tablero, texto, secuencia, colores.
- Condicionales, bucles acotados y funciones.
- Eventos: toque, vecino conectado/desconectado, cambio de forma, timer,
  mensaje externo.
- Consultas de forma: anchura, altura, número de píxeles, coordenadas,
  bordes, esquinas, región válida.
- Órdenes de luz: color, brillo, apagar, parpadear, respirar, patrón,
  degradado, animación con duración.
- Aleatoriedad controlada y tiempo.
- Avisos al móvil o datos externos solo con permiso declarado.

## Ejemplo conceptual: tres en raya

No es todavía el formato binario final; es el nivel de instrucciones que la
VM debería entender.

```text
STATE board[9] = 0
STATE turn = X

ON_TOUCH pixel:
  cell = REGION_INDEX(pixel, 0, 0, 3, 3)
  IF cell < 0 OR board[cell] != 0: RETURN
  board[cell] = turn
  winner = CHECK_LINES(board)
  IF winner == 0: turn = OTHER(turn)
  RENDER

RENDER:
  FOR_EACH_PIXEL p:
    cell = REGION_INDEX(p, 0, 0, 3, 3)
    IF cell < 0: LIGHT p OFF
    ELSE IF board[cell] == X: LIGHT p CYAN
    ELSE IF board[cell] == O: LIGHT p PINK
    ELSE LIGHT p DIM_BLUE
```

Un LLM puede generar esto con facilidad si el conjunto de instrucciones es
pequeño, regular y está bien documentado con ejemplos.

## Paquete de aplicación

```text
mi-app.tacmag
  manifest.json
  main.tbc        bytecode
  source.txt      fuente legible o descripción original
  icon.png
  tests.json      casos probados en simulador, si existen
```

El manifiesto declara id, nombre, versión, autor, requisitos de forma,
permisos, tamaño de estado y límites. El maestro verifica hash/firma,
versión de VM y permisos antes de ejecutar.

## Seguridad y validación

Que lo genere un LLM no significa ejecutarlo a ciegas. Antes de instalar:

- validar instrucciones, saltos, tipos y límites de memoria;
- prohibir bucles infinitos o acotarlos por presupuesto de instrucciones;
- limitar brillo, corriente, mensajes y acceso a Wi-Fi/móvil;
- ejecutar primero en el simulador con la forma actual;
- generar pruebas automáticas desde la descripción del usuario;
- permitir desensamblar el bytecode para inspección;
- guardar la fuente legible para poder pedir cambios al LLM sin empezar de
  cero.

## Relación con JavaScript y Rust

JavaScript-like puede seguir siendo una fuente legible para programadores y
para el simulador. Rust encaja para firmware y VM por seguridad y control.
Pero el usuario final no necesita ver ninguno de los dos: habla, el LLM
genera, el validador comprueba, el simulador prueba y el maestro ejecuta
bytecode.
