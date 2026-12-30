> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Arquitectura y organización de la red

## Problema central

La malla cambia mientras un programa se está ejecutando. Por ejemplo, una aplicación puede empezar con tres píxeles y continuar con dos si el usuario retira uno. También puede conectarse un píxel nuevo en cualquier momento.

El sistema debe resolver:

- Qué elemento lleva o conoce el programa.
- Cómo descubre cada píxel que se le ha conectado otro.
- Cómo sabe qué aplicación debe ejecutarse.
- Cómo se adapta la aplicación cuando cambia la forma.
- Qué ocurre si la malla se divide en dos partes independientes.
- Qué ocurre si dos mallas que ejecutan aplicaciones distintas se unen.

## Hipótesis de trabajo

El programa no debería depender de un único píxel. Una posibilidad es repartirlo o replicarlo por la red, de modo que los píxeles restantes conserven las reglas y el estado necesario cuando se retira una pieza.

Cada arista tendría su propio canal de datos. Así, un píxel puede distinguir un vecino situado a la izquierda de otro situado arriba y reconstruir la topología local. Al conectar un píxel nuevo, ambos extremos intercambiarían identidad, tipo de módulo, capacidades y versión del programa o de las reglas.

Las reglas podrían cargarse o actualizarse desde un teléfono mediante Bluetooth o Wi-Fi a través de un píxel maestro, y después propagarse de vecino en vecino.

## Reconfiguración

Cuando desaparece un vecino, el píxel afectado debe notificar el cambio a la red. La aplicación puede entonces:

- Seguir funcionando con la nueva forma.
- Reasignar funciones a los píxeles restantes.
- Entrar en un estado degradado pero comprensible.
- Detenerse de forma segura si ya no tiene piezas suficientes.

La elección depende de la aplicación. Un intermitente de dos píxeles quizá pueda seguir parpadeando con uno; un cartel de letras necesitaría recalcular su anchura o desplazar el texto de otra manera.
