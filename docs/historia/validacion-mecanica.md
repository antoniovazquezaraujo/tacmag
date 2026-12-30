> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Validación mecánica/CAD (frente 5, 2026-12-30)

Validación por software del diseño rígido macho norte/oeste – hembra
este/sur (`cad/actual/tacmag.scad`, parámetros `rigid_*`), sin comprar nada y
sin imprimir. Resumen: **el CAD renderiza, pero tal cual está la pareja
rígida no puede cerrar** (hallazgo 1), y aunque cerrara, los contactos
planos no tienen compresión garantizada (hallazgo 2). La fuerza
magnética estimada basta para el peso propio y filas cortas en
voladizo, pero queda por debajo del objetivo de 5–10 N/interfaz de
`peso-y-mecanica.md` salvo con placa de acero mejorada e imán N52.

## Cómo se ha hecho

- OpenSCAD no estaba en la máquina: se descargó el AppImage oficial
  2021.01 x86_64 (39 MB) a `tools/openscad/` (sin tocar el sistema;
  SHA-256 `f758528f…0882`, el publicado para ese fichero) y se ejecutó
  con `--appimage-extract-and-run`. Los PNG necesitaron Xvfb +
  `LIBGL_ALWAYS_SOFTWARE=1`.
- Exportados a `cad/render/`: STL y PNG de `rigido`, `rigido-3x3` y
  `explotada`. Log de las 14 variantes en `cad/render/variantes.log`.
- Sondas de intersección en `cad/actual/validacion-mecanica-probes.scad`
  (importa los módulos con `use`, no toca `tacmag.scad`): volumen de
  intersección > 0 = solape real entre piezas, no simple contacto.
- Cálculo numérico en `cad/actual/analisis_mecanica.py` →
  `cad/render/analisis-mecanica.json` (+ `.txt`). Todo se regenera con
  `cad/actual/render-validacion.sh`.

## Qué queda probado por CAD/cálculo

### Render y volúmenes

Las 14 variantes (`esclavo…rigido-3x3`, incluida `bisagra-0/45/90`)
renderizan con exit 0 y sin errores de assert. Solo `radio` (y
`modulos`, que lo contiene) avisa «may not be a valid 2-manifold» /
`Simple: no`; el resto `Simple: yes`.

| Modelo | Bbox (mm) | Volumen STL (mm³) |
| --- | --- | --- |
| Píxel rígido solo (sonda) | 21,4 × 21,4 × 7,32 | 2.754 |
| `rigido` (pareja) | 41,4 × 21,4 × 7,32 | 5.508 |
| `rigido-3x3` | 61,4 × 61,4 × 7,32 | 24.781 |
| `explotada` | 20 × 20 × 27 | 1.621 |
| Carcasa esclavo sola (sonda) | 20 × 20 × 7 | 766 |

Comprobación cruzada: 9 × 2.754 = 24.789; el 3×3 da 24.781, es decir
8 mm³ menos = 12 interfaces internas × 0,67 mm³ de solape por interfaz
(hallazgo 1). La altura 7,32 es el punto rojo de orientación (0,3 mm
sobre el difusor, que ya sobresale 0,02): apilar cara abajo bailará
sobre ese punto.

### Hallazgo 1 (bloqueante): el disco de acero impide cerrar

La placa de acero hembra Ø3,4 mm a ±8 mm del centro llega hasta
y = 6,3 mm, pero la boca de la ranura llega a ±7,2 mm y el nervio
macho a ±7,0 mm: **un segmento del disco (0,9 mm de solape en planta)
queda dentro de la boca de la ranura**, justo donde tienen que pasar
las esquinas del nervio (z 2–5 frente a disco z 1,8–5,2).

Sondas de intersección este–oeste y norte–sur (idénticas):

- Caras pegadas (paso 20): solape **0,67 mm³** por interfaz
  (0,34 mm³ por disco, en x 9,75–10,0).
- Con hueco entre caras de 0,1 / 0,5 / 1,05 mm: el mismo solape.
- Con hueco 1,1 mm: 0,54 mm³. Con hueco **1,3 mm: intersección vacía**.

Es decir, al acoplar, las esquinas del nervio chocan con la cara del
disco cuando aún quedan **1,3 mm entre caras**: los pads quedan a
1,3 mm (sin contacto eléctrico) y el entrehierro imán–acero es 1,3 mm
(fuerza ≈ 11 % de la nominal, ver abajo). No hay desplazamiento lateral
que lo evite (holgura total 0,4 mm < solape 0,9 mm), ni rehundir el
disco: cualquier parte del disco dentro de la huella de la ranura y a
menos de 1,3 mm de la cara bloquea el nervio. La placa tiene que
cambiar de forma o de sitio: p. ej. disco recortado en D (cuerda que no
entre en la ranura), nervio más corto (ojo: los pads exteriores ya
llegan a ±6,1 mm, el nervio de 14 deja solo 0,9 mm de margen por
extremo), o imanes/acero desplazados con otro reparto del borde.

Diagonal (20,20): intersección vacía, sin interferencia entre esquinas
diagonales. Macho–macho (giro 180°): solape 113,7 mm³ a paso 20, o sea
bloquea de verdad (nervio contra nervio, caras a 2,6 mm) — buen
poka-yoke. Hembra–hembra: volumen 0, caras pegadas, sin atracción ni
contacto — también se detecta al tacto, no hay posición falsa con
contactos cruzados.

### Hallazgo 2: contactos sin compresión (stack axial a cero)

Nominalmente los pads se tocan exactamente cuando las caras se tocan:
pad macho llega a 1,4 mm del plano de cara (nervio 1,3 + pad 0,1) y el
pad hembra está rehundido 1,4 mm (fondo 1,6 − chapa 0,1 − pad 0,1).
Compresión nominal **0**. Con errores reales de impresión/montaje de
±0,05–0,2 mm el resultado es binario: o queda hueco entre pads (sin
contacto, o contacto solo en algunos) o los pads mantienen las caras
separadas (entrehierro para los imanes y nervio sin asentar). Además,
si las caras de plástico tocan, la fuerza magnética la absorbe el
plástico y la presión sobre los pads es indeterminada.

Hace falta elasticidad con recorrido: láminas elásticas o pogo pins que
sobresalgan ~0,3–0,5 mm y trabajen comprimidos 0,15–0,3 mm. Presupuesto
de fuerza: 5 contactos × 0,1–0,3 N = 0,5–1,5 N de empuje separador,
asumible frente a 2–5 N magnéticos; pogo pins típicos de 0,5–0,8 N
(2,5–4 N total) ya competirían con los imanes y podrían entreabrir la
unión. Preferible lámina elástica suave o pogo de baja fuerza.

En planta los contactos están bien: pads de 1,8 mm (GND 2,16) a paso
2,6, separación 0,8 mm (0,62 junto a GND). Con el juego lateral máximo
que permite la ranura (±0,2 mm) el solape mínimo pad–pad es 1,6 mm y
queda 0,42 mm de margen antes de puentear el pad vecino: sin cortos por
juego nominal. El riesgo de corto es al acoplar torcido antes de que el
nervio entre en la ranura; los pads hembra están rehundidos 1,4 mm, lo
que ayuda.

### Holguras, guía y tolerancias de impresión

- Nervio 14 × 3 mm en ranura 14,4 × 3,4 × 1,6: holgura 0,2 mm/lado,
  punta a 0,3 mm del fondo (las caras mandan, como se quería).
- Juego angular resultante: guiñada en planta ≈ 1,6°, balanceo hasta
  que el nervio ataca ≈ 8,7°. Se notará como un leve «clac», no como
  baile grande; la atracción magnética lo centra contra una cara.
- Si cada pieza impresa se desvía e, la holgura restante es 0,2 − 2e:
  con e = 0,05 mm quedan 0,1 (entra); e = 0,1 → 0,0 (justo/atasca);
  e = 0,15 → interferencia. En FDM doméstico e = 0,1 mm es optimista
  sin calibrar: **0,2 mm/lado es poco para la primera impresión**;
  probar cupones con 0,2 / 0,3 / 0,4 mm/lado o compensar en el slicer.
- Ni el nervio ni la boca de la ranura tienen chaflán: la entrada es a
  90°, sin autocentrado. Un chaflán de 0,4–0,6 mm × 45° en punta del
  nervio y boca de la ranura facilitaría mucho el acople a ciegas y
  protegería los pads. Hoy el autocentrado lo hacen solo los imanes, y
  llegan tarde (el nervio entra antes de que la atracción sea fuerte).

### Esquinas: imanes y acero asoman

La cara plana llega a ±7,8 mm (esquina r = 2,2); el imán Ø3 a ±8 llega
a 9,5 y el acero Ø3,4 a 9,7. En planta asoman fuera del perfil
redondeado hasta **0,80 mm (imán) y 1,09 mm (acero)** — se ve en el PNG
del 3×3: discos metidos en la muesca de cada esquina. Consecuencias:
bolsillo del imán abierto por la esquina (retención solo por adhesivo;
riesgo si se suelta), aristas expuestas que se enganchan, y en el
perímetro de la malla los discos quedan vistos. Para que no asomen con
r = 2,2 habría que bajar el offset a ≤ 6,3 mm, incompatible con el
nervio de 14. Alternativas: esquina más viva (r ≈ 1,2 deja el acero
asomando solo ~0,1 mm y reduce el hueco en estrella, a costa de
esquinas más afiladas), imanes Ø2,5, o aceptar el disco en la muesca
con retención mecánica diseñada (labio/cover). El hueco en estrella
entre 4 esquinas redondeadas es de 4,15 mm² por unión interior,
visible en el PNG; entre difusores quedan 4,5 mm (paso 20, difusor
15,5), como estaba previsto.

### Interior: la carcasa rígida aún no existe

`rigid_pixel` es una **maqueta maciza** (2.754 mm³; impresa maciza en
PLA serían 3,4 g sin electrónica), sin cavidad ni PCB. No es imprimible
como carcasa: la fase 2 de `prototipo-fisico.md` («imprimir 2 carcasas
rígidas, variant = rigido») necesita antes diseñar la carcasa hueca de
una pieza. Y ojo al hacerlo, con las cotas actuales:

- Fondo de ranura a 8,4 mm del centro = justo el borde de la PCB de
  16,8 mm (semilado 8,4), y la cavidad de la carcasa esclavo llega a
  8,8 mm: la ranura **rompe la pared y entra 0,4 mm en la cavidad**.
  Habrá que estrechar la PCB (≤ 16,0 con margen), recortarla en los
  bordes este/sur, o engrosar localmente (boss) alrededor de la ranura.
- Bolsillo del imán de 2 mm de profundidad frente a pared de 1,2 mm:
  también rompe a la cavidad (0,8 mm). En el diseño simétrico pasa
  igual (imanes Ø4 a ±7,4 asoman por la esquina y atraviesan la pared;
  además en `explotada` el MCU de referencia solapa el LED en
  1,5 × 1,5 × 0,9 mm y los imanes solapan el borde de la PCB: es
  maqueta visual, no stack manufacturable).
- El electrodo capacitivo queda a 1,15 mm del difusor (aire de por
  medio) en el stack de `esclavo`: conviene pegarlo al difusor.

### Fuerza magnética estimada

Ancla de catálogo: un Ø3×2 N42 anuncia 0,27 kgf = **2,65 N** sobre
acero grueso plano (N35: 0,21 kgf = 2,06 N) [1][2]; una ficha N42 da
≈290 g y fuerza de desplazamiento ≈58 g (≈20 % de la tracción) [3].
El N52 del presupuesto rendiría ~24 % más que el N42 si el grado es
real (F ∝ Br²). Pero la hembra del modelo no es acero grueso: es un
disco Ø3,4 × 0,25 mm, apenas mayor que el imán. Una chapa fina satura
y pierde fuerza (regla: acero ≥ D/8 para ~90 %; aquí t/D = 0,083 y
además el disco es finito, reborde 0,2 mm) [4]. Derating estimado
0,40–0,70, a medir. El entrehierro también castiga: con el modelo
F ∝ B(z)² [5], 0,1 mm deja el 87 %, 0,2 mm el 75 %, 0,5 mm el 46 %,
1,3 mm (el bloqueo del hallazgo 1) el ~11 %.

| Escenario (interfaz, 2 imanes) | Tracción | Con gap 0,1 | Con gap 0,2 |
| --- | ---: | ---: | ---: |
| Ideal acero grueso N42 | 5,30 N | 4,62 N | 3,99 N |
| Placa del modelo Ø3,4×0,25 N42 (est.) | 2,12–3,71 N | 1,85–3,23 N | 1,59–2,79 N |
| Placa del modelo, N52 (est.) | 2,63–4,60 N | 2,29–4,01 N | 1,98–3,46 N |
| Placa mejorada Ø5×0,8 o yugo, N52 (est.) | 5,78 N | 5,04 N | 4,35 N |

Lectura: con la placa tal cual, lo probable es **2–4,5 N/interfaz**,
por debajo del objetivo 5–10 N de `peso-y-mecanica.md`. Palancas sin
cambiar el paso: placa más gruesa y mayor (Ø4,5–5 × 0,5–0,8 mm; cabe
si se resuelve el solape con la ranura recortándola en D), o un yugo de
acero que una las dos placas hembra y la chapa del fondo de la ranura
(hoy de 0,1 mm, testimonial), o imán contra imán en la hembra (doble
coste de imanes, y polaridad a cuidar en los 4 bordes).

### Pelado, voladizo, cizalla

Con píxel de ~5 g (0,049 N) e interfaz de 2,12–3,71 N (placa del
modelo, N42):

- Pelado tirando del borde superior (palanca: imanes a z = 3,5, tiro a
  z = 7): **1,06–1,85 N** antes de que abra, sin contar que el nervio
  ataca en la ranura al girar ~9° y añade retención mecánica (y
  también riesgo de partir el nervio si se fuerza).
- Fila horizontal en voladizo, momento en la primera interfaz:
  2 piezas 1,96 N·mm, 3 → 4,41, 4 → 7,85, 5 → 12,26. Momento
  resistente estimado F × 3,5 mm = 7,4–13,0 N·mm. Es decir: **3 piezas
  en voladizo con margen, 4 justas, 5 abren** (en estático; sacudidas
  y agarres reales piden factor 2–3). Un módulo batería de 17 g en el
  extremo de una fila de 2 ya mete 5,49 N·mm: la batería manda, como
  ya decía `peso-y-mecanica.md`.
- Cizalla: aquí el rígido gana al diseño plano. El nervio en la ranura
  da tope mecánico tras 0,2 mm de juego (apoyo lateral 3 × 1,3 mm,
  vertical 14 × 1,3 mm): deslizar ya no depende de la fricción
  magnética (que sola sería ~0,6–1,1 N). El modo de fallo pasa a ser
  tracción/pelado, que es lo que hay que medir.
- Separar a mano: 2–4,5 N en perpendicular es cómodo; si se mejora la
  placa hasta ~5,8 N seguirá siéndolo, y el pelado desde una esquina
  (1–3 N) da la vía de apertura natural.

### Peso

- Imán Ø3×2: 0,106 g; 4 por píxel = 0,42 g (frente a 1,51 g de los
  8 × Ø4×2 del diseño simétrico). Discos de acero: 0,07 g; chapas de
  fondo: 0,07 g. Difusor 15,5 × 15,5 × 1: 0,28 g. PCB 16,8² × 1 FR4:
  0,52 g. Carcasa esclavo del CAD: 766 mm³ = 0,95 g en PLA.
- Presupuesto esclavo rígido: carcasa 0,9–1,3 + PCB/componentes
  0,9–1,5 + imanes/acero/contactos 0,6–0,9 + difusor/electrodo
  0,3–0,4 + tornillos/adhesivo/margen 0,3–0,8 = **≈2,9–4,7 g**
  (antes 5–9 g). Un 3×3 saldría ~27–44 g sin batería: muy por debajo
  de los 48–86 g estimados para el diseño simétrico. El voladizo de
  arriba con 5 g/píxel es, por tanto, conservador.

## Qué exige impresión/medición real (no lo prueba el software)

1. **Fuerza real imán–placa** con el imán y la placa concretos
   (grado real del N52 barato, saturación de la placa fina, gap por
   adhesivo/recubrimiento): dinamómetro o pesas, tracción y pelado,
   en las dos orientaciones de interfaz. Es la cifra con más
   incertidumbre de todo el documento (rango 2,1–4,6 N).
2. **Holgura imprimible** del nervio/ranura en la impresora real
   (cupones 0,2/0,3/0,4 mm/lado) y si el acople a ciegas funciona sin
   chaflanes; desgaste de nervio y pads tras cientos de ciclos.
3. **Presión y resistencia de contacto** con la solución elástica que
   se elija: mΩ por contacto, microcortes al sacudir/agarrar la malla,
   y si el empuje de los muelles entreabre la unión.
4. **Pelado y caída reales**: agarrar un 3×3 por una esquina, fila en
   voladizo con batería en el extremo, caída de mesa. El cálculo es
   estático y con la fuerza magnética estimada.
5. **Retención de imanes** en bolsillo abierto por la esquina y
   seguridad si uno se suelta (imán Ø3 tragable).
6. Tacto capacitivo a través del difusor con la malla agarrada por los
   bordes, y falsos toques al acoplar (eso ya es electrónica, pero la
   geometría manda: electrodo pegado al difusor, no a 1,15 mm).

## Correcciones recomendadas antes de imprimir (orden)

1. Placa de acero que no entre en la ranura (recorte en D o nuevo
   reparto del borde) y, de paso, más gruesa/mayor o con yugo.
2. Contactos elásticos con 0,3–0,5 mm de sobrante y ≤0,3 N/contacto.
3. Chaflanes de entrada en nervio y boca de ranura; holgura a validar
   con cupones (empezar en 0,3 mm/lado si la impresora no está
   calibrada).
4. Carcasa rígida hueca de una pieza (cavidad, bolsillos con retención,
   boss de ranura, PCB estrechada/recortada) — hoy solo hay maqueta
   maciza. Decidir esquina r = 2,2 con discos en la muesca o r menor.
5. Punto de orientación a ras (grabado/pintado), no resalte de 0,3 mm.

## Ficheros generados

- `cad/render/tacmag-{rigido,rigido-3x3,explotada}.{stl,png}`
- `cad/render/variantes.log` (las 14 variantes), `cad/render/probes/`
  (sondas; regenerables, ignoradas en git), `cad/render/analisis-mecanica.{json,txt}`
- `cad/actual/validacion-mecanica-probes.scad`, `cad/actual/analisis_mecanica.py`,
  `cad/actual/render-validacion.sh`
- `tools/openscad/OpenSCAD-2021.01-x86_64.AppImage` (39 MB, ignorado
  en git vía `.gitignore`)

## Fuentes

[1] https://www.magnetexpert.com/product/3mm-dia-x-2mm-thick-n42-neodymium-magnet-027kg-pull-19458
[2] https://www.first4magnets.com/product/3mm-dia-x-2mm-thick-n42-neodymium-magnet-027kg-pull-19458
[3] https://www.magneettikauppa.com/index.php?controller=attachment&id_attachment=47
[4] https://totalelement.com/blogs/about-neodymium-magnets/does-steel-thickness-affect-magnet-strength
[5] https://radialmagnet.com/magnet-pull-force-calculator/
