> **Documento vigente de detalle** (2026-12-31). La especificación normativa y corta es [especificacion.md](especificacion.md); si hay conflicto, manda la especificación y el registro en [../decisiones.md](../decisiones.md).

# Peso y mecánica: estimaciones y límites

Estimaciones orientativas para discutir diseño antes del prototipo.
No son datos de componentes reales: cada cifra lleva sus supuestos y
habrá que pesar piezas y medir imanes/contactos de verdad.

## Modelo vigente

Cada celda ocupa **25 × 25 × 10 mm**, con paso de 25 mm entre centros.
El [CAD](../../cad/README.md) toma la base como Z = 0. La lengüeta y las
puntas sobresalen del cuerpo. El [plano](../../3d/mecanismo.pdf) muestra
ambos alzados y el corte óptico. Una malla de 3 × 3 ocupa 75 × 75 mm
más los salientes libres. Las uniones antiguas de 20 mm son incompatibles.

Solo el maestro lleva la [«L»](../../3d/orientacion.jpg) en el marco noroeste.
Cada brazo mide 2,2 mm entre centros. El surco de 0,50 mm de ancho y
0,15 de profundidad deja 1,20 mm sobre el bolsillo norte.

### Distribución interior

| Z desde la base (mm) | Elemento y reserva |
|---|---|
| 0–0,80 | Suelo y tres avellanados M1,6. Pared lateral nominal de 1 mm. |
| 0,80–2,50 | Bajo la placa. El CH32 de 7 × 7 × 1,4 deja 0,30 mm al suelo y el RP2354A de 7 × 7 × 0,9 deja 0,80 mm. |
| 2,50–4,10 | PCB de 18,4 × 18,4 × 1,6. El borde queda a 0,30 mm del imán y a 1 mm del extremo interior del barril. Solo la pasarela lleva vaciado sur para el USB-C. |
| 4,10–5,70 | LED central de 5 × 5 × 1,6 y regulador al este. El maestro lleva TTP223 y cristal al norte. |
| 5,70–8,85 | Cámara de mezcla de 3,15 mm hasta el plano del electrodo. |
| 8,85–9,00 | Anillo de 0,15 mm, diámetros exterior e interior de 18 y 16 mm. |
| 9,00–10,00 | Difusor opal plano de 20 × 20 × 1, radio 2. Cuatro apoyos de 0,70 mm de solape y juego perimetral de 0,20 mm por lado. |

Los dos píxeles llevan el MCU centrado debajo del LED. En la
[pasarela](usb.md), el MCU está desplazado para liberar el conector
de 8,94 × 7,40 × 3,26 mm entre Z = 2,47 y 5,73. El cable de referencia
deja 1,10 mm sobre la mesa con la tapa arriba y 2,90 mm al voltear.

### Interfaz y tolerancias

- Dos imanes de 4 × 3 × 3 por cara macho y dos placas de acero de
  3,6 × 3,2 × 0,8 por hembra, enfrentados a ±8,90 mm del centro.
  Oeste y este a Z = 3, norte y sur a Z = 7. Bolsillos con juegos
  transversales de 0,15 y 0,10 respectivamente. Quedan al menos
  0,60 mm entre niveles y 0,35 entre bolsillo norte y opal.
- Guía de 12 mm, saliente de 1,20 y ranura pasante de 12,60 × 1,90.
  Juego lateral de 0,30 por lado, boca ensanchada 0,40 por lado en
  los últimos 1,20 de cada extremo. Entre el vaciado del difusor y
  el fondo de la ranura quedan **0,40 mm**. Revisar esta pared y los
  apoyos con el proceso de fabricación elegido.
- Fila `+ GND D GND +` a Z = 5, paso 2,30. Punta Ø0,70 a 1,75 libre.
  Pad a 1,40. Compresión de 0,35 asentada y 0,45 al salir del hueco,
  con carrera de 0,70. El hueco de 1,40 deja solo 0,05 por lado al
  agotar el juego lateral. Medir tolerancias acumuladas y desgaste.
- El volteo USB transforma Z en 10 − Z. El paso eléctrico, el raíl
  de 5 V y el protocolo v0 se conservan. Volver a medir resistencia de
  pista, caída por salto y calentamiento con el trazado definitivo.

### Cámara óptica

El objetivo es reducir el punto central y las sombras de las esquinas.
La luz recorre 3,30 mm hasta la cara interior del opal y unos 14 mm
en planta hacia la esquina teórica. El LED central puede dejar una
mancha brillante. El anillo, el regulador y el marco pueden proyectar
sombras. La imagen del visor es ilustrativa.

1. Probar opal de 1 mm y paredes blancas difusoras. Medir también sin
   revestimiento para aislar su efecto.
2. Comparar con `second_diffuser=true` en OpenSCAD o **Interior → Segunda
   capa experimental** en el visor. La lámina de 18 × 18 × 0,30 ocupa
   Z = 7,35–7,65. Quedan 1,65 hasta el LED y 1,20 hasta el anillo.
   Evaluar pérdida de brillo, fijación, tolerancias y sensibilidad táctil.
3. Si persiste el punto central, probar una guía con entrada central,
   reflector y extracción de luz creciente hacia el borde. Requiere
   diseñar el acoplador y medir la distribución. Una placa transparente
   lisa por sí sola no garantiza el reparto.

La ventana cubre aproximadamente el **64 %** de la cara antes de redondear
las esquinas. Para iluminar hasta el borde de los 25 mm habría que ensayar
una tapa que cubra el marco, manteniendo libres las ranuras y visible la
marca. Esa variante queda abierta. Como referencia para comparar distancias
y difusión, ver la [nota de Luminit](https://www.luminitco.com/sites/default/files/AppNote1_Hotspots_6_4_12_lo.pdf).

Medir con exposición y corriente fijas en una retícula de 5 × 5 sobre
la ventana, incluyendo puntos a 1 mm del borde. Registrar luminancia
mínima, media y máxima, mínimo/máximo, color y consumo para blanco y
cada primario. Repetir con píxeles vecinos apagados y encendidos, y
medir falsos toques. No hay resultados fotométricos todavía.

### Batería local del maestro

**Pendiente de validación.** El maestro actual sigue alimentándose por
la malla. El único uso propuesto es mantener su propio píxel cuando esté
físicamente aislado. No se reserva una celda en el CAD ni se modifica el
circuito, el firmware o el presupuesto de corriente de la malla.

Hay 1,70 mm brutos bajo la PCB, solo 0,80 bajo el MCU y una franja
lateral de 5,70 mm entre el cuerpo del MCU y el borde de la placa,
interrumpida por tornillos. Como contraste, la recargable ML-621 de
[Panasonic, pág. 73](https://eu.industrial.panasonic.com/sites/default/pidseu/files/downloads/files/panasonic_lithium-handbook-2020_interactive.pdf#page=73)
mide Ø6,8 × 2,1 mm. Excede la altura libre en 0,40 mm incluso antes de
terminales y aislamiento. Es una referencia dimensional, no una selección
para alimentar el LED. Elevar la placa 0,40 mm reduciría la cámara a
2,75 mm y aún faltaría margen. Estudiar otra celda y una PCB con vaciado
específico solo tras medir consumo y picos del maestro.

Una futura rama local necesitaría protección, carga controlada y bloqueo
de corriente inversa hacia los contactos de 5 V y VBUS. Las cuatro D deben
quedar aisladas también con vecinos apagados (ver [protección de E/S de
TI](https://www.ti.com/document-viewer/lit/html/SSZT245)). La ausencia de
tráfico o tensión no distingue un maestro suelto de una malla apagada.
Hace falta detección física de acople y desconexión por defecto ante duda,
independiente de Lua. Ensayar un vecino sin energía en cada borde,
contactos parciales y transiciones de alimentación. Comprobar fugas en
cada vía, temperatura, carga, autonomía y apagado por descarga antes
de aceptar la opción. No anunciar la celda como fuente de la red.

### Alcance de las verificaciones

En el formato de 25 mm pasaron las 36 sondas de OpenSCAD. Las tres
placas dieron cero solapes entre envolventes. Los cuatro acoples USB,
el módulo doble y las posiciones del centro dieron 0 mm³ de intersección.
Los dos controles detectaron 0,999175 mm³ al bajar el difusor y
0,014262 mm³ al subir sin retraer la punta. Para reproducir las medidas
ejecutar `python3 cad/actual/analisis_mecanica.py --strict`.

OpenSCAD comprueba las cajas nominales, los cuatro lados USB, la
retirada del cable, un módulo 2×1 con seis vecinos y la extracción de
un maestro entre cuatro vecinos a 0, 0,50, 5 y 10,10 mm. Son posiciones
discretas con retracción impuesta. Los controles positivos fuerzan
choques al bajar la tapa y al omitir la retracción. Falta medir rozamiento,
fuerza magnética, agarre, masa y retención de imanes y tapa. Revisar
patillas, pistas, soldaduras, anclajes de PCB, protección eléctrica y
cables reales. El ajuste de la envolvente externa no valida una batería
2×1 ni la electrónica de los demás accesorios.

## Historial de prototipos y estimaciones

**Las secciones siguientes documentan diseños previos.** Los cálculos de
peso, fuerza y tolerancias se conservan con sus medidas originales.
Las alturas de 7 y 10 mm y los imanes cilíndricos corresponden a esas
versiones. Para fabricar o revisar el diseño usar las cotas del apartado
[Modelo vigente](#modelo-vigente).

Maqueta inicial (píxel 20×20 mm; esclavo 7 mm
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
- Duplicar `+` y `GND` (borde `+ GND D GND +`) da redundancia si un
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
anulares separadas axialmente (`+ GND D GND +` como anillos), de modo que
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

Implementado en `cad/actual/ (esclavo.scad, maestro.scad, extraccion.scad, comun.scad)` sin tocar las variantes anteriores:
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
| Pistas anulares | 5 bandas `+ GND D GND +`, ancho 2,4 mm (GND 2,88), paso 3,2 mm | Separación axial entre pistas ≈0,8 mm (0,56 junto a GND) |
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

Implementado en `cad/actual/ (esclavo.scad, maestro.scad, extraccion.scad, comun.scad)` sin tocar las variantes anteriores ni
la bisagra: `variant = "rigido"` (dos píxeles pegados) y
`variant = "rigido-3x3"` (malla 3×3 sin huecos, centro tintado como
maestro con el mismo grosor). Macho norte/oeste, hembra este/sur, punto
rojo en la esquina noroeste. Es maqueta mecánica: sin PCB ni internos.

Geometría asumida (parámetros `rigid_*` en el CAD):

| Parámetro | Valor | Motivo |
| --- | ---: | --- |
| Paso entre centros | 20 mm | Caras planas pegadas (`rigid_face_gap = 0`), sin el `gap` visual de 0,6 |
| Difusor | 15,5×15,5 mm | Completo: hueco entre luces 4,5 mm (bisagra: 14 mm, hueco 6) |
| Esquina del píxel rígido | r = 1,2 mm | Cara plana hasta ±8,8 mm (antes r = 2,2, ±7,8: imán/acero asomaban ~1 mm por la esquina) |
| Nervio macho | 11,6 mm largo × 3 mm alto, sobresale 1,2 mm, chaflán 0,4×45° en la punta | Guía y alinea sin eje de giro; acortado desde 14 mm para dejar sitio a imán/acero fuera de su paso |
| Ranura hembra | 1,9 mm profunda, holgura 0,3 mm por lado, boca abocardada 0,3 (z) / 0,2 (extremos) | El nervio entra sin tocar fondo (punta a 0,7 mm del fondo, 0,3 del yugo): mandan las caras. Holgura de impresión: con error e por pieza queda 0,3−2e (e=0,05→0,2; e=0,1→0,1; e=0,15→0) |
| Contactos | 5 pogo elásticos `+ GND D GND +` en el macho (barril Ø1,1, punta Ø0,7), paso 2,3 mm, contra pads hembra de 1,55 mm (GND 1,86) sobre yugo de acero de 0,4 mm | Compresión explícita: libre sobresale 0,55 de la punta del nervio (alcance 1,75), el pad está a 1,4 tras la cara, compresión nominal **0,35 mm** con caras a 0, recorrido útil máx. 0,70 mm. Con error de stack ±0,15 la compresión queda 0,20–0,50: ni hueco ni fondo. Fuerza a especificar ≤0,25 N/contacto (≤1,25 N/interfaz de empuje separador) |
| Imanes macho | 2 por borde macho, **bloque 4,0×3,0×3,0 mm** (ancho en el borde × alto z × profundidad axial) a ras de cara, a ±7,8 mm, **escalonados en z**: oeste centro z=1,75 (0,25–3,25), norte centro z=5,25 (3,75–6,75) | 4 imanes por píxel (norte+oeste), no 8. El bloque sustituye al cilindro Ø4×3, cuyos cruces en esquina se intersectaban dentro del píxel (ver «Solape de imanes en esquina» abajo); área de cara 12 mm² frente a 12,57 del Ø4 (≈95 %) |
| Hembra | Placas de acero **rectangulares 3,6×3,2×0,8 mm** a ras, centro a 8,1 mm (de 6,3 a 9,9), a la misma z que el imán enfrentado (este bajo, sur alto), + yugo de 0,4 mm en el fondo | Sin imán: el macho tira del acero. El borde interior (6,3) queda fuera del nervio (±5,8) + juego máximo (0,3) con 0,2 mm de margen: no bloquea el cierre. Bolsillos rectangulares: holgura 0,15 (imán) / 0,10 (acero), también escalonados (hueco en z de 0,10 entre bolsillo bajo y alto) |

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
  eléctrica `+ GND D GND +` y el protocolo no cambian entre versiones, así
  que lo probado en rígido debería trasladarse a la bisagra.
- Perímetro: en rígido sobresale el nervio 1,2 mm en norte/oeste (y la
  punta del pogo libre hasta 1,75 mm, expuesta a golpes/cortos) y la
  ranura queda vista en este/sur; en bisagra sobresale el cilindro
  2,3 mm. Si molesta, tapas de borde ciegas son una pieza más a diseñar.

A validar físicamente: fuerza real del bloque 4×3×3 contra la placa
rectangular, si el nervio guía sin atascarse con holgura 0,3,
resistencia/desgaste de los pogo al acoplar en perpendicular, si
separar a mano es cómodo sin arrancar difusores, y el efecto del
escalonado en z (momento y registro, ver «Solape de imanes en esquina» abajo).

### Corrección de la pareja que no cerraba (2026-12-30)

La validación por software encontró que la geometría anterior **no
podía cerrar**: el disco de acero hembra Ø3,4×0,25 a ±8 mm llegaba
hasta 6,3 mm del centro, dentro de la boca de la ranura (±7,2) y del
paso del nervio de 14 mm (±7,0): solape 0,67 mm³/interfaz y choque
cuando aún quedaban 1,3 mm entre caras, sin contacto eléctrico y con
la fuerza magnética al ~11 %. Además los pads planos tenían compresión
nominal cero y la fuerza estimada (2,1–3,7 N/interfaz) quedaba bajo el
objetivo de 5–10 N. La corrección aplicada en `cad/actual/ (esclavo.scad, maestro.scad, extraccion.scad, comun.scad)`
(parámetros `rigid_*`, tabla de arriba) reparte de nuevo el borde:
nervio de 11,6 mm y contactos a paso 2,3 en el centro; imán y acero
fuera del paso del nervio (entonces Ø4×3 contra acero en D
Ø4,2×0,8, después sustituidos por el bloque escalonado de la
sección «Solape de imanes en esquina»); pogo elásticos con
compresión nominal de 0,35 mm y recorrido de 0,70 mm; holgura de
ranura 0,3 mm/lado con chaflán y boca abocardada; esquina r = 1,2 y
punto de orientación a ras (antes resalte de 0,3 mm). El modelo se
dibuja en estado acoplado (pogo ya comprimido 0,35 mm).

Verificación con OpenSCAD real (AppImage en `tools/openscad/`, STL/PNG
en `cad/render/`, sondas en `cad/actual/validacion-mecanica-probes.scad`):

- `rigido` y `rigido-3x3` renderizan con exit 0, `Simple: yes`, sin
  errores de assert (los asserts comprueban que el acero queda fuera
  del nervio+juego y que el stack pogo/pad cierra; cifras de esta
  lista medidas con la geometría Ø4×3/en D de entonces).
- Intersección este–oeste y norte–sur con caras pegadas (paso 20):
  volumen **≈2×10⁻¹⁴ mm³** (cero; solo queda el plano de contacto, de
  grosor 0 en x = 10 mm). Antes: 0,67 mm³. Diagonal y hueco entre
  caras de 0,01 mm: intersección vacía. Es decir, las caras cierran a
  **hueco 0** (el diseñado) sin interferencia, y la punta del pogo toca
  el pad exactamente en ese plano (alcance comprimido 1,40 mm = pad a
  1,40 mm tras la cara).
- Comprobación cruzada de volúmenes STL: píxel 2.725,88 mm³, pareja
  5.451,77 (= 2× píxel), 3×3 24.532,95 (= 9× píxel): solape cero en
  las 12 interfaces internas del 3×3. Bbox 3×3: 61,4×61,4×7,02 mm
  (el 1,4 extra es nervio+pogo del perímetro norte/oeste).
- Poka-yoke intacto: macho–macho solapa 79,8 mm³ a paso 20 (bloquea),
  hembra–hembra cierra sin atracción ni contacto.
- En planta: pads de 1,55 mm a paso 2,3 (separación 0,75; 0,59 junto a
  GND); con el juego lateral máximo de 0,3 mm quedan 0,29 mm antes de
  puentear el pad vecino y la punta del pogo (Ø0,7) sigue sobre su pad
  (0,35+0,3 = 0,65 < 0,775 de semiancho). Juego angular teórico:
  guiñada ≈3,0° y balanceo ≈14° si se fuerza, pero con las caras
  pegadas por los imanes no hay balanceo libre; a medir el «clac» real.

Fuerza magnética reestimada (anclas de catálogo sobre acero grueso,
derating estimado por placa finita/recorte en D/desalineación; el
recorte en D solo quita el 8,3 % del área del imán). La fila del
bloque adoptado se estima escalando la del Ø4×3 por área de cara:
12 mm² (4×3) frente a 12,57 mm² (Ø4), es decir ≈95 %:

| Escenario (interfaz, 2 imanes) | Catálogo/ímán | Estimada en TacMag | Con entrehierro 0,1 mm |
| --- | ---: | ---: | ---: |
| Ø3×2 N42, acero mejorado en D ×0,8 (derating 0,70–0,85) | 2,65 N (0,27 kgf) | 3,7–4,5 N | 3,2–3,9 N |
| Ø3×2 N52 (est. +24 %), acero mejorado | 3,28 N | 4,6–5,6 N | 4,0–4,9 N |
| Ø4×2 N42, placa en D (derating 0,65–0,80) | 3,34 N (0,34 kgf) | 4,3–5,3 N | 3,9–4,9 N |
| Ø4×3 N42, placa en D (anterior, descartado por esquinas) | 5,20 N (0,53 kgf) | 6,8–8,3 N | 6,1–7,5 N |
| Ø4×3 N52 (est.), placa en D | 6,45 N | 8,4–10,3 N | 7,6–9,3 N |
| **Bloque 4×3×3 N42, placa rectangular 3,6×3,2×0,8 (adoptado)** | — (escalado por área, ≈95 % del Ø4×3) | **6,5–7,9 N** | **5,8–7,2 N** (mismo factor de gap) |

Lectura: ni con el acero corregido llega el Ø3×2 al objetivo de
5–10 N (y el Ø4×2 solo roza el mínimo); el salto está en el grosor.
Con el bloque 4×3×3 N42 la interfaz estimada es **6,5–7,9 N**
(5,8–7,2 N con 0,1 mm de entrehierro por recubrimiento/adhesivo,
aplicando el mismo factor de gap estimado para el Ø4×3: 0,95 a
0,05 mm y 0,90 a 0,1 mm), dentro del objetivo de 5–10 N. Es una
estimación por escalado de área, no una medición: la placa va
desplazada 0,3 mm hacia la esquina respecto al centro del imán y
deja su franja interior de 0,5 mm sin acero directamente enfrentado
(solape directo imán-acero 3,5×3,0 = 10,5 mm²), así que el efecto
real de ese desplazamiento hay que medirlo. Descontando el empuje
máximo de los 5 pogo (1,25 N) quedan 5,3–6,7 N de apriete neto.
El pelado y el momento resistente ya no son uniformes: con el
escalonado en z dependen de la orientación de la interfaz (ver
«Solape de imanes en esquina» abajo). Separar a mano en perpendicular
(6,5–7,9 N estimados) sigue siendo cómodo, con el pelado por una
esquina como vía natural. Si la medición real cae en el extremo
bajo, la palanca siguiente es el grado N52 o unir por dentro placas
y yugo como retorno de flujo antes que más imanes. Fuentes de
catálogo: Ø4×3 N42 0,53 kgf y Ø4×2 N42 0,34 kgf
(First4Magnets/AMF Magnets, contra acero grueso); Ø3×2 N42
0,27 kgf ya citado en `validacion-mecanica.md`.

Coste/peso del cambio: imán Ø4×3 = 0,28 g (4/píxel = 1,13 g, frente a
0,42 g con Ø3×2); placa en D = 0,08 g (4 = 0,31 g); yugo de fondo
0,11 g (2 = 0,22 g). Imán+acero por píxel ≈1,66 g frente a ≈0,56 g
antes (**+1,1 g/píxel**; el esclavo rígido estimado pasa de
≈2,9–4,7 g a ≈4,0–5,8 g). Con el bloque adoptado apenas cambia:
bloque 4×3×3 = 0,27 g (4 = 1,08 g) y placa rectangular = 0,07 g
(4 = 0,29 g), unos 0,07 g/píxel menos. En coste, el Ø4×3 en pack
pequeño de catálogo sale a ~0,23 £/ud (pack de 20, 4,62 £) y en
volumen/AliExpress debería quedar en céntimos; la placa es chapa de
0,8 mm troquelada (material despreciable, manda el troquel/corte en
serie corta). El
coste nuevo a vigilar son los pogo: 10 por píxel (2 bordes macho × 5)
a 0,10–0,40 €/ud en cantidad pequeña serían 1–4 €/píxel; una lámina
elástica troquelada en peine (5 dedos por borde, mismo recorrido
0,35/0,70 mm y ≤0,25 N/dedo) sería la alternativa barata en serie.

Lo que esta corrección **no** resuelve (sigue para la carcasa hueca):
el fondo de ranura queda a 8,1 mm del centro y el bolsillo del imán
tiene 3 mm de profundidad, así que ambos rompen la pared de 1,2 mm y
entran en la cavidad (PCB de 16,8 mm incompatible: habrá que
estrecharla a ≲15,4 mm, recortarla o poner bosses). El cruce de
imanes/acero y de sus bolsillos en las esquinas sí queda resuelto
con el bloque escalonado en z de la sección siguiente. La fuerza
real, la holgura imprimible y la resistencia de contacto siguen
exigiendo impresión y medición.

## Solape de imanes en esquina: corregido (2026-12-30)

Otra revisión reportó 23,03 mm³ de solapamiento de imanes. La
verificación anterior de esta sección concluyó que era solo solape
con la carcasa (elementos embutidos en el sólido sin bolsillo) y
que entre piezas el solape era 0. **Eso era incompleto y el dato
reportado era correcto**: la intersección entre piezas a paso 20
sí era 0, pero no se habían aislado los elementos *dentro del
mismo píxel*, y ahí los perpendiculares se cruzaban de verdad.
Con imanes cilíndricos Ø4×3 a ±7,8 mm y z=3,5 en los cuatro
bordes y placas en D Ø4,2×0,8 a la misma cota, medido con
OpenSCAD intersectando los elementos de cada esquina:

| Esquina | Cruce | Volumen de intersección |
| --- | --- | ---: |
| Noroeste | imán oeste × imán norte | **23,026 mm³** |
| Noreste | imán norte × acero este | 3,273 mm³ |
| Suroeste | imán oeste × acero sur | 3,273 mm³ |
| Sureste | acero este × acero sur | 0,854 mm³ |

Es decir, el diseño cilíndrico no era montable tal cual: en la
esquina noroeste los dos imanes ocupaban en gran parte el mismo
sitio. Los bolsillos recortados después tampoco lo resolvían,
porque los propios bolsillos se cruzaban.

### Corrección: bloque escalonado en z

Implementado en `cad/actual/ (esclavo.scad, maestro.scad, extraccion.scad, comun.scad)` (módulos `rigid_magnets_west(z)`,
`rigid_steel_east(z)` y sus bolsillos, agrupados en
`rigid_elements_low()` / `rigid_elements_high()`):

- Imán de **bloque 4,0×3,0×3,0 mm** (ancho en el borde × alto z ×
  profundidad axial), 2 por borde macho a ±7,8 mm, a ras de cara.
  Área de cara 12 mm² frente a 12,57 mm² del Ø4 (≈95 %): fuerza
  de interfaz estimada **6,5–7,9 N** por escalado de la estimación
  del Ø4×3 (tabla de arriba), dentro del objetivo de 5–10 N.
  Estimación, no medición.
- Cotas z **escalonadas por orientación**: oeste (imán) y este
  (acero) bajos, centro z=1,75 (imán 0,25–3,25; acero 0,15–3,35);
  norte (imán) y sur (acero) altos, centro z=5,25 (imán
  3,75–6,75; acero 3,65–6,85). En cada esquina un elemento va
  bajo y el perpendicular alto, con 0,30 mm de hueco en z entre
  elementos.
- Placa de acero **rectangular 3,6×3,2×0,8 mm**, centro a 8,1 mm
  (de 6,3 a 9,9: fuera del paso del nervio ±5,8 + juego 0,3, con
  0,2 mm de margen), a la misma z que el imán al que se enfrenta.
- Bolsillos rectangulares con holgura 0,15 (imán) / 0,10 (acero);
  entre bolsillo bajo y alto quedan 0,10 mm en z en el peor caso
  (acero-acero sureste). Los asserts del CAD comprueban el hueco
  en z de elementos y bolsillos, que el acero no invade el paso
  del nervio y que nada se sale del grosor de 7 mm.

Verificación con OpenSCAD real (AppImage en `tools/openscad/`,
volúmenes STL con `read_stl` de `cad/historia/analisis_mecanica_7mm.py`):

- Sonda nueva `inter-bajos-altos` en
  `cad/actual/validacion-mecanica-probes.scad` (elementos bajos contra
  altos del mismo píxel, las 4 esquinas): **objeto vacío, sin
  archivo STL**, es decir intersección 0. Antes sumaba
  30,426 mm³ entre las cuatro esquinas.
- Las variantes `rigido`, `rigido-extraible`,
  `extraccion-central`, `rigido-extraible-huecos` y
  `extraccion-huecos` renderizan con `Simple: yes`, sin warnings
  ni errores de assert: la extracción con huecos sigue funcionando
  con el bloque escalonado.
- Pareja de huecos asentada a paso 20 (sonda `inter-huecos-ew`,
  ya existente): volumen ≈1,4×10⁻¹⁴ mm³ (solo el plano de contacto,
  de grosor 0); igual en `inter-ew` e `inter-ns` de la variante
  rígida. Solape entre piezas: 0.
- Volúmenes: píxel de huecos 2.720,66 mm³ y pareja 5.441,31 mm³
  (= 2× píxel); 3×3 de huecos con el centro levantado 5 mm:
  24.484,76 mm³ frente a 9× píxel = 24.485,91 mm³. La diferencia
  de −1,15 mm³ es exactamente la retracción de las 30 puntas de
  pogo que salen del detente (30 × π×0,35²×0,10 ≈ 1,15 mm³), no
  solape: el centro sale sin tocar a los vecinos. Y el 3×3 de
  tiras con el centro levantado (`extraccion-central`) da
  24.431,67 mm³ = 9× el píxel extraíble (2.714,63 mm³).

### Riesgos del escalonado: momento y registro en z (a medir)

El escalonado resuelve la geometría, pero la atracción ya no actúa
en el centro del grosor (z=3,5, donde van nervio y contactos),
sino desplazada ±1,75 mm según la orientación. Eso introduce dos
riesgos que el diseño anterior no tenía y que **no están medidos**:

- **Momento de cabeceo por interfaz**: con la fuerza estimada de
  6,5–7,9 N actuando a 1,75 mm del centro, el par es de
  ≈11–14 N·mm por interfaz. En interfaces este-oeste los imanes
  bajos tiran de la parte inferior de las caras (tendencia a
  abrirse por arriba); en norte-sur los altos tiran de la
  superior (tendencia a abrirse por abajo). Un píxel en malla
  recibe ambos pares en ejes perpendiculares: puede cabecear
  hasta que la lengüeta/ranura o las caras hagan tope, con
  huecos en cuña entre caras y escalón entre difusores. El pelado
  magnético puro (sin contar el ataque mecánico de la lengüeta)
  se vuelve anisótropo: pelar desde el borde superior costaría
  del orden de F×1,75/7 ≈ 1,6–2,0 N en una interfaz este-oeste
  frente a F×5,25/7 ≈ 4,9–5,9 N en una norte-sur, y al revés
  pelando desde abajo. A medir: pelado desde arriba y desde abajo
  en ambas orientaciones, hueco entre caras y planitud de
  difusores en malla, y si el cabeceo descarga algún pogo.
- **Registro en z**: el detente magnético que centra en z (clave
  en la versión extraíble, sin labio) ahora centra a cotas
  distintas por orientación, aunque el asiento sigue siendo
  consistente entre vecinos (bajo contra bajo, alto contra alto),
  así que no debería haber escalón sistemático. Lo que no se sabe
  es la rigidez de ese centrado frente a gravedad, fricción de
  lengüeta y el detente de huecos (±0,3 mm de juego): si el
  equilibrio queda desplazado, la planitud objetivo de
  ±0,3–0,5 mm puede no cumplirse, y la fuerza de extracción
  vertical puede diferir de la estimada con imanes centrados.
  A medir: escalón z entre difusores tras insertar/extraer
  repetidamente, y curva fuerza-desplazamiento al levantar el
  centro.
- **Paredes finas de bolsillo**: el bolsillo de acero bajo llega
  a z=0,05 y el alto a z=6,95 (0,05 mm del suelo/techo del
  píxel), y entre bolsillos de esquina quedan 0,10 mm en z. En
  la maqueta maciza no pasa nada, pero en la carcasa hueca eso no
  es una pared imprimible: habrá que decidir si el bolsillo abre
  al suelo/techo y cómo se retiene la placa (adhesivo, tapa,
  inserto). Igual para el imán (bolsillo a 0,10 mm de suelo/techo).

## Extracción de un píxel central (2026-12-30)

Problema detectado por Antonio: en una malla grande, ¿cambiar un píxel
central estropeado obliga a quitar toda una fila o columna? Con la
geometría rígida anterior, **sí, era un problema real**:

- **En vertical bloquea**: la lengüeta macho mide 3 mm de alto
  (z de 2,0 a 5,0) y la ranura hembra tiene labio por arriba y por
  abajo con solo 0,3 mm de holgura por lado. Levantar el píxel central
  perpendicular al plano lo atasca a los 0,3 mm.
- **En el plano también**: deslizar hacia el este extraería la
  lengüeta oeste propia, pero clavaría más la lengüeta oeste del
  vecino este en la ranura este propia; y simétrico en las cuatro
  direcciones. Cada dirección la cierra la lengüeta opuesta.
- **Pelando tampoco de forma fiable**: inclinar el centro hace que las
  esquinas de las cuatro lengüetas/ranuras se acuñen entre sí; solo
  saldría flexionando la malla vecina, con riesgo para contactos y
  difusores. La versión bisagra tiene el mismo problema: la cuna
  hembra está cerrada por abajo, así que el cilindro del vecino no
  puede «hundirse» en la cuna propia al levantar el centro.

### Solución: lengüeta y ranura a toda la altura

La lengüeta macho y la ranura hembra pasan a ocupar **toda la altura**
de la pieza (7 mm en el esclavo), como una cola de milano vista en
planta: el encaje sigue alineando y guiando en el plano, pero ya no
hay labio en z, así que el píxel central **desliza en vertical** y
sale sin tocar a sus vecinos. Implementado en `cad/actual/ (esclavo.scad, maestro.scad, extraccion.scad, comun.scad)` como
variantes `rigido-extraible` (pareja) y `extraccion-central` (3×3 con
el centro levantado `extract_lift` mm, validación visual); las
variantes rígidas anteriores quedan intactas para comparar.

Detalles del diseño extraíble:

- Lengüeta de 11,6 mm de largo × 1,2 mm de saliente × 7 mm de alto,
  con el chaflán de punta como guía de entrada; ranura de 1,9 mm de
  profundidad abierta por arriba y por abajo, con bocas abocardadas
  (+0,4 mm en los últimos 1,2 mm) para insertar a ciegas desde arriba.
- **Pads hembra como tiras verticales a toda la altura**: al extraer,
  la punta de cada pogo recorre su propio pad sin puentear al vecino
  ni tocar el yugo de acero (que también va a toda la altura tras los
  pads). El contacto eléctrico se mantiene los primeros ~3,5 mm de
  levantamiento y luego se abre limpio; el protocolo ya tolera la
  desaparición de un vecino. Aun así, cambiar en caliente debe
  validarse eléctricamente (microcortes al deslizar).
- **Registro en z**: ya no lo da un labio, lo dan los imanes de
  bloque contra las placas rectangulares de acero, que centran en
  z como un detente magnético (a cota baja en interfaces
  este-oeste y alta en norte-sur, ver riesgos del escalonado
  arriba), más el apoyo si la malla va sobre mesa. La planitud
  entre caras vecinas (objetivo ±0,3–0,5 mm) pasa a depender de esa
  fuerza de centrado: a medir en prototipo. En panel vertical, la
  fricción magnética por interfaz (μ·N ≈ 0,3 × 7 N ≈ 2 N) sobra
  frente al peso de una pieza (~0,05 N).
- **Fuerza de extracción estimada**: fricción de 4 interfaces
  (4 × 6,5–7,9 N normales estimados × μ 0,25–0,4 ≈ 6,5–12,6 N)
  más el arrastre de 20 pogo (≤0,25 N axiales cada uno, ≈1–1,5 N
  de fricción): del orden de **8–14 N** tirando en vertical,
  sujetando la malla para
  que no se levante entera. Es fuerza de mano razonable, pero la cara
  superior queda a ras y no hay de dónde agarrar: hace falta una
  vía de agarre (ventosa pequeña sobre el difusor, chaflán perimetral
  superior que deje meter la uña entre piezas, o herramienta de
  extracción). Queda como detalle a diseñar en la carcasa hueca.
- **Precio a pagar**: la ranura abierta recoge más polvo y la lengüeta
  del perímetro se ve a toda la altura; la pared lateral este/sur
  queda reducida a los postes de esquina (la estructura la llevan
  ellos y la pared interior tras el yugo); y el balanceo entre piezas
  baja de ~14° teóricos a ~5° (la lengüeta alta se acuña antes al
  inclinar), lo cual para una pantalla plana es incluso bueno, pero
  hace la malla menos conformable. Separar una pieza del borde pasa
  a ser levantarla en vertical en vez de pelarla.
- Peso/coste: lengüeta y yugo a toda la altura añaden plástico y
  chapa despreciables frente a imanes y pogo; no cambian imanes,
  contactos ni interfaz eléctrica.

Verificación con OpenSCAD real (con el bloque escalonado): la
pareja extraíble y el 3×3 con el centro levantado 5 mm renderizan
sin error, y el volumen del 3×3 es 24.431,67 mm³ = 9× el de un
píxel extraíble (2.714,63 mm³), es decir, solape cero con los
vecinos en esa posición de salida. La misma comprobación con la
geometría anterior (centro levantado solo 1 mm) pierde 23,58 mm³ de
volumen: la lengüeta ya está chocando con el labio de la ranura,
como se esperaba. A validar físicamente: fuerza
real de extracción, registro en z entre caras, desgaste de pads por
el recorrido del pogo y agarre (ventosa/uña/herramienta).

### Huecos hembra en vez de tiras (propuesta de Antonio, 2026-12-30)

Antonio señaló que no hace falta mantener el contacto mientras la
pieza se arrastra al extraerla: bastarían huecos del tamaño de los
conectores macho, de los que estos salieran por presión. Tiene
razón, y además sale mejor que la tira en casi todo. Implementado
como variantes `rigido-extraible-huecos` (pareja) y
`extraccion-huecos` (3×3 con el centro levantado), sin tocar la
variante de tiras, que queda para comparar:

- El pad hembra existe **solo en la posición asentada** (parche de
  2,4 mm de alto, ya no tira a toda la altura).
- Delante va una **placa aislante única** a toda la altura con un
  hueco achaflanado por contacto (1,4 mm de ancho, 1,3 mm de alto
  junto al pad, abierto +0,2 mm por lado hacia el frente). Su
  plano frontal queda 0,10 mm por delante del pad y 0,10 mm por
  detrás de la punta de la lengüeta vecina. La placa real sería
  más gruesa, embutida en el yugo; lo que manda es ese plano.
- Asentada, la punta del pogo entra en el hueco y toca el pad con
  la compresión nominal de siempre (0,35 mm). Al levantar, el
  chaflán superior obliga a la punta a **retraerse por presión**
  0,10 mm más (compresión 0,45 de 0,70 de recorrido) y el
  contacto se abre a los ~0,5 mm de levantamiento, en vez de
  arrastrar sobre el pad los primeros ~3,5 mm como con la tira.
  Al insertar desde arriba pasa lo mismo al revés: la punta
  desliza sobre el aislante y cae en el hueco con un «clac» que
  confirma el asiento y ayuda al registro en z.

Ventajas frente a la tira: menos conductor expuesto (el pad queda
tras la placa, solo se ve por el hueco), menos desgaste del pad
(recorrido de arrastre 0,5 mm frente a 3,5 mm), apertura eléctrica
limpia y temprana al extraer (mejor para cambiar en caliente que
un contacto que se va desvaneciendo), y una sola placa aislante
troquelada/inyectada en vez de cinco tiras alineadas. Entre huecos
quedan 0,5 mm de aislante en el frente (0,9 mm junto al pad): con
juego lateral máximo de 0,3 mm la punta (Ø0,7) no puede puentear
al vecino al salir, igual que con la tira.

Precio y riesgos:

- **Fuerza de extracción algo mayor en el pico**: el chaflán
  (0,2 mm de apertura en 0,10 mm de profundidad) convierte la
  fuerza axial del pogo (~0,15–0,19 N a esa compresión) en
  ~0,14–0,18 N verticales por contacto con fricción; los 20 pogo
  del píxel central suman ~3 N de pico si salen todos a la vez
  (inclinando un poco salen en secuencia y el pico baja). Total
  estimado **10–17 N** frente a 8–14 N con tiras: sigue siendo
  fuerza de mano, y el pico es el «clac» de salida. Si molesta,
  bajar el detente a 0,05 mm lo parte por la mitad.
- **Desgaste concentrado en el chaflán**: cada extracción carga
  el borde del hueco con la punta. Placa en POM/PC y punta
  redondeada; a medir ciclos hasta que el detente se redondee
  (degradaría a placa lisa, no a fallo: el contacto asentado no
  depende del chaflán).
- **Suciedad en el hueco**: un hueco de 1,4×1,3 mm recoge polvo;
  si se rellena, la punta no asienta y ese contacto falla abierto
  (detectable: el vecino no aparece). El chaflán ayuda a expulsar
  al entrar/salir, pero conviene que el hueco no sea ciego en la
  pieza real (drenaje hacia el interior o placa desmontable).
- **Registro en z**: el hueco da ±0,3 mm de juego en z antes de
  que el chaflán empiece a centrar; si los imanes centran dentro
  de ese margen no hay pelea, y si no, el detente añade fuerza de
  centrado a costa de tensión permanente en el chaflán. La
  planitud objetivo (±0,3–0,5 mm) no cambia.
- **Corto al levantar**: menor que con tiras (conductor tras
  aislante), pero el instante de apertura con carga sigue
  existiendo: cambiar en caliente se valida eléctricamente igual.

Verificación con OpenSCAD real (sondas `inter-huecos-*` en
`cad/actual/validacion-mecanica-probes.scad`, con el bloque escalonado):
pareja asentada a paso 20 con intersección ≈1,4×10⁻¹⁴ mm³ (cero;
solo el plano de contacto) y volumen 5.441,31 mm³ = 2× un píxel
(2.720,66 mm³); 3×3 con el centro levantado 5 mm: 24.484,76 mm³
frente a 9× píxel = 24.485,91 mm³, diferencia de −1,15 mm³ que es
la retracción de las 30 puntas de pogo que salen del detente, no
solape (ver «Solape de imanes en esquina»); la intersección de una
interfaz levantada 0,5 mm sin retraer la punta es 0,014 mm³, que
es el material que el chaflán convierte en fuerza de retracción.
