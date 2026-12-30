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
