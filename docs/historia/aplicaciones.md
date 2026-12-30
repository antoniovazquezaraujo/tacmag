> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Aplicaciones posibles

## Escala mínima

- Intermitente o señalizador para bicicleta con dos o tres píxeles.
- Avisador luminoso.
- **Avisador/timbre entre dos fragmentos por radio** (propuesta de
  Antonio, 2026-12-30; caso de uso en evaluación, no producto decidido):
  dos fragmentos con módulo radio se sincronizan juntándolos y pulsando
  (clave intercambiada por los contactos, sin PIN) y luego tocar uno
  enciende el otro en otra habitación. Cada extremo sería píxel +
  batería + radio, con un rol mínimo «avisador» en firmware fijo del
  módulo radio, sin maestro ni Lua. Recomendación de protocolo: ESP-NOW
  con escucha por duty-cycle sincronizado; autonomía estimada en espera
  de ~1,4 días con celda realista de ~180 mAh a latencia de timbre
  (periodo 250 ms), ~3 días aceptando ~0,5 s de latencia, y solo horas
  con escucha continua. Detalle completo en `docs/actual/modulos.md`, «Caso de
  uso en evaluación: avisador/timbre entre dos fragmentos».
- Temporizador o metrónomo.
- Botón programable con respuesta luminosa.

## Escala intermedia

- Cartel con letras desplazándose.
- Sistema sencillo de comunicación visual.
- Alarma o indicador de estado.
- Instrumento musical cuya disposición física define notas o controles.
- Adorno reactivo al tacto.

## Escala grande

- Superficie de juego reconfigurable.
- Interfaz tangible para programar reglas tocando píxeles.
- Escultura luminosa tridimensional.
- Panel de información cuya forma se adapta al espacio.
- Instrumento visual y musical construido para una actuación concreta.

## Modelo de programación por explorar

Una aplicación podría describirse mediante reglas comprensibles, por ejemplo:

- Si tocan este píxel, enciende los vecinos en naranja.
- Si se mantiene el toque, propaga una onda.
- Si la malla tiene forma de línea, desplaza letras.
- Si se retira un píxel, reasigna su función al más cercano.

Queda por decidir si las aplicaciones serán programas convencionales, reglas locales distribuidas, bloques visuales o una combinación.
