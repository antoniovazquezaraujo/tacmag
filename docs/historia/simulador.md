> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Simulador

## Por qué empezar por un simulador

Antes de diseñar electrónica conviene comprobar el problema más original del proyecto: cómo se organiza una malla que cambia mientras ejecuta una aplicación.

El simulador no debe ser solo una animación de luces. Cada píxel virtual debe comportarse como un nodo independiente que solo conoce directamente a sus vecinos y se comunica con ellos mediante mensajes. Así, las decisiones probadas en el simulador podrán trasladarse después al firmware.

## Primera versión (construida)

### Interfaz

- Una superficie donde colocar píxeles en una rejilla.
- Añadir y retirar píxeles durante la ejecución.
- Tocar un píxel para generar un evento táctil.
- Distinguir píxeles esclavos, maestros con batería/Wi-Fi y un píxel alimentado por USB.
- Mostrar conexiones entre vecinos y, opcionalmente, los mensajes que circulan.
- Cargar aplicaciones de ejemplo sin reiniciar la malla.

### Modelo interno

Cada píxel virtual tendría:

- Identificador único.
- Tipo y capacidades.
- Estado luminoso y táctil.
- Cuatro puertos, uno por arista.
- Vecino conocido en cada puerto, si lo hay.
- Una copia o parte del programa y de su estado, según el modelo que se pruebe.
- Una cola de mensajes entrantes y salientes.

Ningún píxel debería consultar directamente el estado global de la malla. La forma completa debe descubrirse propagando información entre vecinos, igual que ocurriría en el hardware.


## Estado real

La primera versión está construida en `simulator/` como aplicación web
autocontenida (HTML/CSS/JS sin dependencias externas). Se abre
`simulator/index.html` directamente en el navegador; las instrucciones están
en `simulator/README.md`.

Lo que incluye hoy:

- Rejilla editable de 20×10 con herramientas para tocar, añadir píxeles
  esclavos, maestros (batería/Wi-Fi) y USB, y retirar píxeles durante la
  ejecución.
- Modelo distribuido en `simulator/model.js`, separado de la interfaz: cada
  nodo solo conoce sus puertos y se comunica con vecinos mediante mensajes
  con retardo. Las coordenadas, la aplicación, las variables compartidas y
  la forma de la malla se aprenden por propagación y gossip entre vecinos,
  no consultando un estado global.
- Cinco aplicaciones de ejemplo: Intermitente (al retirar el central, el
  maestro continúa y el esclavo separado se apaga por falta de energía),
  Onda táctil, Letras desplazándose con texto editable, Tres en raya 3×3 y
  Un píxel (interruptor, respiración, SOS y semáforo en un maestro solo).
- Escenas preparadas, pausa, velocidad, estadísticas de mensajes, registro
  de eventos y panel con lo que sabe el píxel seleccionado.
- Pruebas automatizadas del modelo en `simulator/tests/model.test.js`
  (`node --test tests/model.test.js` desde `simulator/`): descubrimiento de
  vecinos/coordenadas, intermitente de tres a dos, onda con retardo, letras,
  añadir un píxel en caliente, apagado sin energía, tres en raya y un píxel.

Limitaciones actuales: rejilla plana ortogonal (sin flexión ni 3D),
alimentación binaria sin caídas de tensión ni límites de potencia, relojes
sin deriva y gossip como hipótesis sencilla de trabajo. Una componente sin
maestro/USB está apagada: no se enciende, no responde a toques y no envía
mensajes hasta recuperar una fuente de energía.

## Escenarios de prueba iniciales

1. **Intermitente reconfigurable:** tres píxeles parpadean en secuencia; al retirar uno, los dos restantes continúan de forma comprensible.
2. **Onda táctil:** tocar un píxel enciende progresivamente a sus vecinos.
3. **Letras desplazándose:** una línea o superficie de píxeles muestra texto; al cambiar su anchura, la aplicación se adapta.
4. **División de la malla:** una estructura se separa en dos y cada parte decide si continúa, se degrada o se detiene.
5. **Unión de mallas:** dos estructuras con aplicaciones o estados distintos se conectan y negocian qué ejecutar.
6. **Pérdida del maestro:** se retira el píxel con batería/Wi-Fi y se observa qué funciones sobreviven si queda alimentación por otra vía.

## Qué debe demostrar

- Que añadir y retirar píxeles no exige reconfigurar manualmente la aplicación.
- Que la topología puede descubrirse solo con comunicación local.
- Que el programa y su estado no desaparecen al retirar una pieza cualquiera.
- Que las reglas de una aplicación pueden expresarse de forma sencilla.
- Qué información necesita realmente cada píxel y cuántos mensajes genera la red.

## Después del simulador

Con esas respuestas se podrá diseñar el protocolo entre píxeles y, a partir de él, el firmware y la electrónica. El orden propuesto es:

1. Simulador de nodos y topología.
2. Modelo de aplicaciones y reglas.
3. Protocolo de comunicación entre aristas.
4. Prototipo electrónico con pocos píxeles.
5. Diseño mecánico de contactos magnéticos flexibles.
