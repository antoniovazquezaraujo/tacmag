# TacMag — especificación actual

> **Este es el documento normativo.** Si algo no está aquí o en un
> documento de detalle de esta carpeta (`docs/actual/`), es propuesta
> o historia, no definitivo. Última revisión: **2026-12-31**.
> Decisiones fechadas: [../decisiones.md](../decisiones.md).
> Todo lo superado: [../historia/](../historia/).

## Concepto

Red de píxeles LED táctiles de **2×2 cm** que se unen magnéticamente
en cualquier forma y forman un ordenador tangible programable. Cada
píxel es luz RGB tras difusor + superficie táctil capacitiva + nodo
de red. Debe tener sentido desde **un solo píxel** (lamparita /
interruptor táctil) y crecer añadiendo piezas y módulos. Aplicaciones
típicas: intermitente, panel de letras, juegos, instrumento, alarma,
avisador.

## Arquitectura

- **Maestro**: ejecuta la aplicación en **Lua** (sandbox: sin
  `os`/`io`/`debug`/`load`; límites 192 KB y 20.000
  instrucciones/evento) y mantiene el estado global (forma, turnos,
  puntuación, texto). Envía órdenes de luz/animación, no fotogramas.
  Las apps se escriben contra la API `tacmag`, pensada para que las
  genere un LLM desde lenguaje natural; se conserva el fuente Lua
  legible aunque se instale bytecode.
- **Esclavos**: firmware fijo y común, sin Lua ni estado global.
  Detectan toque, encienden su LED, conocen vecinos y reenvían.
- **Modo local** para efectos que deben sobrevivir a una partición
  (onda táctil, lienzo, intermitente). Cada app declara qué hacer si
  pierde píxeles: seguir, pausar, terminar o degradar.
- Texto: fuente 3×5 en el maestro; centrado vertical siempre y
  horizontal si cabe; desplazamiento solo si no cabe.

## Chips

- **Esclavo: CH32V203C8T6** — TouchKey capacitivo integrado, 4 USART
  (uno por vecino), USB, sin radio. Reloj eco 16 MHz y sueño
  RUN/ECO/DEEP entre eventos.
- **Maestro: RP2354A** — 520 KB RAM, 2 MB flash, USB, PIO para
  vecinos/LED, sin radio y **sin táctil integrado**: tacto por
  software (GPIO+ADC) o TTP223 solo en el maestro, a validar.
- Plan B sin radio si el tacto del maestro falla: STM32U535CE
  (táctil integrado, más caro). ESP32-S3 solo como último recurso:
  la radio no va integrada por defecto. Detalle:
  [microcontroladores.md](microcontroladores.md).

## Módulos (externos, no ocupan celda de pantalla)

- **Batería**: solo-batería, desmontable, varias a la vez repartidas
  por el perímetro. Formato de trabajo **2×1** (celda 802040,
  ~650 mAh); 1×1 mínimo; barra 1×9 solo accesorio. USB-C de carga en
  borde que no acopla. Pulsación larga: apaga/enciende **el sistema**
  conectado; retirar o agotar una no apaga el resto.
- **Radio**: módulo opcional Bluetooth/Wi-Fi; no integrada en píxeles
  ni maestro. Avisador entre dos TacMag: versión limpia = dos
  maestros con batería y radio cada uno.
- **Sonido**: módulo desmontable que anuncia su capacidad; sin él la
  app sigue en silencio (`sound.note` devuelve `false`). Propuesta
  (2026-12-31): micrófono en el mismo módulo para apps reactivas a la
  música, con procesado local y solo magnitudes derivadas
  (nivel/ritmo), sin grabar ni transmitir audio.
- **Presencia**: solo idea futura anotada en [modulos.md](modulos.md);
  no implementada (ni API, ni app, ni módulo).
- **Clip USB de borde**: inyector mínimo (no 2×2) para alimentar
  paneles grandes/largos desde una regleta; varios repartidos,
  ~1 A por clip. Detalle: [modulos.md](modulos.md).

## Energía

- Sin USB ni batería encendida, un fragmento está **completamente
  apagado**: no luce, no responde, no recibe programa. Un píxel solo
  útil es maestro (con batería si va suelto).
- LED de trabajo **WS2812B-V6**: 36 mA en blanco; brillo por defecto
  limitado a 96/255 con techo dinámico según fuentes/contactos.
- Base esclavo estimada ~2 mA dormido; píxel típico ~15,6 mA.
  Autonomía modelo con una 2×1: 3×3 ≈ 2,6 h típico. **Estimaciones,
  no mediciones**; consumo del maestro aún sin medir aparte.
- Paneles grandes: alimentación **distribuida** (baterías o clips),
  nunca una esquina; una 2×1 por ≤25 píxeles a brillo típico.
- Anti-phantom en acople parcial: aislamiento power-off en datos,
  supervisor y guarda de raíl en firmware.

## Mecánica

- Primera versión **rígida sin giro**; bisagra 90° después, uso
  especial. Orientación fija: norte/oeste macho, este/sur hembra.
- **Grosor común 8,0 mm para maestro y esclavos**: plancha plana.
- Contactos por borde **`+ GND D GND +`**, pogo con compresión
  nominal 0,35 mm.
- Imanes solo en bordes macho: bloque 4×3×3 mm **escalonados en z**
  por orientación. Desde la base, centros a 2,25 mm en oeste/este y
  5,75 mm en norte/sur. Las hembras llevan acero a juego y los
  contactos están a 4,00 mm. Fuerza estimada 6,5–7,9 N/interfaz, sin medir.
- El difusor de 1 mm lleva dos rebajes inferiores de 0,40 mm sobre
  los imanes norte. Quedan 0,15 mm de holgura nominal y 0,60 mm de espesor.
- **Extracción vertical** de un píxel central: lengüeta/ranura a toda
  la altura y **huecos hembra** con detente (contacto solo asentado).
- El [CAD vigente](../../cad/README.md) incluye `esclavo.scad`,
  `maestro.scad` y `extraccion.scad`. Detalle en
  [peso-y-mecanica.md](peso-y-mecanica.md).
- Abierto: el USB-C del maestro solo cabe saliendo por una cara de
  acople → maestro perimetral con cable o USB a clip/dock de datos.

## Protocolo

Binario v0 entre vecinos: tramas COBS+CRC-16, 19200 baudios
semidúplex open-drain, ACK salto a salto con reintentos,
deduplicación `(src,seq)`, TTL 128, rutas BFS para órdenes dirigidas,
identidad por UID de fábrica (identidad ≠ posición). Detalle:
[protocolo-v0.md](protocolo-v0.md).

## API y dedo

`on_touch` (pulsar), `on_release(pixel, ms)` (soltar con duración),
`on_long_touch` (600 ms, exige que el esclavo confirme 600 ms de
pulsación: retirar la pieza no lo dispara), `on_shape`, temporizadores,
luz/parpadeo/respiración/patrones, `text`,
`power`/`sound`/`radio`.
Deslizar = pulsar el siguiente sin soltar el anterior. Tutorial:
[tutorial-api.md](tutorial-api.md) y `tutorial/index.html` (Lua real
en el navegador, modo libre). Ejemplos:
[aplicaciones-ejemplo.md](aplicaciones-ejemplo.md).

## Estado

- **Software validado, hardware sin construir ni comprar.**
  Simulador web, tutorial con Lua real, firmware de maestro y
  esclavo compilado para sus chips, emulador de malla y arnés Lua en
  host, robustez con fuzzing, modelo eléctrico y CAD comprobado en
  OpenSCAD (solapes cero en lo vigente).
- Nada de esto prueba tacto tras difusor, contactos reales, consumo,
  fuerza magnética ni extracción: eso solo lo da el prototipo.
  Presupuesto fase 1 preparado (~105–175 € según versión), sin
  comprar: [presupuesto-prototipo.md](presupuesto-prototipo.md).
- Flujo: `main` estable protegida, `develop` integración, ramas
  cortas con PR y tests en verde; Antonio aprueba las fusiones.

## Abierto (no decidido)

USB del maestro (perímetro vs clip de datos) · celda exacta de
batería y CAD 2×1 · CAD del clip USB · radio Bluetooth/Wi-Fi/ambas ·
reloj de pared (`tacmag.time()`) y entropía en el binding C ·
agarre para extracción central · bisagra bidireccional · velocidad
de desplazamiento de letras · formato final de instalación de apps.
