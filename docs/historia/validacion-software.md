> **HISTÓRICO — no normativo.** Documento conservado para saber cómo se llegó aquí; puede contener propuestas superadas y cifras antiguas. Lo vigente está en [../actual/especificacion.md](../actual/especificacion.md) y las decisiones fechadas en [../decisiones.md](../decisiones.md).

# Validación por software de TacMag (2026-12-30)

Antonio decidió exprimir la validación por software antes de comprar
nada. Este documento integra los frentes ejecutados en esta máquina
(con su autorización). Nada comprado, nada subido a GitHub con este
trabajo. Informe visual tocable:
`~/workspace/your_files/tacmag-validacion-visual.html`.

Detalle por frente: `validacion-protocolo.md`,
`validacion-electrica.md`, `validacion-maestro.md`,
`validacion-esclavo.md`, `validacion-mecanica.md`,
`validacion-pinmux.md`, `validacion-texto.md`.

## Resumen numérico

- **Protocolo/malla**: 463 escenarios nuevos + 10.040 checks de
  fuzzing (20.000 roundtrips, 200.000 mutaciones, 1 MB de ruido, 0
  falsas aceptaciones); total proyecto **11.277 checks en verde**,
  también ASan/UBSan. Simulador temporizado a 19200 reales
  (byte = 0,52 ms), CSMA/backoff y colisiones wired-AND.
  Descubrimiento: 3×3 0,17 s, 5×5 0,84 s, 8×8 1,57 s, letras 11×5
  2,08 s. Toque→maestro 18 ms (1 salto) a 154 ms (14). Scroll de
  letras ≈1,3 pasos/s en panel 11×5.
- **Maestro/Lua**: 352 checks de sandbox + 219 host-lua verdes.
  Límites: 192 KB memoria Lua, 20.000 instrucciones/evento, 16
  timers, paquete de app con manifiesto+SHA-256, catálogo 7 apps,
  instalación USB simulada con rollback.
- **Esclavo**: 123 checks host verdes; build real CH32V203
  10.720 B flash, bss 4.316 B, cero warnings, con watchdog IWDG
  ~2 s y sueño WFI añadidos.
- **Texto**: centrado vertical siempre y horizontal si cabe, sobre
  la caja envolvente de la forma; scroll si no cabe. Probado celda
  a celda (7×9, 11×9 irregular, simulador 19/19).
- **Pinmux**: verificador automático OK 0 errores; 11/11
  conflictos inyectados detectados.
- **Eléctrica**: modelo nodal ejecutable (`sim/potencia.py`).
- **Mecánica**: OpenSCAD real en `tools/` renderizó las 14
  variantes; STL/PNG en `cad/render/`.

## Bugs reales encontrados y corregidos

Protocolo (31 fallos iniciales): ACK no era salto a salto; maestro
sin reintentos ni cola de órdenes; órdenes inundaban la malla
(~45 transmisiones/orden en 5×5, ahora ruta BFS: 8 saltos = 8
transmisiones + 8 ACK); forma caducaba en reposo a los 6 s; píxel
reiniciado mudo; coordinador remoto nunca expiraba; dos maestros
sin elección determinista; eco propio reenviado; BREATHE periodo
1 ms dividía por cero.

Maestro: `every(0)` encubierto, timers sin wrap-safety ni deriva,
`error({})` con NULL, color `#-12345` aceptado, brillo NaN, OOM
fuera de `pcall`, rollback imposible.

Esclavo: esperas ADC infinitas acotadas, filtro TouchKey portable
con recuperación de atascado a 20 s, breathe periodo 1.

Texto: offset negativo en JS daba columna negativa.

## Hallazgos que cambian el diseño antes de comprar/imprimir

1. **La pareja rígida no cierra** (mecánica): el disco de acero
   hembra Ø3,4 invade el paso del nervio macho; solape
   0,67 mm³/interfaz, choque cuando quedan 1,3 mm entre caras.
   Hay que recortar la placa en D o repartir el borde. Contactos
   sin compresión nominal: hacen falta láminas elásticas o pogo
   suaves. Fuerza interfaz estimada 2,1–3,7 N, bajo el objetivo
   5–10 N.
2. **Asimetría GND** (eléctrica): `+ D GND D +` duplica `+` pero
   no GND; el GND lleva toda la corriente del borde. `+ GND D
   GND +` baja la caída un 29 % perdiendo el segundo D. Decidir
   antes de PCB.
3. **Phantom power**: pull-ups de datos pueden levantar el raíl
   de un píxel sin energía a 2,2–2,6 V (zona brownout), poniendo
   en riesgo la regla «sin energía = apagado». Solución:
   supervisor+BOR o aislamiento de datos power-off; serie 1 kΩ y
   pull-up 10 kΩ recomendados.
4. **Escalado eléctrico**: 8×8 desde una esquina no es viable
   (0,79 A típico, 2,36 A blanco por el borde peor); con 4
   baterías repartidas sí (0,11/0,33 A). Regla 1 batería por
   9–16 píxeles validada por el modelo. Autonomía 3×3 típico
   ~1,6 h con celda 650 mAh.
5. **Consumo base manda**: reposo esclavo estimado 18,9 mA bucle
   ocupado → 10,1 mA con WFI; sleep de píxel es objetivo
   prioritario.

## Tabla: probado / probable / solo hardware

| Área | Probado por software | Probable pero sin probar | Solo hardware |
| --- | --- | --- | --- |
| Protocolo | Fuzzing sin falsas aceptaciones; pérdidas/corrupción/duplicados; colisiones CSMA; microcortes; hot-plug; fragmento sin energía; dos maestros con relevo; 3×3–8×8 y 11×5 con tiempos reales | Descubrimiento 8×8 ~1,6 s aceptable; scroll 1,3 pasos/s | Tasa de error con contactos magnéticos, colisión eléctrica real, deriva de baudios, ISR vs WS2812B/TouchKey |
| Maestro/Lua | Sandbox con límites de memoria/instrucciones, app maliciosa/bucle infinito contenida, paquete+hash, catálogo, rollback, capacidades batería/sonido/radio e2e simuladas | Límites con margen 8–60× sobre ejemplos | Recompilar Pico 2 tras cambios (bloqueado por seguridad en la sesión), USB CDC y flash reales, corte de energía al instalar, tiempos GC |
| Esclavo | Watchdog y WFI compilando para el chip, TouchKey simulado 0 falsos/h con ruido σ≤5 %, fase LED ≤2,4 ms con resync 60 s | Consumo reposo ~10 mA con WFI | Signo/magnitud TouchKey tras difusor, WFI sin perder RX, consumo real, timeout IWDG real |
| Texto | Centrado en bounding box, scroll si no cabe, formas irregulares, celda a celda | — | Legibilidad real con difusor |
| Pinmux | Ambos chips pueden con 4 enlaces+tacto+LED+USB+debug según datasheets; verificador automático | UART4 remapeado PB0/PB1 válido sobre el papel | Single-wire/open-drain de cada USART, PIO0 RX en pin PIO1, tacto software GP26 |
| Eléctrica | Modelo nodal: caídas, corrientes por borde, brillo máximo, autonomía, térmica de contacto, phantom, cortos | Rc ≤100 mΩ como objetivo; eFuse por fuente; serie 1 kΩ/pull-up 10 kΩ | Rc real tras ciclos/suciedad, temperatura en caja, phantom/BOR real con osciloscopio, inrush hot-plug, VIH WS2812B |
| Mecánica | Render OpenSCAD de 14 variantes; interferencia rígida detectada y medida; poka-yoke macho/hembra | Fuerza interfaz 2,1–3,7 N estimada | Impresión real: holgura, fuerza imán-placa, pelado, microcortes de contacto |

## Qué queda para placa (fase 1)

Grabar WeAct CH32V203C8T6 y Pico 2; enlaces y colisiones con
analizador lógico; TouchKey tras difusor (signo, umbral, falsos);
tacto software del maestro o TTP223; WS2812B y su VIH; phantom
power sin energía; consumo real por estado; Rc de contactos.
Antes de imprimir carcasas: corregir el bloqueo mecánico del
disco de acero y dar compresión a los contactos. Antes de PCB:
decidir `+ D GND D +` frente a `+ GND D GND +`.

## Correcciones aplicadas tras la validación (2026-12-30)

1. **Pareja rígida**: nervio 11,6 mm, ranura 1,9 mm con holgura
   0,3 mm/lado, acero hembra en placa en D Ø4,2×0,8 fuera del paso del
   nervio, 5 pogo con compresión nominal 0,35 mm (recorrido máx. 0,70).
   OpenSCAD: intersección entre piezas ≈0 mm³ (antes 0,67), caras
   cierran a hueco 0. Imanes Ø4×3 N42: 6,8–8,3 N/interfaz estimados
   (objetivo 5–10), neto tras pogo 5,5–7,1 N. Detalle en
   `peso-y-mecanica.md`. Pendiente hardware: fuerza real, holgura
   imprimible, bolsillos de esquina en carcasa hueca.
2. **Orden de contactos `+ GND D GND +`** en docs, CAD y modelo:
   palíndromo (simetría 180° comprobada por código), R_borde
   0,17→0,12 Ω (−29 % a Rc=100 mΩ). Precio: un solo D sin redundancia
   y corto `+`–`GND` si hay desplazamiento lateral de un paso →
   poka-yoke mecánico + eFuse/límite por fuente.
3. **Phantom power**: escenario = acople parcial (D/GND tocan, `+` no).
   Solución en tres capas: aislamiento power-off en cada D (OE =
   power-good), supervisor 2,93 V con bleed, guarda de raíl en
   firmware (arranque ≥4,00 V estable 20 ms, apagado seguro <3,70 V).
   Raíl resultante modelado 0,028 V típico / 0,28 V peor caso.
   Coste ~0,20–0,50 €/píxel. Tests esclavo y modelo en verde.
4. **Alimentación distribuida**: regla documentada en `modulos.md`
   (3×3: 1 batería; 5×5: 2; 8×8: 4–6 repartidas; límite de brillo
   del maestro por corriente disponible y por borde). Batería lateral
   por un solo borde cuenta 0,5 A hasta validar el GND para 1 A.
   Propuesta en evaluación, no decidida: batería barra 1×9
   (comparativa en `modulos.md`).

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
