# TacMag

> *Tactile + magnetic*: píxeles magnéticos táctiles y programables.

Una red flexible de bloques LED táctiles de aproximadamente 2×2 cm que se unen magnéticamente en las formas y tamaños que desee el usuario. Cada bloque es a la vez un píxel luminoso, una superficie táctil y un nodo de una red programable.

La idea no es fabricar un único aparato, sino un pequeño ordenador tangible con el que construir aplicaciones distintas reutilizando las mismas piezas:

- Un intermitente para bicicleta hecho con dos o tres píxeles.
- Un sistema de comunicación con letras desplazándose.
- Una alarma.
- Un instrumento musical.
- Un adorno o superficie luminosa reactiva.
- Juegos e interfaces que cambian según la forma construida.

Tocar un píxel puede encender otro, propagar una señal a los vecinos o ejecutar un programa.

## Estado

Fase de concepto y documentación, con una **primera versión funcional del
simulador** en [`simulator/`](simulator/README.md). Todavía no hay hardware
construido ni decisiones cerradas de implementación.

El simulador es una aplicación web autocontenida (sin dependencias): se abre
`simulator/index.html` en el navegador. Cada píxel virtual es un nodo
independiente que solo se comunica con sus vecinos mediante mensajes. Incluye
rejilla editable, añadir/retirar píxeles durante la ejecución, toques, tipos
esclavo/maestro/USB y cinco aplicaciones de ejemplo: Intermitente, Onda
táctil, Letras desplazándose, Tres en raya y Un píxel. Una componente sin maestro/USB
permanece apagada; en el diseño actual, sin USB ni batería encendida también. El modelo tiene pruebas automatizadas en
`simulator/tests/model.test.js` (`node --test tests/model.test.js` desde
`simulator/`).

## Documentación

- [Concepto](docs/concepto.md)
- [Arquitectura y organización de la red](docs/arquitectura.md)
- [Hardware y contactos](docs/hardware.md)
- [Comunicación eléctrica entre píxeles](docs/comunicacion-electrica.md)
- [Aplicaciones posibles](docs/aplicaciones.md)
- [Preguntas abiertas](docs/preguntas-abiertas.md)
- [Simulador](docs/simulador.md) y [cómo abrirlo](simulator/README.md)
- [Modelo de programación propuesto](docs/programacion.md)
- [Framework para aplicaciones](docs/framework.md)
- [API](docs/api.md) y [propuesta de API pública v0](docs/api-v0.md)
- [Antecedente: Boxes (2014)](docs/antecedente-boxes.md)
- [TacMag v0 — especificación inicial](docs/tacmag-v0.md)
- [Software de cada píxel](docs/software-pixeles.md)
- [Modelo de ejecución: coordinador y píxeles](docs/modelo-ejecucion.md)
- [Bytecode y aplicaciones generadas por LLM](docs/bytecode.md)
- [Arquitectura v1: maestro Lua y esclavos fijos](docs/arquitectura-v1.md)
- [Microcontroladores: ESP32-C3 para maestro y esclavos](docs/microcontroladores.md)
- [Presupuesto del prototipo físico](docs/presupuesto-prototipo.md)
- [Protocolo binario v0 entre píxeles](docs/protocolo-v0.md)
- [Prototipo físico: pines, cableado y plan de pruebas](docs/prototipo-fisico.md)
- [Firmware de nodo ESP32-C3](firmware/README.md)
- [Módulos: píxeles, batería, sonido y radio](docs/modulos.md)
- [Peso y mecánica: estimaciones y límites](docs/peso-y-mecanica.md)
- Vista 3D web interactiva: `3d/index.html` (abrir en el navegador)
- CAD paramétrico inicial: `cad/tacmag.scad` (OpenSCAD; variantes
  esclavo/maestro/USB/batería/sonido/radio, vista explotada, 3×3 y módulos)

## Principios iniciales

1. **La forma es parte del programa.** La aplicación depende de cómo se unen los píxeles, no solo del software cargado.
2. **Reconfiguración en caliente.** Se pueden añadir o retirar píxeles durante la ejecución y la malla debe reorganizarse.
3. **Pocos módulos especiales.** La mayoría de píxeles deben ser finos, sencillos y baratos; batería (externa, solo-batería, varias a la vez, con USB-C de carga y botón táctil de pulsación larga) y radio Bluetooth/Wi-Fi son módulos externos opcionales, no incluidos de fábrica. El maestro va por USB/corriente; sin USB ni batería encendida, apagado.
4. **Sin orientación obligatoria.** Un píxel debería poder conectarse girado sin que el usuario tenga que preocuparse por la polaridad o el orden de los contactos.
5. **Flexibilidad física.** Sería deseable que las uniones mantuvieran el contacto eléctrico permitiendo doblar o plegar la malla.
