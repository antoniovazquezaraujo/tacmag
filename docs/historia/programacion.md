> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Modelo de programación propuesto

## Idea general

Una aplicación no debería ser un firmware distinto para cada píxel. Todos los píxeles ejecutarían el mismo intérprete y recibirían un paquete de aplicación pequeño, replicado por la malla.

El autor escribiría la aplicación una sola vez. Cada píxel ejecutaría ese mismo programa, pero con datos locales diferentes:

- Su posición relativa dentro de la malla.
- Sus vecinos y las aristas por las que están conectados.
- Si es esclavo, maestro o píxel de alimentación.
- Si está en un borde o en el interior.
- Su estado táctil y luminoso.
- Variables locales y variables compartidas por toda la aplicación.

## Lenguaje

Propuesta en tres niveles:

1. **Bloques visuales** para usuarios no programadores.
2. **Un lenguaje textual sencillo**, parecido a JavaScript o TypeScript, orientado a eventos.
3. **Bytecode compacto** generado a partir de los dos anteriores y ejecutado por una máquina virtual pequeña en cada píxel.

El simulador podría ejecutar directamente el lenguaje textual o el mismo bytecode. El firmware del píxel, escrito probablemente en C, solo necesitaría implementar la máquina virtual, los sensores, la luz y el protocolo entre vecinos.

No se propone ejecutar JavaScript completo en cada píxel esclavo: sería demasiado pesado para un microcontrolador diminuto y barato. Sí podría usarse JavaScript o TypeScript para crear aplicaciones, herramientas y el simulador, compilando después un subconjunto seguro a bytecode.

## Eventos básicos

- `al tocar`
- `al soltar`
- `al mantener`
- `cada cierto tiempo`
- `al conectar un vecino`
- `al retirar un vecino`
- `al recibir un mensaje`
- `al cambiar la forma de la malla`

## Acciones básicas

- Encender el píxel con un color y brillo.
- Apagarlo o atenuarlo.
- Enviar un mensaje a un vecino concreto o a todos los vecinos.
- Difundir un mensaje por la malla.
- Modificar una variable local o compartida.
- Esperar o programar una acción futura.
- Pedir al maestro que emita un sonido, se conecte a la red o realice otra acción que un esclavo no puede hacer.

## Ejemplo 1: intermitente reconfigurable

```text
aplicación Intermitente {
  variable compartida activo = falso
  variable compartida fase = 0

  al tocar cualquier píxel:
    activo = no activo

  cada 450 ms:
    si activo:
      fase = 1 - fase

  luz:
    si activo y paridad == fase:
      encender naranja
    si no:
      apagar
}
```

`paridad` se calcula a partir de la posición relativa del píxel, por ejemplo `(x + y) módulo 2`. En una línea de tres píxeles, los extremos se encienden a la vez y después se enciende el central. Si se retira el central y quedan dos píxeles vecinos, seguirán alternándose sin cambiar el programa.

Tocar cualquier píxel modifica la variable compartida `activo`; el cambio se propaga por la malla.

## Ejemplo 2: onda táctil

```text
aplicación Onda {
  al tocar:
    encender cian durante 300 ms
    enviar a los vecinos "onda" después de 90 ms

  al recibir "onda":
    si mi última onda fue hace más de 1 segundo:
      encender cian durante 300 ms
      enviar a los vecinos "onda" después de 90 ms
}
```

Aquí no hace falta conocer la forma completa. La onda se propaga localmente y se adapta a cualquier estructura, incluidas esquinas y bifurcaciones.

## Ejemplo 3: letras desplazándose

Una aplicación de texto podría contener una fuente pequeña, por ejemplo de 3×5 píxeles. Cada nodo calcularía localmente si debe encenderse usando:

- Su coordenada relativa.
- El instante actual o un contador sincronizado.
- El texto que se desplaza.
- La anchura y altura descubiertas de la malla.

Si se añaden o retiran píxeles, la malla recalcula sus dimensiones y el texto continúa con la nueva anchura.

## Paquete de aplicación

Cada aplicación podría viajar como un paquete con:

- Nombre y versión.
- Número mínimo de píxeles recomendado.
- Capacidades necesarias: tacto, color, sonido, conexión, batería, etc.
- Código compilado a bytecode.
- Recursos pequeños, como fuentes o patrones.
- Valores iniciales y configuración del usuario.

## Problemas por resolver

- Cómo se replican las variables compartidas sin conflictos.
- Cómo se sincroniza el tiempo entre píxeles.
- Cómo se asigna un origen de coordenadas y qué ocurre si desaparece.
- Cómo se evita que una aplicación consuma demasiada memoria, energía o ancho de banda.
- Qué ocurre cuando dos mallas con aplicaciones distintas se unen.
- Cómo se actualiza una aplicación sin dejar unos píxeles con la versión antigua y otros con la nueva.
