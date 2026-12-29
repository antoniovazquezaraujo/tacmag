# Peso y mecánica: estimaciones y límites

Estimaciones orientativas para discutir diseño antes del prototipo.
No son datos de componentes reales: cada cifra lleva sus supuestos y
habrá que pesar piezas y medir imanes/contactos de verdad.

Modelo de referencia: `cad/tacmag.scad` (píxel 20×20 mm; esclavo 7 mm
de grosor, maestro 10 mm, batería 12 mm, sonido 10 mm; 2 imanes de
Ø4×2 mm y 5 contactos por lado).

## Supuestos de materiales

| Material | Densidad usada | Notas |
| --- | ---: | --- |
| Carcasa PLA/PETG impreso | 1,2 g/cm³ | Con relleno parcial pesaría menos; inyectado ABS/PC parecido |
| PCB FR4 | 1,85 g/cm³ | Placa de 1 mm |
| Imanes NdFeB | 7,5 g/cm³ | 8 imanes Ø4×2 mm por pieza ≈ 1,5 g |
| Difusor acrílico/PC | 1,2 g/cm³ | Lámina de 1 mm |
| Batería LiPo | — | Celda plana 16×14×6 mm ≈ 400–600 mAh, unos 8–11 g |
| Altavoz mini Ø13 mm | — | Unos 3–5 g según modelo |

## Peso estimado por pieza

Desglose orientativo de un esclavo:

| Parte | Peso |
| --- | ---: |
| Carcasa (paredes, suelo, marco) | 1,2–2,0 g |
| PCB + componentes (MCU, LED, chip táctil, pasivos) | 1,0–1,8 g |
| 8 imanes Ø4×2 mm | ≈1,5 g |
| 20 contactos laterales + muelles/láminas | 0,3–0,8 g |
| Difusor + electrodo capacitivo | 0,3–0,5 g |
| Tornillos/insertos/adhesivo/margen | 0,5–1,5 g |
| **Total esclavo** | **≈5–9 g** |

| Pieza | Peso estimado |
| --- | ---: |
| Píxel esclavo | 5–9 g |
| Píxel USB | 6–10 g |
| Píxel maestro sin batería grande | 8–14 g |
| Módulo batería | 14–20 g |
| Módulo sonido | 9–14 g |
| Conjunto 3×3 (8 esclavos + maestro) | 48–86 g |
| 3×3 + módulo batería | 62–106 g |
| Panel 5×5 (24 esclavos + maestro) | 128–230 g |

Lecturas:

- Los imanes son una fracción importante del peso del esclavo. Reducir
  su tamaño aligera, pero también reduce fuerza de unión.
- La batería manda en el peso total: por eso tiene sentido que sea un
  módulo separable y repartible, no parte de cada píxel.
- Un 3×3 de mano, por debajo de ~100 g con batería, es razonable como
  juguete/objeto de sobremesa. Un 5×5 ya es objeto de mesa o pared, no
  de bolsillo.
- Si el producto final se inyecta y se miniaturiza, los pesos bajarán;
  si se imprime en 3D con paredes gruesas, subirán.

## Fuerza magnética necesaria

Cada interfaz entre dos piezas tiene 2 imanes enfrentados. Referencias
orientativas (a verificar con el imán concreto y midiendo):

- Un imán NdFeB Ø4×2 mm contra acero grueso puede anunciar del orden
  de 0,4–0,9 kg de tracción ideal. Imán contra imán, con carcasa de por
  medio y alineación imperfecta, rinde bastante menos.
- La unión real falla antes por **deslizamiento (cizalla)** y por
  **pelado** (una esquina se abre y la palanca hace el resto) que por
  tracción pura perpendicular.

Objetivos de diseño propuestos para medir en prototipo:

| Magnitud | Objetivo orientativo por interfaz |
| --- | ---: |
| Tracción perpendicular | > 5–10 N (≈0,5–1 kg) |
| Cizalla (deslizar una pieza sobre otra) | > 2–3 N |
| Pelado desde una esquina | Que no se abra con el peso propio en voladizo de 2–3 piezas |

Comprobación rápida: un esclavo de 8 g pesa ≈0,08 N. Incluso una fila
de 5 piezas en voladizo carga la primera interfaz con ≈0,4 N más el
momento de palanca. El problema no es el peso estático, es el uso real:
agarrar la malla por una esquina, sacudidas, niños, caídas y el par que
hace un módulo batería pesado pegado en un extremo.

Si la fuerza no basta, palancas de diseño: imanes más grandes o más
gruesos, imanes más cerca de las esquinas (más brazo contra el pelado),
encaje mecánico ligero (rebaje/labio) que ayude en cizalla sin impedir
separar a mano, o aceptar que las estructuras grandes van apoyadas.

Y al revés: si la unión es demasiado fuerte, separar piezas se vuelve
incómodo y se puede arrancar un difusor o dañar contactos. Hay un punto
dulce que solo se encuentra probando con las manos.

## Ángulos de doblado y contactos

La vista 3D web permite doblar hasta 160°, pero eso es una maqueta
visual, no una promesa física. Con caras laterales planas:

- Al doblar, un borde de la cara se abre y el opuesto se cierra. Los
  contactos del lado que se abre pierden presión enseguida si son
  planos; los pogo pins con 0,5–1 mm de recorrido aguantan algo más.
- Con bisel de ~0,8 mm y cantos redondeados como en el CAD, un doblado
  cómodo y repetible probablemente esté en **20–45° por interfaz** sin
  perder contacto, a medir.
- Una esquina de 90° (cubo, caja) exige otra geometría: bordes
  biselados a 45° tipo bisagra, contactos en arco cerca del eje de
  giro, o piezas esquina específicas. No sale gratis de la tesela plana.
- Plegar 180° (cara contra cara) requeriría bisagra flexible o imanes
  en la cara, otro diseño distinto.

Reglas prácticas para el diseño de contactos:

- Contactos cerca del eje de giro sufren menos desplazamiento.
- Duplicar `+` y `D` (borde `+ D GND D +`) da redundancia si un
  contacto pierde presión al doblar.
- El protocolo debe tolerar microcortes: reintentos, deduplicación y
  redescubrimiento de vecinos ya están previstos en el protocolo v0.
- Imanes cerca de las esquinas estabilizan el ángulo; imanes cerca del
  centro dejan «bailar» la unión.

## Riesgos mecánicos principales

- **Pelado y caída**: estructuras agarradas por una esquina; módulo
  batería pesado en un extremo.
- **Desgaste de contactos**: roce al acoplar/doblar, oxidación,
  suciedad, dedos. Contactos dorados o láminas elásticas a estudiar.
- **Imanes que se salen**: deben ir encajados/pegados con retención
  mecánica, no solo adhesivo; un imán suelto es peligroso si se traga.
- **Polaridad**: el patrón de imanes debe atraer en los 4 giros y no
  crear posiciones «falsas» medio acopladas con contactos cruzados.
- **Cortocircuitos al acoplar torcido**: contactos expuestos que se
  tocan entre sí durante el acople; protección eléctrica y geometría
  que guíe la alineación.
- **Difusor y tacto**: el electrodo capacitivo debe funcionar a través
  del difusor sin falsos toques al agarrar la malla por los bordes.
- **Batería**: celda LiPo en módulo separable = protección mecánica,
  no pincharla con tornillos/imanes, y carga segura.
- **Tolerancias de impresión**: huecos de imán y encajes necesitan
  holguras (en el CAD: 0,15–0,25 mm) y pruebas con la impresora real.

## Qué medir en cuanto haya piezas

1. Peso real por pieza y por conjunto.
2. Fuerza de tracción, cizalla y pelado por interfaz (dinamómetro o
   pesas), en los 4 giros.
3. Ángulo de doblado al que se pierde contacto eléctrico, y si el
   protocolo lo recupera sin reinicios.
4. Ciclos de acople/desacople hasta que un contacto falle.
5. Caída desde altura de mesa: qué se separa, qué se rompe.

## Idea de Antonio: cilindro-imán con pistas (2026-12-29)

Al ver el CAD, Antonio señaló que imanes/contactos planos no giran: al
doblar una pieza sobre otra se abre una cuña y los contactos se sueltan.
Su propuesta: que el borde forme un **cilindro** —un cilindro de imán con
varias **pistas de contacto alrededor**—. Interpretación a modelar:
barril cilíndrico a lo largo de cada borde, con bandas conductoras
anulares separadas axialmente (`+ D GND D +` como anillos), de modo que
dos cilindros tangentes mantengan contacto en la línea de tangencia
mientras giran uno sobre otro. A validar: presión de contacto (el imán
aporta la fuerza), desgaste de pistas, cortos entre anillos, fabricación
del cilindro con pistas aisladas y rango angular útil.

### Macho/hembra por orientación (idea de Antonio)

Norte y oeste macho (cilindro convexo), este y sur hembra (cuna cóncava):
siempre encaja macho con hembra y la orientación de cada píxel queda
fijada (se sabe cuál es "arriba"). Consecuencia a asumir: un píxel girado
90°/180° ya no encaja con vecinos en la misma orientación; todas las
piezas comparten orientación, lo cual ayuda a letras/juegos pero limita
formas 3D. La cuna hembra además da más superficie de contacto que dos
cilindros tangentes.

### Modelo CAD de la bisagra (2026-12-29)

Implementado en `cad/tacmag.scad` sin tocar las variantes anteriores:
`variant = "bisagra"` (ángulo en `hinge_angle`), `"bisagra-0"`,
`"bisagra-45"` y `"bisagra-90"`. Dos píxeles esclavo unidos por el borde
este(hembra)–oeste(macho); cada píxel lleva macho en norte/oeste, hembra
en este/sur y un punto rojo en la esquina noroeste como marca de
orientación. Es maqueta mecánica: sin PCB ni internos.

Geometría asumida (parámetros `hinge_*` en el CAD):

| Parámetro | Valor | Motivo |
| --- | ---: | --- |
| Radio cilindro macho | 2,3 mm | Cabe en el grosor de 7 mm sin sobresalir por la cara luminosa |
| Holgura radial a la cuna | 0,25 mm (cuna r=2,55) | Tolerancia de impresión inicial |
| Altura del eje de giro | 4,6 mm | Cerca de la cara superior: permite cerrar hacia arriba |
| Longitud del cilindro | 18,4 mm | Casi todo el borde de 20 mm, deja las esquinas |
| Pistas anulares | 5 bandas `+ D GND D +`, ancho 2,4 mm (GND 2,88), paso 3,2 mm | Separación axial entre pistas ≈0,8 mm (0,56 junto a GND) |
| Saliente de pista macho | 0,06 mm sobre el núcleo | La pista toca; el núcleo-imán no roza |
| Revestimiento hembra | Media caña por pista, cara interior a 0,01 mm de la pista macho | Contacto visual en el modelo; en real manda la presión magnética |

Detalles que salieron al modelar:

- **Hombro macho aliviado**: sin rebajar la franja superior junto al
  borde macho con un alivio cilíndrico concéntrico (r=2,55), esa franja
  barrería la pieza vecina al cerrar más de ~40°. Con el alivio, la
  sección 2D cierra sin solape de carcasas hasta ~110° (comprobado por
  muestreo numérico de la sección, no renderizado: OpenSCAD no está
  instalado en esta máquina). Objetivo práctico: **0–90°**.
- **Solo cierra en un sentido** (hacia la cara luminosa, como cerrar un
  libro). Doblar al revés choca enseguida con las caras planas: una
  malla que deba doblar en ambos sentidos necesitaría eje centrado y
  menos ángulo, o aceptar esta asimetría como parte del diseño.
- La cuna hembra **abre una ranura en la cara superior** del borde
  este/sur (el eje a 4,6 + r 2,55 supera los 7 mm): el borde hembra no
  tiene labio superior. Hay que ver si eso debilita la carcasa o recoge
  suciedad, y si el difusor debe retranquearse (en el modelo va
  reducido a 14×14 mm para no chocar al cerrar a 90°).
- El macho **sobresale 2,3 mm** del cuadrado nominal 20×20 en los
  bordes norte/oeste del perímetro de la malla; entre piezas encaja en
  la cuna y el paso entre centros sigue siendo 20 mm.
- La cuna entra 2,55 mm desde el borde: llega a 7,45 mm del centro,
  así que la PCB actual de 16,8 mm (semilado 8,4) **chocaría** en los
  bordes este/sur. Habrá que estrecharla, recortarle las esquinas o
  bajarla de cota.
- **Esquinas sin resolver**: los cilindros norte/oeste se cruzan en la
  esquina noroeste y las cunas este/sur se cortan en la sureste; en el
  modelo se solapan sin más. Al cerrar a 90°, los bordes perpendiculares
  de ambas piezas (p. ej. los dos cilindros norte) pueden interferir en
  las esquinas. Es el siguiente problema geométrico.
- Peso: un núcleo-imán macizo de r≈1,8 mm × 18,4 mm pesaría ~1,4 g por
  borde macho (~2,8 g por pieza, frente a ~1,5 g de los 8 imanes
  Ø4×2 actuales), más el inserto ferromagnético o imán de la cuna.
  Probablemente el núcleo sea un tubo o segmentos, no macizo.

A validar físicamente antes de darlo por bueno:

1. Presión de contacto real: ¿la atracción macho–cuna aprieta las
   pistas lo bastante en todo el rango 0–90°, también con la malla en
   vertical o boca abajo? ¿Hace falta muelle/lámina elástica en la cuna?
2. Resistencia de contacto y microcortes al girar despacio y con
   vibración; desgaste de pistas tras cientos de ciclos de giro.
3. Cortos entre pistas vecinas al acoplar torcido o con suciedad
   metálica en la ranura de la cuna.
4. Fabricación del cilindro con pistas aisladas: segmentos metálicos
   alternos con separadores, tubo con anillos prensados, o pista
   depositada; y cómo se conecta cada pista a la PCB.
5. Polaridad: el imán del macho debe atraer la cuna sin crear una
   posición de equilibrio torcida; qué pasa si se intenta macho-macho.
6. Fuerza de separación y pelado con esta geometría frente a los
   objetivos de la tabla de fuerza magnética.
7. Holgura real necesaria según impresora/proceso (0,25 mm es un
   punto de partida) y si la holgura se nota como «baile» de la unión.

## Decisión de Antonio: primero rígido, luego bisagra (2026-12-29)

El giro no es lo importante: normalmente serán pantallas planas. Primero
una versión macho/hembra **sin giro**, con píxeles pegados y pocos huecos
entre luces, para probar la idea y el prototipo. Cuando funcione, una
segunda versión con bisagras que giren 90° en ambos sentidos (uso
especial, p. ej. pulsera). Alternativa comentada para el giro bidireccional:
píxel más ancho (paso mayor, marco entre pantalla y cilindros), a costa de
huecos visibles.

### Modelo CAD rígido sin giro (2026-12-29)

Implementado en `cad/tacmag.scad` sin tocar las variantes anteriores ni
la bisagra: `variant = "rigido"` (dos píxeles pegados) y
`variant = "rigido-3x3"` (malla 3×3 sin huecos, centro tintado como
maestro con el mismo grosor). Macho norte/oeste, hembra este/sur, punto
rojo en la esquina noroeste. Es maqueta mecánica: sin PCB ni internos.

Geometría asumida (parámetros `rigid_*` en el CAD):

| Parámetro | Valor | Motivo |
| --- | ---: | --- |
| Paso entre centros | 20 mm | Caras planas pegadas, sin el `gap` visual de 0,6 |
| Difusor | 15,5×15,5 mm | Completo: hueco entre luces 4,5 mm (bisagra: 14 mm, hueco 6) |
| Nervio macho | 14 mm largo × 3 mm alto, sobresale 1,3 mm | Guía y alinea sin eje de giro |
| Ranura hembra | 1,6 mm profunda, holgura 0,2 mm por lado | El nervio entra sin tocar fondo: mandan las caras |
| Contactos | 5 pads `+ D GND D +`, ancho 1,8 mm (GND 2,16), paso 2,6 mm | En la punta del nervio contra pistas del fondo, tocándose en el modelo |
| Imanes macho | 2 por borde macho, Ø3×2 mm a ras de cara, a ±8 mm | 4 imanes por píxel (norte+oeste), no 8 |
| Hembra | Chapa de acero en el fondo + placas Ø3,4 mm a ras | Sin imán: el macho tira del acero |

Comparación rígido vs bisagra:

- **Rígido**: pantalla plana de verdad, píxeles pegados, difusor mayor,
  sin ranura abierta en la cara superior, sin alivios, imanes pequeños
  y estándar. No dobla: separar es tirar en perpendicular (o deslizar).
  Es la versión para probar electrónica, contactos, tacto y aplicaciones.
- **Bisagra**: dobla 0–90° en un sentido, pero exige cilindro-imán con
  pistas anulares (fabricación a medida), difusor reducido, ranura en la
  cara hembra, esquinas sin resolver y más peso. Queda para una segunda
  versión de uso especial (pulsera, esquinas), idealmente girando en
  ambos sentidos.
- En ambas, la orientación es fija (macho norte/oeste): la interfaz
  eléctrica `+ D GND D +` y el protocolo no cambian entre versiones, así
  que lo probado en rígido debería trasladarse a la bisagra.
- Perímetro: en rígido sobresale el nervio 1,3 mm en norte/oeste y la
  ranura queda vista en este/sur; en bisagra sobresale el cilindro
  2,3 mm. Si molesta, tapas de borde ciegas son una pieza más a diseñar.

A validar físicamente: fuerza imán Ø3 contra placa de acero (¿basta
para presión de contacto y pelado?), si el nervio guía sin atascarse con
holgura 0,2, desgaste de pads al acoplar en perpendicular, y si separar
a mano es cómodo sin arrancar difusores.
