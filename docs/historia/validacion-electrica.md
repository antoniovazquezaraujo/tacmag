> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Validación eléctrica y de potencia TacMag (software)

Frente 2 de validación software, 2026-12-30. Modelo ejecutable en
`sim/potencia.py` (Python 3, solo stdlib), tablas completas generadas en
`sim/potencia-tablas.md`:

```bash
python3 sim/potencia.py --selftest   # cadena nodal == fórmula analítica, etc.
python3 sim/potencia.py              # todas las tablas en markdown
python3 sim/potencia.py --json       # resultados clave
```

No se ha usado ngspice: no está instalado en la máquina y no se instala
nada en el sistema para esto. En su lugar: análisis nodal lineal de la red
de alimentación (cada píxel = carga de corriente constante, cada borde =
resistencia) y modelo analítico de diodo ESD para la realimentación por
datos. Es suficiente para órdenes de magnitud y límites de diseño; lo que
solo puede cerrar el hardware está listado al final.

Contexto de partida (`docs/historia/comunicacion-electrica.md`, `docs/actual/modulos.md`,
`docs/actual/presupuesto-prototipo.md`, `docs/actual/prototipo-fisico.md`): píxeles de
2×2 cm, borde `+ D GND D +`, rail de 5 V entre piezas, regulador local de
3,3 V, LED WS2812B, ~25 mA/píxel típico y 60 mA+ en blanco máximo,
batería externa de 500–800 mAh (2–3 Wh) por módulo, maestro por USB y
regla de producto: **un fragmento sin energía queda apagado**.

## Resumen ejecutivo

1. **El contacto débil es GND, no `+`.** El borde duplica `+` pero tiene
   un solo GND, así que el contacto de masa lleva toda la corriente del
   borde y aporta 2/3 de su resistencia. Con Rc = 100 mΩ por contacto, un
   borde vale 0,17 Ω de lazo. Cambiar el orden a `+ GND D GND +` (también
   palindrómico, misma simetría al girar) bajaría el lazo a 0,12 Ω
   (−29 % de caída) y partiría la corriente por contacto a la mitad, a
   cambio de perder el segundo contacto D. Es la decisión eléctrica más
   barata disponible y hay que tomarla antes de la PCB; si se mantiene
   `+ D GND D +`, el contacto GND debe ser físicamente más ancho/capaz
   que los demás.
2. **3×3 y 5×5 son viables; 8×8 desde una esquina no.** A 25 mA/píxel y
   Rc = 100 mΩ: 5×5 alimentado desde una esquina deja 4,89 V en el píxel
   lejano (bien) con 0,30 A por el borde más cargado; en blanco máximo
   (75 mA/píxel, 1,88 A totales) baja a 4,66 V con 0,90 A por el contacto
   GND junto a la fuente. Un 8×8 desde una esquina ya viola el límite de
   diseño de 0,5 A/contacto **incluso con el LED apagado** (0,47 A solo
   de consumo base, 0,79 A a régimen típico, 2,36 A en blanco). El 8×8
   exige baterías repartidas: con 4, el borde peor baja a 0,11 A típico /
   0,33 A blanco y Vmin queda en 4,97/4,91 V.
3. **Las cadenas largas caen con el cuadrado de la longitud.** Desde un
   extremo, Rc = 100 mΩ: cadena típica máxima con Vmin ≥ 4,2 V = 19
   píxeles; en blanco, 11. Una cadena 1×16 en blanco colapsa (3,47 V
   teóricos, en la práctica LED apagado/reset). Alimentar por el centro
   duplica con creces el margen.
4. **El límite de brillo lo manda casi siempre la fuente o el contacto
   GND, no la caída de tensión** en mallas 2D (la malla reparte). Ejemplos
   (todos en blanco, Rc = 100 mΩ): 3×3 con USB de 500 mA → brillo ≤ 68 %;
   5×5 con USB 500 mA → ≤ 8 % (el consumo base ya se come 375 de los
   500 mA); 5×5 con cargador 2 A desde esquina → ≤ 44 % por el contacto
   GND; 5×5 con 2 baterías → 100 %; 8×8 con 4 baterías → ≤ 79 % por
   corriente total (cada módulo entregaría 1,20 A en blanco sin límite).
5. **Autonomía: la estimación de `modulos.md` era algo optimista.** Con
   batería de 650 mAh (2,4 Wh nominales, ~1,80 Wh útiles tras DoD 85 % y
   boost 88 %): 3×3 típico ≈ 1,6 h (1,2 h con 500 mAh, 2,0 h con
   800 mAh), 5×5 típico ≈ 0,58 h, 8×8 típico con 4 baterías ≈ 0,90 h.
   Y el consumo base manda: un 8×8 con el LED apagado gasta 0,96 A /
   4,8 W solo en MCU+LDO si cada píxel consume 15 mA en reposo. Sin un
   sleep de verdad (~2 mA/píxel → 0,64 W), la autonomía no escala.
6. **La regla «fragmento sin energía = apagado» está en riesgo por los
   pull-ups de datos.** Un píxel sin alimentación unido por 2 líneas D a
   vecinos encendidos (pull-up 4,7 kΩ + serie 220 Ω, valores actuales)
   ve su rail de 3,3 V levantado a ~2,2 V si su carga en apagado es ligera
   (10 kΩ), y a ~2,6 V si le llegan 8 líneas D (4 bordes × 2). La
   inyección por pin es pequeña y segura (≤0,55 mA), pero 2,2–2,6 V es
   zona de arranque a medias/brownout: puede encenderse «a medias» o
   corromper estado. Subir serie a 1 kΩ y pull-up a 10 kΩ reduce la
   inyección a ≤0,23 mA pero **no** garantiza el apagado (rail aún a
   ~2,4 V con 8 líneas y carga ligera). La solución real es supervisor de
   tensión + brownout que mantenga reset y LED apagado hasta que el rail
   de 5 V sea válido, o aislamiento de datos con protección power-off.
7. **Un corto +/GND al acoplar torcido es un evento de amperios, no de
   miliamperios.** Corriente prospectiva sin límite de fuente: 9–125 A
   según Rc y resistencia de lazo. Lo que lo hace seguro no es el
   contacto, es que la fuente limite rápido: eFuse/límite en cada módulo
   batería y en la salida USB del maestro (≤1 A por módulo propuesto),
   con bloqueo de corriente inversa para que varias fuentes no se peleen
   (ΔV = 100 mV entre dos boosts con lazo de 50 mΩ = 2 A de pelea sin
   diodo ideal). Un polyfuse por píxel solo protege la rama local de ese
   píxel; **no** protege el bus que atraviesa la pieza, porque la
   corriente de un corto lejano no pasa por él.
8. **Calentamiento de contactos: despreciable si Rc ≤ 100 mΩ e I ≤ 0,5 A**
   (≤25 mW, pocos K), **peligroso si un contacto sucio (500 mΩ) lleva
   1 A** (500 mW en un punto de 2×2 cm de plástico: decenas de K, con
   realimentación positiva oxidación→más Rc→más calor). El límite de
   0,5 A/contacto y la limpieza/presión del contacto son la protección.

## Supuestos explícitos

Todo lo que no viene de los documentos citados es supuesto del modelo,
ajustable en la clase `Supuestos` de `sim/potencia.py`:

| Magnitud | Valor | Origen |
|---|---:|---|
| Rail entre piezas | 5,0 V | docs |
| Consumo base por píxel (MCU+LDO+TouchKey+quiescent LED) | 15 mA | docs: MCU 10–20 mA; punto medio |
| LED blanco máximo | 60 mA (3×20) | docs: «60 mA o más» |
| Blanco máximo total por píxel | 75 mA | 15+60; si los 60 mA de docs fueran el total, escalar ×0,8 |
| Típico por píxel | 25 mA | docs (= base + brillo ~17 % en blanco, o un color saturado flojo) |
| Resistencia de contacto Rc | barrido 10 mΩ–1 Ω | pogo dorado limpio ~20–100 mΩ; sucio/mal apoyado, cientos de mΩ |
| Pista por salto | 10 mΩ/rail, 20 mΩ lazo | pista 20 mm×1 mm×35 µm ≈ 10 mΩ |
| Vmin de diseño en el píxel lejano | 4,2 V | WS2812B: por debajo el azul (Vf~3,2 V) pierde margen y el color se corre; 4,0 V = degradado |
| Límite de diseño por contacto | 0,5 A (techo absoluto 1 A) | propuesto; a confirmar con el contacto real |
| Batería | 500/650/800 mAh a 3,7 V, DoD 85 %, boost 88 % | docs + supuestos de uso |
| Límite de salida por módulo batería | 1 A | propuesto (celda 650 mAh: a 5 W y celda a 3,2 V ya da 1,78 A ≈ 2,7 C) |
| Pull-up datos / serie | 4,7 kΩ / 220 Ω por lado | `prototipo-fisico.md` |
| Vf diodo ESD pin→rail | 0,5 V | genérico 0,3–0,7 V |
| Rth contacto→ambiente | 50/100/200 K/W | estimación; solo hardware lo cierra |
| Polyfuse 500 mA, R en frío | 0,3 Ω (rango típico 0,1–0,5) | supuesto a verificar con la pieza elegida |

Modelo de carga: corriente constante por píxel (peor caso; un WS2812B
real consume menos al caer su VDD, así que donde el modelo da tensiones
absurdas —«colapso» en las tablas— la realidad es LED apagado o MCU en
reset, no tensión negativa). Fuentes como nodos a 5,0 V fijos; su límite
de corriente se aplica como restricción aparte. No se modelan transitorios
de PWM del LED ni inductancias: el desplazamiento de masa entre vecinos
se estima en DC (I_borde × Rc_GND).

## El borde: resistencia y la asimetría GND

Lazo de un borde: `R_borde = Rc/2 (+) + Rc (GND) + 0,02 Ω (pistas)`.

| Rc/contacto | 10 mΩ | 50 mΩ | 100 mΩ | 250 mΩ | 500 mΩ | 1 Ω |
|---|---:|---:|---:|---:|---:|---:|
| R_borde `+ D GND D +` | 0,035 Ω | 0,095 Ω | 0,17 Ω | 0,40 Ω | 0,77 Ω | 1,52 Ω |
| R_borde `+ GND D GND +` | 0,03 Ω | 0,07 Ω | 0,12 Ω | 0,27 Ω | 0,52 Ω | 1,02 Ω |

Además el reparto entre los dos `+` nunca es 50/50: con reparto 70/30 y
1 A de borde, el contacto cargado disipa 49 mW frente a 25 mW ideales
(Rc = 100 mΩ); si un `+` no toca (flexión, suciedad), el otro lleva todo
y disipa lo mismo que el GND. La duplicación da redundancia, no el doble
de capacidad garantizada.

Desplazamiento de masa entre vecinos (la referencia de datos se corre):
0,5 A×100 mΩ = 50 mV; 1 A×250 mΩ = 250 mV; 1,6 A×250 mΩ = 400 mV. Con
lógica de 3,3 V open-drain hay margen (~1 V), pero se suma al ruido de
PWM del LED: otra razón para no dejar que un borde pase de ~0,5 A.

## Cadenas 1×N (fuente en un extremo)

La caída hasta el último píxel es `R_borde · I · N(N−1)/2`: cuadrática.
Tensión en el último píxel:

| N | I/píxel | Rc=50mΩ | 100mΩ | 250mΩ | 500mΩ | I borde junto a fuente |
|---:|---|---:|---:|---:|---:|---:|
| 5 | típico 25 mA | 4,98 V | 4,96 V | 4,90 V | 4,81 V | 0,10 A |
| 5 | blanco 75 mA | 4,93 V | 4,87 V | 4,70 V | 4,42 V | 0,30 A |
| 8 | típico | 4,93 V | 4,88 V | 4,72 V | 4,46 V | 0,18 A |
| 8 | blanco | 4,80 V | 4,64 V | 4,17 V | 3,38 V | 0,53 A |
| 16 | típico | 4,71 V | 4,49 V | 3,81 V | 2,69 V | 0,38 A |
| 16 | blanco | 4,14 V | 3,47 V | colapso | colapso | 1,13 A |
| 32 | típico | 3,82 V | 2,89 V | colapso | colapso | 0,78 A |

Longitud máxima con Vmin ≥ 4,2 V desde un extremo: típico 26/19/13
píxeles para Rc = 50/100/250 mΩ; blanco 15/11/7. Ojo: en blanco el
límite práctico llega antes por corriente de contacto (cadena de 11 en
blanco ya mete 0,75 A por el GND junto a la fuente). Alimentar por el
centro o con una batería en cada extremo cambia el problema por completo
(1×16 desde el centro admite brillo 79 % frente a 31 % desde el extremo,
ver tabla de brillo).

## Mallas 3×3 / 5×5 / 8×8

Vmin e corriente del borde más cargado (= corriente del contacto GND de
ese borde; cada contacto `+` lleva la mitad si comparten bien):

| Escenario | I/píxel | I total | Vmin 50mΩ | Vmin 100mΩ | Vmin 250mΩ | I borde máx |
|---|---|---:|---:|---:|---:|---:|
| 3×3 esquina | 25 mA | 0,23 A | 4,98 V | 4,97 V | 4,93 V | 0,10 A |
| 3×3 esquina | 75 mA | 0,67 A | 4,95 V | 4,91 V | 4,80 V | 0,30 A |
| 3×3 centro | 75 mA | 0,67 A | 4,98 V | 4,97 V | 4,93 V | 0,15 A |
| 5×5 esquina | 25 mA | 0,62 A | 4,94 V | 4,89 V | 4,74 V | 0,30 A |
| 5×5 esquina | 75 mA | 1,88 A | 4,81 V | 4,66 V | 4,21 V | 0,90 A |
| 5×5 centro | 75 mA | 1,88 A | 4,94 V | 4,89 V | 4,73 V | 0,45 A |
| 5×5 2 baterías | 75 mA | 1,88 A | 4,93 V | 4,87 V | 4,69 V | 0,43 A |
| 8×8 esquina | 25 mA | 1,60 A | 4,79 V | 4,63 V | 4,14 V | 0,79 A |
| 8×8 esquina | 75 mA | 4,80 A | 4,38 V | 3,89 V | 2,41 V | 2,36 A |
| 8×8 centro | 25 mA | 1,60 A | 4,93 V | 4,87 V | 4,69 V | 0,41 A |
| 8×8 centro | 75 mA | 4,80 A | 4,78 V | 4,60 V | 4,07 V | 1,22 A |
| 8×8 4 baterías | 25 mA | 1,60 A | 4,98 V | 4,97 V | 4,93 V | 0,11 A |
| 8×8 4 baterías | 75 mA | 4,80 A | 4,95 V | 4,91 V | 4,79 V | 0,33 A |

Lecturas:

- La malla 2D es benigna en tensión (muchos caminos en paralelo) y
  exigente en corriente junto a la fuente. El punto caliente eléctrico
  es siempre el borde pegado a la fuente, no el píxel lejano.
- Posición de la fuente: esquina → centro parte la corriente de borde a
  la mitad. La regla de `modulos.md` («una batería por cada 9–16
  píxeles, repartidas») queda validada y cuantificada: 5×5 con 2
  baterías en esquinas opuestas entrega 0,94 A por módulo en blanco
  (justo en el límite propuesto de 1 A); 8×8 con 4 entrega 1,20 A por
  módulo en blanco (hay que limitar brillo a ~79 % o subir el límite del
  módulo, con lo que la celda sufre: ver autonomía).
- Con Rc = 250 mΩ (contactos mediocres/sucios) el 5×5 en blanco desde
  esquina ya roza el límite de tensión (4,21 V) y el 8×8 típico desde
  esquina cae a 4,14 V: la calidad del contacto decide si el diseño
  tiene margen o no. Objetivo de diseño: **Rc ≤ 100 mΩ sostenido tras
  ciclos y suciedad**, medido, no de catálogo.

## Límite global de brillo según fuente

Brillo máximo (escala global, todos los píxeles en blanco = peor caso)
cumpliendo a la vez corriente de fuente, Vmin ≥ 4,2 V e I_GND ≤ 0,5 A,
con Rc = 100 mΩ:

| Escenario | Brillo máx | Limita | I total |
|---|---:|---|---:|
| 3×3, USB 500 mA, esquina | 68 % | fuente | 0,50 A |
| 3×3, 1 batería 1 A, esquina | 100 % | — | 0,67 A |
| 5×5, USB 500 mA, esquina | 8 % | fuente | 0,50 A |
| 5×5, cargador 2 A, esquina | 44 % | contacto GND | 1,04 A |
| 5×5, 1 batería 1 A, esquina | 42 % | fuente | 1,00 A |
| 5×5, 2 baterías, esquinas | 100 % | — | 1,88 A |
| 8×8, cargador 3 A, esquina | 1 % | contacto GND | 1,02 A |
| 8×8, 4 baterías repartidas | 79 % | fuente | 4,00 A |
| 1×16, cargador 2 A, extremo | 31 % | contacto GND | 0,53 A |
| 1×16, cargador 2 A, centro | 79 % | contacto GND | 1,00 A |

Cómo debe aplicarlo el maestro (firmware):

- Presupuesto de corriente conocido por fuentes anunciadas: USB según lo
  negociado/enumerado (0,5/0,9/1,5 A; un cargador «2 A» sin negociar no
  garantiza nada), 1 A por módulo batería, y techo por contacto según
  topología (el maestro conoce la forma: puede estimar la corriente del
  borde peor como en este modelo, o usar la cota simple «ningún borde
  alimenta más de ~13 píxeles a 25 mA / ~7 en blanco sin superar
  0,5 A»... en malla el reparto ayuda, en cadena no).
- Estimar el consumo del frame como `N·15 mA + Σ(R+G+B)/255 · 20 mA` y
  escalar el frame entero si supera el presupuesto. Escalar por suma RGB
  real (no solo brillo global fijo) permite colores saturados a tope y
  solo recorta blancos, que es donde está el problema.
- El consumo base no se puede escalar: en un 5×5 por USB de 500 mA ya son
  375 mA. Si el presupuesto no cubre ni la base, hay que dormir píxeles
  o avisar, no bajar brillo.
- Límite local por píxel además del global (un solo píxel en blanco
  sostenido son 0,38 W en 2×2 cm de plástico).

## Autonomía

Batería de 650 mAh (2,4 Wh nominales, ~1,80 Wh útiles):

| Malla | LED apagado 15 mA/px | Típico 25 mA/px | Blanco 75 mA/px | Baterías |
|---|---:|---:|---:|---:|
| 3×3 (9 px) | 2,67 h | 1,60 h | 0,53 h | 1 |
| 3×3 | 5,33 h | 3,20 h | 1,07 h | 2 |
| 5×5 (25 px) | 0,96 h | 0,58 h | 0,19 h | 1 |
| 5×5 | 1,92 h | 1,15 h | 0,38 h | 2 |
| 5×5 | 3,84 h | 2,30 h | 0,77 h | 4 |
| 8×8 (64 px) | 0,37 h | 0,22 h | 0,07 h | 1 |
| 8×8 | 0,75 h | 0,45 h | 0,15 h | 2 |
| 8×8 | 1,50 h | 0,90 h | 0,30 h | 4 |

Sensibilidad a la celda (1 batería, típico): 3×3 → 1,23/1,60/1,97 h y
5×5 → 0,44/0,58/0,71 h para 500/650/800 mAh. La estimación de
`modulos.md` («~2 h en 3×3, media hora larga en 5×5») solo se cumple con
la celda de 800 mAh; con 650 mAh es 1,6 h y 0,58 h.

Corriente de celda: el boost castiga al final de la descarga. Entregando
3,12 W (5×5 típico) con la celda a 3,2 V, la celda da 1,11 A (1,7 C en
650 mAh); entregando 5 W, 1,78 A (2,7 C): caída de tensión en la celda,
calor y posible disparo de su protección. De ahí el límite propuesto de
1 A de salida por módulo y la regla de repartir baterías.

El elefante: **el consumo base**. 15 mA/píxel en reposo es el 60 % del
consumo típico. Bajar el reposo a ~2 mA/píxel (sleep del MCU entre
latidos, TouchKey en modo de bajo consumo, LED sin quiescent apreciable)
multiplicaría la autonomía en patrones flojos y haría viable el 8×8
portátil. Es probablemente la palanca de autonomía más importante,
por encima del tamaño de celda.

## Calentamiento de contactos

P = I²·Rc en el contacto GND (el peor), ΔT = P·Rth con Rth estimada:

| I_GND | Rc | P | ΔT Rth=50 | ΔT Rth=100 | ΔT Rth=200 K/W |
|---:|---:|---:|---:|---:|---:|
| 0,5 A | 100 mΩ | 25 mW | 1 K | 2 K | 5 K |
| 0,5 A | 250 mΩ | 62 mW | 3 K | 6 K | 12 K |
| 0,5 A | 500 mΩ | 125 mW | 6 K | 12 K | 25 K |
| 1,0 A | 100 mΩ | 100 mW | 5 K | 10 K | 20 K |
| 1,0 A | 250 mΩ | 250 mW | 12 K | 25 K | 50 K |
| 1,0 A | 500 mΩ | 500 mW | 25 K | 50 K | 100 K |
| 1,6 A | 250 mΩ | 640 mW | 32 K | 64 K | 128 K |

Con el límite de 0,5 A/contacto y Rc ≤ 250 mΩ el calentamiento es
asumible incluso con Rth pesimista. El escenario malo es compuesto:
contacto sucio (Rc alto) + borde junto a fuente en malla grande
(I alto) + plástico cerrado. Además Rc sube con la temperatura y la
oxidación: un contacto que empieza a calentar tiende a empeorar. El
propio píxel en blanco sostenido disipa ~0,38 W (LED 0,30 W + LDO
~0,03 W + MCU), que en una caja de 2×2×0,7 cm sin ventilación son
decenas de K internos: límite local de brillo/tiempo en blanco también
por temperatura, no solo por corriente.

## Realimentación por la línea de datos (fragmento sin energía)

Mecanismo: vecino encendido → pull-up 4,7 kΩ a 3,3 V → serie 220 Ω →
contacto D → serie 220 Ω → pin del píxel apagado → diodo ESD del pin a su
rail de 3,3 V apagado. Ese rail solo tiene como carga las fugas y el MCU
intentando arrancar. Si el borde duplica D y ambos contactos están
unidos internamente, cada borde aporta **2 líneas** en paralelo; un
fragmento rodeado por 4 bordes recibe 8.

Tensión a la que queda levantado el rail de 3,3 V apagado e inyección
por pin, según carga equivalente del rail (10 kΩ = dormido/fugas,
1 kΩ = intentando arrancar, 220 Ω = MCU activo ~15 mA):

| Líneas D | Carga rail | V_rail (4,7k/220Ω actual) | I/pin | V_rail (10k/1kΩ propuesto) | I/pin |
|---:|---:|---:|---:|---:|---:|
| 1 | 10 kΩ | 1,85 V | 0,18 mA | 1,27 V | 0,13 mA |
| 2 | 10 kΩ | 2,23 V | 0,11 mA | 1,75 V | 0,09 mA |
| 2 | 1 kΩ | 0,78 V | 0,39 mA | 0,40 V | 0,20 mA |
| 4 | 10 kΩ | 2,48 V | 0,06 mA | 2,15 V | 0,05 mA |
| 4 | 1 kΩ | 1,23 V | 0,31 mA | 0,70 V | 0,17 mA |
| 8 | 10 kΩ | 2,63 V | 0,03 mA | 2,43 V | 0,03 mA |
| 8 | 1 kΩ | 1,70 V | 0,21 mA | 1,12 V | 0,14 mA |
| 8 | 220 Ω | 0,71 V | 0,41 mA | 0,36 V | 0,20 mA |

(Tabla completa en `sim/potencia-tablas.md`. El pull-up propio del píxel
apagado, si cuelga del pin, es un camino en paralelo al diodo ESD de
magnitud parecida; no cambia el orden de magnitud.)

Conclusiones:

- **Daño al pin: improbable.** Inyección ≤0,55 mA/pin con los valores
  actuales (el pull-up limita). Aun así hay que confirmar el límite de
  inyección del CH32V203/RP2354 en su datasheet; genéricamente se
  toleran unos pocos mA por pin.
- **«Apagado» de verdad: no garantizado.** Con carga ligera el rail
  flota a 1,85–2,63 V: el MCU puede arrancar a medias, ejecutar con
  brownout, tocar flash en zona insegura o encender el LED vía
  realimentación del LDO hacia el rail de 5 V (el elemento de paso del
  LDO conduce en inversa por su diodo parásito y deja el rail de 5 V a
  ~2–2,6 V, donde un WS2812B con DIN flotante puede lucir débil). Esto
  viola la regla de producto tal como está formulada en `modulos.md`.
- **Una resistencia de sangrado (bleed) no lo arregla sola:** para
  mantener el rail < 0,5 V con 8 líneas haría falta un bleed de ~140 Ω
  (valores actuales) que en funcionamiento normal gastaría 24 mA por
  píxel. Inviable.
- Soluciones, de menos a más electrónica:
  1. **Supervisor + brownout serios**: reset mantenido y LED inhibido
     (DIN con pull-down y/o alimentación del LED conmutada) hasta que el
     rail de 5 V supere ~4,2 V de forma estable. El rail fantasma puede
     flotar, pero nada se enciende ni ejecuta. Exige verificar el BOR
     real del CH32V203 y que el firmware no escriba flash sin power-good.
  2. **Serie 1 kΩ + pull-up 10 kΩ** en datos: inyección ≤0,23 mA y
     V_rail algo menor; a 115200 bit/s la subida open-drain con 10 kΩ y
     C_línea = 100 pF es τ = 1,0 µs (10–90 % ≈ 2,2 µs frente a bit de
     8,68 µs): viable, con menos margen si C_línea llega a 200 pF
     (4,4 µs). Combinar con (1), no sustituye.
  3. **Aislamiento de datos con protección power-off** (buffer/transceptor
     con Ioff especificada, o MOSFET serie gobernado por power-good
     local): el píxel apagado presenta alta impedancia real y el rail ni
     se levanta. Es la solución limpia para producto; cuesta un chip por
     píxel (o por borde) y hay que casarla con el open-drain semidúplex.
  4. Pull-ups conmutados por power-good en cada píxel: ayuda a que el
     píxel apagado no aporte su propio pull-up, pero **no** detiene el
     pull-up del vecino encendido, que es la fuente del problema. Solo
     como complemento.
- Caso simétrico: píxel encendido unido a fragmento apagado por GND
  ausente y solo D conectado (acoplamiento torcido): la corriente de
  retorno busca camino por los pines D; con serie 1 kΩ queda en
  ~1–3 mA, sin daño probable, pero el bus queda en estado indefinido:
  el protocolo debe tolerar vecinos que aparecen/desaparecen a medias
  (CRC + reintentos ya previstos).

## Cortocircuitos al acoplar torcido y protecciones

Con paso entre contactos de ~3–4 mm en un borde de 20 mm, un
desplazamiento lateral de un paso mapea `+ D GND D +` sobre sí mismo
corrido: `+` cae sobre D (5 V en la línea de datos), D sobre GND (bus a
masa, inocuo eléctricamente) o, con desplazamiento de dos pasos / apoyo
parcial ancho, `+` sobre GND: corto directo del rail. La simetría
palindrómica protege del giro de 180°, no del desplazamiento. En la
versión rígida macho/hembra el desplazamiento lo limita la mecánica,
pero durante el acople siempre hay un instante de apoyo parcial.

Corriente prospectiva de un corto +/GND (sin límite de fuente):

| Rc/contacto | Solo contactos+pista | +fuente/cable 0,2 Ω | +polyfuse frío 0,3 Ω | +eFuse 30 mΩ sin límite |
|---:|---:|---:|---:|---:|
| 10 mΩ | 125 A | 20,8 A | 14,7 A | 71 A |
| 50 mΩ | 41,7 A | 15,6 A | 11,9 A | 33 A |
| 100 mΩ | 22,7 A | 11,9 A | 9,6 A | 20 A |
| 250 mΩ | 9,6 A | 6,9 A | 6,1 A | 9,1 A |

Es decir: sin limitación activa, el corto lo «resuelven» el cable, la
protección del cargador/batería o el contacto fundiéndose. Con fuente
limitada a 1 A, el contacto del corto disipa I²Rc = 100 mW (Rc 100 mΩ)
de forma sostenida hasta que algo corte: tolerable segundos, no minutos
en plástico. Un polyfuse tarda de décimas a segundos en disparar según
sobrecorriente (a verificar con la pieza concreta); un eFuse con límite
y corte por tiempo lo hace en µs–ms y además da arranque suave.

Otros eventos del mismo tipo:

- **D cortocircuitado a +5 V** (desplazamiento de un paso): inyección al
  rail de 3,3 V vía ESD = 12,0 mA con serie 100 Ω, 5,5 mA con 220 Ω,
  **1,2 mA con 1 kΩ**. Otra razón para serie de 1 kΩ en datos.
- **Hot-plug**: cada píxel con 100 µF de entrada; acoplar un fragmento
  de 25 píxeles descargado son 2,5 mF, Q = 12,5 mC, E = 31 mJ, pico
  inicial ~25 A con lazo de 0,2 Ω durante ~0,5 ms si no hay arranque
  suave: picado de contactos y caída del rail que resetea vecinos.
  Mitigación: condensador local menor (10–22 µF + cerámicos), eFuse/
  limitador con slew-rate en la fuente, y firmware tolerante a brownout
  de vecinos.
- **Fuentes en paralelo peleándose**: dos boosts a 5,00 y 5,10 V con
  lazo de 50 mΩ intercambian 2 A sin diodo ideal OR-ing; incluso
  ΔV = 50 mV con lazo de 200 mΩ son 0,25 A de reparto desigual. USB del
  maestro + batería a la vez es el mismo problema (y riesgo de
  realimentar el puerto del ordenador, ya anotado en
  `prototipo-fisico.md`). Cada fuente necesita bloqueo inverso (diodo
  ideal) y límite propio; el reparto «a partes iguales» no ocurre solo.
- **ESD y dedos**: contactos expuestos que se tocan. TVS de baja
  capacidad a GND en cada D (y valorar en `+`), serie de 1 kΩ, y que un
  dedo entre `+` y GND (kΩ–MΩ) es inocuo en corriente pero puede
  ensuciar el contacto: Rc es también un problema de uso, no solo de
  fábrica.

### Arquitectura de protección recomendada

Fase 1 (cableada, ya presupuestada): fuente de laboratorio/cargador con
límite, polyfuse en la rama local de cada esclavo (valor actual 500 mA;
con consumo local máximo de 75 mA un hold de 200–300 mA protege antes y
su caída a 75 mA sigue siendo de decenas de mV), serie de datos a 1 kΩ
en vez de 100–220 Ω para medir la realimentación en condiciones de
producto, y **medir explícitamente el phantom** (regla de producto).

Producto:

1. **En cada fuente** (módulo batería, salida USB del maestro): eFuse o
   limitador con límite ~1 A por módulo (USB según enumeración),
   bloqueo de corriente inversa/diodo ideal, arranque suave, corte por
   cortocircuito con reintento temporizado. Esto acota cualquier corto
   del bus a lo que el contacto soporta.
2. **En cada píxel, rama local** (MCU+LED, no el bus): polyfuse o eFuse
   pequeño (hold ~200 mA) + supervisor de rail que inhibe LED y mantiene
   reset sin power-good + LDO de bajo dropout real (ojo: un LDO tipo
   AMS1117 con dropout ~1,1 V exigiría >4,4 V en el píxel y se comería
   el margen; especificar dropout ≤300 mV a 20 mA).
3. **Datos por borde**: serie 1 kΩ, pull-up 10 kΩ (validar subida a
   115200 con la C real), TVS ESD de baja capacidad, y aislamiento
   power-off si el supervisor no basta para garantizar «apagado».
4. **Por borde en el bus de potencia**: contener un corto en un borde
   sin tumbar toda la malla exigiría un eFuse por borde (4 por píxel:
   coste, tamaño y caída extra de 20–50 mΩ cada uno). Para v1 se
   recomienda **no** ponerlos: el límite en la fuente hace el corto
   seguro aunque apague el conjunto, y los contactos se dimensionan para
   ese límite (≤1 A sostenido en el peor borde, 0,5 A de diseño en uso
   normal). Reevaluar si el 8×8 con varias fuentes se vuelve producto:
   ahí un corto puede recibir 1 A de cada batería cercana.
5. **DIN del WS2812B**: su VIH es ~0,7·VDD = 3,5 V a VDD 5 V, por encima
   de la lógica de 3,3 V (ya anotado en `prototipo-fisico.md`). Si el
   rail del píxel baja a 4,6 V, VIH baja a 3,2 V y «funciona mejor»:
   no diseñar contando con eso. Opciones: alimentar el LED a ~4,5 V
   local, conversor de nivel, o verificar por lote que 3,3 V entra con
   margen en temperatura. Solo hardware lo cierra.

## Límites operativos recomendados (resumen)

| Configuración | Fuente | Brillo máx (blanco) | Notas |
|---|---|---:|---|
| 3×3 | USB 500 mA | 68 % | típico sin límite práctico |
| 3×3 | 1 batería | 100 % | autonomía típica 1,6 h (650 mAh) |
| 5×5 | USB 500 mA | 8 % | la base (375 mA) manda; mejor cargador |
| 5×5 | cargador 2 A esquina | 44 % | limita contacto GND junto a fuente |
| 5×5 | 2 baterías esquinas | 100 % | 0,94 A/módulo en blanco |
| 8×8 | 1 fuente esquina | no viable | viola contacto incluso apagado |
| 8×8 | 4 baterías repartidas | 79 % | autonomía típica 0,90 h |
| Cadena 1×N extremo | cualquiera | N≤11 blanco / 19 típico (Rc 100 mΩ) | alimentar por centro si crece |

Y reglas transversales: Rc objetivo ≤100 mΩ sostenido; ≤0,5 A por
contacto en uso normal; ≤1 A por módulo batería; límite de brillo por
suma RGB en el maestro; sleep de píxel como objetivo de firmware.

## Qué solo puede probar el hardware

El modelo fija órdenes de magnitud y dónde mirar; estos números hay que
medirlos, porque ningún cálculo los sustituye:

1. **Rc real** del contacto elegido (pogo/lámina/pad) a 4 hilos, contra
   presión de imán, ciclos de acople (100/1000), suciedad de dedos,
   oxidación y flexión. Es *el* parámetro del que cuelga todo lo demás.
2. **Reparto entre los dos `+`** y qué pasa cuando uno no toca.
3. **Temperatura** del contacto GND junto a la fuente y del píxel en
   blanco sostenido (termopar/IR), en caja cerrada.
4. **Phantom real**: V_rail e inyección con 1/2/4/8 líneas D, si el
   CH32V203 arranca a medias, su BOR efectivo, y si el WS2812B luce por
   realimentación del LDO. Con osciloscopio, no con multímetro.
5. **Corto torcido real** con fuente limitada: tiempo de corte de
   polyfuse/eFuse, daño/picado del contacto, si el resto de la malla
   sobrevive o resetea.
6. **Hot-plug**: pico de inrush y caída del rail al acoplar fragmentos
   de 1/9/25 píxeles; resets de vecinos.
7. **WS2812B**: color y VIH de DIN contra VDD de 4,0–5,0 V y lógica de
   3,3 V, en varios ejemplares/lotes; consumo real blanco/típico/quiescent.
8. **Consumo base real** de CH32V203 (TouchKey activo, 4 USART) y
   RP2354, y cuánto baja en sleep: decide la autonomía más que la celda.
9. **Módulo batería**: eficiencia real del boost a 0,2/0,6/1 A, corriente
   de celda al final de descarga, reparto entre dos módulos y contra
   USB, comportamiento de su protección ante corto.
10. **Datos con ruido**: errores de enlace a 115200 con LED en PWM,
    desplazamiento de masa medido entre vecinos a plena corriente, y
    subida open-drain con pull-up de 10 kΩ y la capacidad real del borde.
11. **Límites de inyección** de pin en datasheet de CH32V203/RP2354
    (papel, pero hay que leerlo) y dropout del LDO elegido.

## Limitaciones del modelo

Carga de corriente constante (pesimista al caer la tensión), fuentes
ideales a 5,0 V salvo límite de corriente, Rc igual en todos los
contactos (en la realidad manda el peor), sin transitorios de PWM ni
inductancias, Rth de contacto estimada, Vf ESD fija, y autonomía sin
autodescarga ni envejecimiento de celda. Las tablas completas y el
código para barrer otros supuestos están en `sim/potencia.py` y
`sim/potencia-tablas.md`.

## Recálculo 2026-12-30: LED WS2812B-V6 + batería 2×1

Supuestos que cambian: LED blanco 60→**36 mA** (V6, 12 mA/canal,
`docs/actual/leds.md`); píxel blanco 75→**51 mA**; típico = base 15 mA +
LED a 96/255 = **28,6 mA** (antes 25 mA hablados); batería estándar
propuesta **2×1, 650 mAh, 1,80 Wh útiles** (1×1 real ~180 mAh/0,50 Wh;
barra 1×9 2600 mAh/7,19 Wh). Modelo `sim/potencia.py` actualizado
(`i_led_max=0,036`, `bat_mah` por formato) y selftest en verde.

Autonomía con **una** batería de cada formato (típico / blanco máx):

| Panel | 1×1 (0,50 Wh) | 2×1 (1,80 Wh) | Barra (7,19 Wh) |
|---|---:|---:|---:|
| 1 píxel | 3,5 / 2,0 h | 12,6 / 7,1 h | 50 / 28 h |
| 3×3 | 0,39 / 0,22 h | 1,40 / 0,78 h | 5,6 / 3,1 h |
| 5×5 | 0,14 / 0,08 h | 0,50 / 0,28 h | 2,0 / 1,1 h |
| 8×8 | 0,05 / 0,03 h | 0,20 / 0,11 h | 0,79 / 0,44 h |

Corriente/caída (Rc=100 mΩ): 8×8 esquina blanco peor borde
2,36→**1,61 A** (0,80 A/contacto), Vmin 3,89→**4,47 V**: sigue sin
valer desde una esquina. 8×8 con 4 baterías 2×1 repartidas: borde
peor **0,22 A**, Vmin **4,96 V**, 0,82 A por batería en blanco pleno
(antes hacían falta 6 para blanco pleno; ahora **4**). 5×5 blanco
desde esquina: borde 0,61 A, Vmin 4,84 V; con 2 baterías, 0,29 A.

Baterías 2×1 por panel y regla: 3×3 **1** (blanco pleno);
5×5 **1** a típico / **2** blanco pleno; 8×8 **4 repartidas**
(blanco pleno; 2 solo con recorte). Regla: **una 2×1 por ≤18 px**
a típico por autonomía y **≤16 px** si se quiere blanco pleno con
reparto; nunca esquina única desde 5×5. Límite global recomendado:
defecto **96/255**, techo dinámico por fuentes/contactos (5×5 con
una 2×1: 69 %; 8×8 esquina con cargador 3 A: 47 % por contacto;
3×3 incluso con USB 500 mA: 100 %).

Base MCU 15 mA/píxel = 53 % del típico: dormirla a ~2 mA deja el
típico en 15,6 mA y casi **duplica** autonomía típica (3×3 con una
2×1: 1,40→2,57 h; 1 píxel 12,6→23,2 h). El sleep vale tanto como
el cambio de LED.


## Recálculo con MCU dormido entre eventos (2026-12-30, aprobado por Antonio)

Supuesto cambiado: base por píxel **15 → 2 mA**. Técnica en
firmware esclavo (`tacmag_idle.h/c`, política portable testeada):
reloj eco permanente **16 MHz** (PLL HSE×2; Sleep datasheet
CH32V203 V3.0 tabla 4-7-1: 1,64 mA a 16 MHz con periféricos,
~5 mA a 96 MHz), WFI eco/tickless entre eventos (despierta RX
USART o temporizador, máx. 50 ms por escaneo táctil), muestreo
táctil 10→50 ms y de raíl 25→100 ms en reposo largo, heartbeat
1 s suprimido si hubo tráfico de enlace hace <700 ms. Estimación
base: 1,64 mA sueño + ráfagas + LDO/guardas anti-phantom
≈ **1,9-2,2 mA** (modelo: 2,0). Sin STOP/STANDBY (perdería RX).
Píxel típico 28,6→**15,6 mA**; blanco máx 51→**38 mA**.
`sim/potencia.py` actualizado (`i_base=0,002`), selftest verde.

Autonomía con **una** batería (típico / blanco máx), antes→ahora
en 2×1: 1 px 12,6→**23,1 h**; 3×3 1,40→**2,57 h**;
5×5 0,50→**0,93 h**; 8×8 0,20→**0,36 h** (blanco: 7,1→9,5 /
0,78→1,05 / 0,28→0,38 / 0,11→0,15 h).

| Panel | 1×1 (0,50 Wh) | 2×1 (1,80 Wh) | Barra (7,19 Wh) |
|---|---:|---:|---:|
| 1 píxel | 6,4 / 2,6 h | 23,1 / 9,5 h | 92,5 / 37,9 h |
| 3×3 | 0,71 / 0,29 h | 2,57 / 1,05 h | 10,3 / 4,2 h |
| 5×5 | 0,26 / 0,10 h | 0,93 / 0,38 h | 3,7 / 1,5 h |
| 8×8 | 0,10 / 0,04 h | 0,36 / 0,15 h | 1,45 / 0,59 h |

Corriente/caída (Rc=100 mΩ): 8×8 esquina blanco peor borde
1,61→**1,20 A** (0,60 A/contacto), Vmin 4,47→**4,60 V**: sigue
sin valer desde una esquina por contacto. 8×8 con 4×2×1
repartidas: borde peor **0,17 A**, Vmin **4,97 V**, 0,61 A por
batería en blanco pleno. Baterías 2×1: 3×3 **1**; 5×5 **1**
incluso blanco pleno (0,95 A total < 1 A de la batería, antes
69 %); 8×8 **4** blanco pleno (**2** con recorte al 81 %).
Regla nueva: **una 2×1 por ≤25 px** a típico (≈0,9 h) y reparto
en paneles ≥5×5; nunca esquina única desde 5×5. Límite global:
defecto **96/255**, techo dinámico (8×8 esquina cargador 3 A:
83 % por contacto, antes 47 %).

Pendiente de hardware: medir base real dormida, baud/SysTick/
WS2812 a 16 MHz con osciloscopio, ráfaga RX en tickless sin
overruns y latencia táctil en deep (≤50 ms + debounce).
