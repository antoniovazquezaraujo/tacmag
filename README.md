# <img src="assets/tacmag.svg" width="32" height="32" alt=""> TacMag

> *Tactile + magnetic*: píxeles magnéticos táctiles y programables.

TacMag es una red de bloques LED táctiles de 25 × 25 × 10 mm que se unen
magnéticamente en la forma que quieras: una línea, un panel, una letra o un
objeto. Cada bloque es a la vez un píxel luminoso, una superficie táctil y un
nodo de una red programable, así que las mismas piezas sirven para construir
un intermitente de bicicleta, un panel de letras, un juego, un instrumento o
una lamparita inteligente de un solo píxel.

*In short: TacMag is a set of 25 × 25 × 10 mm magnetic, touch-sensitive LED pixels
that snap together into any shape and form a programmable network. A master
pixel runs Lua applications; slave pixels report touches and show light;
battery, radio and sound are detachable modules. Software prototype
validated, hardware not built yet.*

## Cómo encajan los píxeles

[![Extracción, acople, capas internas e imanes del píxel esclavo](3d/mecanismo.png)](3d/mecanismo.pdf)

Abre [el visor 3D del mecanismo](3d/mecanismo.html) en tu navegador con WebGL 2.
Desde GitHub, descarga el HTML y ábrelo localmente. Las piezas van incluidas
en el archivo y funciona sin conexión. Prueba **Extracción → 0,50 mm** para
ver cómo se retrae el pin al levantar el píxel central. En **Interior** puedes
activar una segunda capa difusora experimental. Consulta las
[cotas y los ensayos pendientes](docs/actual/peso-y-mecanica.md#modelo-vigente).

También puedes [ver o imprimir la lámina en PDF](3d/mecanismo.pdf).

## Estado

**Prototipo de software validado; hardware todavía sin construir.**

- Simulador web funcional, con aplicaciones de ejemplo (Intermitente, Onda
  táctil, Letras, Tres en raya y Un píxel/IntelliLamp).
- Firmware de maestro y esclavo escrito y compilado para sus chips reales
  (RP2354/Pico 2 y CH32V203), sin warnings.
- Validación por software extensa: protocolo y malla con inyección de fallos
  y fuzzing, sandbox Lua con límites, modelo eléctrico y CAD renderizado y
  comprobado en OpenSCAD. Informe en
  [docs/historia/validacion-software.md](docs/historia/validacion-software.md).
- **Pendiente de hardware:** no se ha comprado ni montado nada todavía. El
  tacto tras el difusor, los contactos magnéticos, el consumo real y la
  fuerza de los imanes solo se podrán confirmar con placas reales.

Las cifras de autonomía y consumo que aparecen en la documentación son
estimaciones de modelo, no mediciones.

## Arquitectura

- **Maestro (RP2354):** tiene cuatro bordes de acople, ejecuta la aplicación en
  **Lua** (con sandbox y límites de memoria e instrucciones) y mantiene el
  estado global: forma de la malla, turnos, puntuación, texto. Las
  aplicaciones se escriben contra la API `tacmag` — pensada para que las
  genere un LLM a partir de una descripción en lenguaje natural — y el
  maestro envía órdenes de luz a los píxeles y recibe sus toques.
- **Esclavos (CH32V203):** firmware fijo y común, sin Lua. Detectan el toque
  (TouchKey integrado), encienden su LED RGB, hablan con sus cuatro vecinos
  y reenvían mensajes. Duermen entre eventos para ahorrar batería.
- **Módulos externos** (no ocupan celda de pantalla):
  - **[USB-C reversible](docs/actual/usb.md)**. Alimenta la malla y comunica el
    PC con el maestro a través de cualquier píxel. Prueba los cuatro bordes
    en la pestaña USB-C del [visor](3d/mecanismo.html?vista=4).
  - **Batería:** módulo solo-batería, desmontable; se pueden conectar varias
    a la vez y repartirlas por el perímetro. El formato estándar propuesto
    es **2×1** (50 × 25 × 10 mm, objetivo de 650 mAh por validar), con USB-C de carga y botón táctil de pulsación
    larga para encender/apagar el sistema.
  - **Radio:** Bluetooth/Wi-Fi opcional, para conectar con el móvil u otro
    TacMag.
  - **Sonido:** anuncia su capacidad al maestro; la aplicación lo usa si
    está y sigue sin él si no.
- **Energía:** sin USB ni batería encendida, un fragmento de malla permanece
  apagado: no se enciende ni responde a toques. Un píxel solo ya sirve como
  lamparita/interruptor táctil si es el maestro (con batería si va suelto).
- **Mecánica:** primera versión rígida macho/hembra (norte/oeste macho,
  este/sur hembra, orientación fija) para probar la idea; la versión con
  bisagra que gira 90° vendrá después. Contactos por borde:
  `+ GND D GND +`.

Detalle en la [especificación actual](docs/actual/especificacion.md),
[docs/actual/modulos.md](docs/actual/modulos.md) y
[docs/actual/microcontroladores.md](docs/actual/microcontroladores.md).
Lo superado está archivado en [docs/historia/](docs/historia/) y las
decisiones fechadas en [docs/decisiones.md](docs/decisiones.md).

## Probar el simulador

Sin instalar nada: abre [`simulator/index.html`](simulator/index.html) en el
navegador. Es una aplicación web autocontenida, sin dependencias ni servidor.

En el simulador puedes tocar píxeles, añadir y retirar piezas durante la
ejecución, probar las escenas preparadas (tres píxeles, rejilla 5×5, panel
de letras, tres en raya 3×3, un solo píxel) y ver qué sabe cada píxel. Una
componente sin energía permanece apagada, como en el diseño real.

Descubre [TacMag Studio](simulator/studio/README.md), el editor móvil con Lua
real en WebAssembly y exportación de paquetes, y el [servidor MCP local](mcp/README.md)
para que una IA externa pueda escribir y probar aplicaciones.

Prueba también el [laboratorio de un píxel y un botón](simulator/un-pixel/index.html):
selector luminoso, clic, doble clic y pulsación larga reservada a alimentación.
Es un prototipo de interacción aislado; consulta la [propuesta](docs/actual/interfaz-un-pixel.md).

La [maqueta 3D anterior](docs/historia/maqueta-3d.html) conserva las escenas de módulos y
bisagra. Los modelos vigentes de OpenSCAD están en [cad/actual/](cad/README.md).

Para aprender a programarlo, abre el
[tutorial visual](tutorial/index.html): seis lecciones tocables y un modo
libre, ejecutando Lua de verdad en el navegador (el mismo código que iría
al maestro), con el dedo completo: pulsar, deslizar, soltar y toque largo.

Tests del simulador (con Node):

```bash
node --test simulator/tests/*.test.js
```

## Estructura del repositorio

```text
simulator/   Simulador web, runtime coordinado y ejemplos Lua
tutorial/    Tutorial visual interactivo con Lua real y modo libre
firmware/    Maestro RP2354, esclavo CH32V203, protocolo común,
             emulador de malla en PC, arnés Lua en host y robustez
docs/actual/ Especificación vigente y detalle actual
docs/decisiones.md  Registro fechado de decisiones
docs/historia/      Propuestas superadas e informes fechados
cad/actual/  Modelo OpenSCAD vigente y sondas
cad/historia/       Monolito CAD archivado
3d/          Visor del mecanismo de 25 mm, lámina PDF y vistas previas
assets/      Logotipo y símbolo de TacMag en SVG
sim/         Modelo eléctrico/de potencia ejecutable
scripts/     Verificadores (p. ej. pinmux)
```

Documentos para empezar:

- [Tutorial visual interactivo](tutorial/index.html) (Lua real, modo libre)
- [Tutorial: programar TacMag en Lua](docs/actual/tutorial-api.md)
- [Aplicaciones de ejemplo](docs/actual/aplicaciones-ejemplo.md)
- [Especificación actual](docs/actual/especificacion.md)
- [Decisiones](docs/decisiones.md)
- [Arquitectura v1: maestro Lua y esclavos fijos](docs/actual/arquitectura-v1.md)
- [Módulos: batería, sonido y radio](docs/actual/modulos.md)
- [Protocolo binario v0 entre píxeles](docs/actual/protocolo-v0.md)
- [Validación por software](docs/historia/validacion-software.md)
- [LEDs y consumo](docs/actual/leds.md)
- [Peso y mecánica](docs/actual/peso-y-mecanica.md)
- [Presupuesto del prototipo físico](docs/actual/presupuesto-prototipo.md)
- [Historia (incl. antecedente Boxes 2014)](docs/historia/)

El [logotipo](assets/tacmag-logo.svg) y el [símbolo](assets/tacmag.svg)
están disponibles en SVG con fondo transparente.

## Desarrollo

Flujo en [CONTRIBUTING.md](CONTRIBUTING.md), en resumen:

- `main` es la rama estable y protegida: solo entra por PR desde `develop`.
- `develop` es la rama de integración.
- El trabajo se hace en ramas cortas (`dev/<tema>`, `fix/<problema>`) desde
  `develop` y entra por PR, con los tests en verde y revisión cruzada de
  quien no la escribió.

## Licencia

Copyright © 2026 Antonio Vázquez Araujo.

TacMag usa dos licencias, según el tipo de material:

- **Software y documentación** (firmware, simulador, herramientas y textos):
  [Apache License 2.0](LICENSE).
- **Diseños de hardware** (CAD, carcasas, PCB y demás materiales de diseño
  físico): [CERN Open Hardware Licence Version 2 - Permissive
  (CERN-OHL-P)](LICENSE-HARDWARE).
