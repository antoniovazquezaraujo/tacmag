> **Documento vigente de detalle** (2026-12-31). La especificación normativa y corta es [especificacion.md](especificacion.md); si hay conflicto, manda la especificación y el registro en [../decisiones.md](../decisiones.md).

# Preguntas abiertas

## Organización y software

- ¿El programa vive replicado en todos los píxeles, repartido entre ellos o coordinado por un maestro?
- ¿Cómo se elige un coordinador si hay varios maestros o si desaparece el actual?
- ¿Cómo descubre cada píxel un vecino nuevo y por qué arista está conectado?
- ¿Cómo se determina la posición y orientación de cada píxel dentro de la forma completa?
- ¿Qué aplicación se ejecuta cuando se unen dos mallas con programas diferentes?
- ¿Cómo se adapta una aplicación si se retira un píxel durante su ejecución?
- ¿Cómo se cargan, actualizan y versionan las aplicaciones?
- ¿Qué lenguaje o modelo de reglas permite programar sin que cada aplicación sea un firmware distinto?

## Hardware

- ¿Qué microcontrolador encaja mejor en un píxel de aproximadamente 25 × 25 mm manteniendo bajo el coste? ¿Merecerá la pena una versión mini posterior?
- ¿Qué tensión debe recorrer la malla para equilibrar seguridad, caída de tensión y eficiencia?
- ¿Cuánta corriente puede pasar de forma fiable por cada contacto magnético?
- ¿Cuántos píxeles puede alimentar un maestro antes de necesitar otro?
- ¿Cómo se evita un cortocircuito mientras dos píxeles se están uniendo o separando?
- ¿Qué ángulo de flexión puede conseguirse sin perder contacto?
- ¿Cómo se protege la superficie táctil del desgaste y la suciedad?
- ¿Debe cada píxel esclavo tener radio, o basta la comunicación por las aristas?

## Ideas futuras (solo anotadas, no implementadas)

- Módulo presencia: encender al pasar alguien y apagar tras
  inactividad. ¿PIR o mmWave? ¿Consumo, privacidad, orientación?
  Nota en [modulos.md](modulos.md). No implementar hasta decidirlo.

## Producto y prototipo

- ¿Cuál es el prototipo mínimo que demuestra la idea: tres píxeles, nueve o una rejilla mayor?
- ¿Conviene empezar con un simulador antes de diseñar electrónica?
- ¿Qué aplicación inicial muestra mejor el valor de la plataforma?
- ¿El proyecto será abierto, privado o una combinación?
