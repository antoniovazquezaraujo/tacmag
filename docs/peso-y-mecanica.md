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
