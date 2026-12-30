# Tablas del modelo de potencia TacMag (generado por sim/potencia.py)

### Cadena 1xN, fuente en un extremo: tensión en el ultimo pixel

| N | I/pixel | Rc=10mΩ | 50mΩ | 100mΩ | 250mΩ | 500mΩ | 1Ω | I borde 1º |
|---:|---|---:|---:|---:|---:|---:|---:|---:|
| 3 | típico 25mA | 5,00 V | 4,99 V | 4,99 V | 4,98 V | 4,96 V | 4,92 V | 50 mA |
| 3 | blanco 75mA | 4,99 V | 4,98 V | 4,97 V | 4,94 V | 4,88 V | 4,77 V | 150 mA |
| 5 | típico 25mA | 4,99 V | 4,98 V | 4,97 V | 4,93 V | 4,87 V | 4,75 V | 100 mA |
| 5 | blanco 75mA | 4,98 V | 4,95 V | 4,91 V | 4,80 V | 4,61 V | 4,24 V | 300 mA |
| 8 | típico 25mA | 4,98 V | 4,95 V | 4,92 V | 4,81 V | 4,64 V | 4,29 V | 175 mA |
| 8 | blanco 75mA | 4,94 V | 4,85 V | 4,75 V | 4,43 V | 3,91 V | colapso | 525 mA |
| 16 | típico 25mA | 4,91 V | 4,79 V | 4,64 V | 4,19 V | 3,44 V | colapso | 375 mA |
| 16 | blanco 75mA | 4,73 V | 4,37 V | 3,92 V | colapso | colapso | colapso | 1125 mA |
| 32 | típico 25mA | 4,63 V | 4,13 V | 3,51 V | colapso | colapso | colapso | 775 mA |
| 32 | blanco 75mA | 3,88 V | colapso | colapso | colapso | colapso | colapso | 2325 mA |

### Mallas: V_min e I del borde mas cargado (por contacto = I_borde/2)

| Escenario | I/pixel | I total | Vmin Rc=50mΩ | Vmin 100mΩ | Vmin 250mΩ | I borde max | I por contacto (+ y GND) |
|---|---|---:|---:|---:|---:|---:|---:|
| 3x3 esquina | 25mA | 0,23 A | 4,99 V | 4,98 V | 4,95 V | 0,10 A | 0,05 A |
| 3x3 esquina | 75mA | 0,67 A | 4,96 V | 4,94 V | 4,86 V | 0,30 A | 0,15 A |
| 3x3 centro | 25mA | 0,23 A | 5,00 V | 4,99 V | 4,98 V | 0,05 A | 0,02 A |
| 3x3 centro | 75mA | 0,67 A | 4,99 V | 4,98 V | 4,95 V | 0,15 A | 0,08 A |
| 5x5 esquina | 25mA | 0,62 A | 4,95 V | 4,92 V | 4,82 V | 0,30 A | 0,15 A |
| 5x5 esquina | 75mA | 1,88 A | 4,86 V | 4,76 V | 4,46 V | 0,90 A | 0,45 A |
| 5x5 borde-centro | 25mA | 0,62 A | 4,97 V | 4,95 V | 4,88 V | 0,23 A | 0,11 A |
| 5x5 borde-centro | 75mA | 1,88 A | 4,91 V | 4,85 V | 4,65 V | 0,68 A | 0,34 A |
| 5x5 centro | 25mA | 0,62 A | 4,98 V | 4,97 V | 4,94 V | 0,15 A | 0,08 A |
| 5x5 centro | 75mA | 1,88 A | 4,95 V | 4,92 V | 4,82 V | 0,45 A | 0,23 A |
| 5x5 2 baterías | 25mA | 0,62 A | 4,98 V | 4,97 V | 4,93 V | 0,14 A | 0,07 A |
| 5x5 2 baterías | 75mA | 1,88 A | 4,95 V | 4,91 V | 4,79 V | 0,43 A | 0,22 A |
| 8x8 esquina | 25mA | 1,60 A | 4,85 V | 4,74 V | 4,41 V | 0,79 A | 0,39 A |
| 8x8 esquina | 75mA | 4,80 A | 4,54 V | 4,21 V | 3,23 V | 2,36 A | 1,18 A |
| 8x8 centro | 25mA | 1,60 A | 4,95 V | 4,91 V | 4,79 V | 0,41 A | 0,20 A |
| 8x8 centro | 75mA | 4,80 A | 4,84 V | 4,72 V | 4,37 V | 1,22 A | 0,61 A |
| 8x8 4 baterías | 25mA | 1,60 A | 4,99 V | 4,98 V | 4,95 V | 0,11 A | 0,05 A |
| 8x8 4 baterías | 75mA | 4,80 A | 4,96 V | 4,94 V | 4,86 V | 0,33 A | 0,16 A |

### Límite global de brillo necesario (todos en blanco, Rc=100mΩ, Vmin>=4,2V, I/contacto<=0,5A)

| Escenario | Brillo max | Limita | I total a ese brillo |
|---|---:|---|---:|
| 3x3, USB 500mA, esquina | 68 % | fuente | 0,50 A |
| 3x3, 1 batería 1A, esquina | 100 % | ninguno (100%) | 0,67 A |
| 5x5, USB 500mA, esquina | 8 % | fuente | 0,50 A |
| 5x5, cargador 2A, esquina | 100 % | ninguno (100%) | 1,88 A |
| 5x5, 1 batería 1A, esquina | 42 % | fuente | 1,00 A |
| 5x5, 2 baterías, esquinas | 100 % | ninguno (100%) | 1,88 A |
| 8x8, cargador 3A, esquina | 28 % | contacto | 2,03 A |
| 8x8, 4 baterías repartidas | 79 % | fuente | 4,00 A |
| 1x16, cargador 2A, extremo | 68 % | caída_tensión | 0,89 A |
| 1x16, cargador 2A, centro | 100 % | ninguno (100%) | 1,20 A |

### Autonomía (batería 650mAh/2,4Wh nominal, útil ~1,80Wh tras DoD 85% y boost 88%)

| Malla | LED apagado 15mA/px | Tipico 25mA/px | Blanco 75mA/px | Baterias |
|---|---:|---:|---:|---:|
| 3x3 (9 px) | 2,67 h | 1,60 h | 0,53 h | 1 |
| 3x3 (9 px) | 5,33 h | 3,20 h | 1,07 h | 2 |
| 5x5 (25 px) | 0,96 h | 0,58 h | 0,19 h | 1 |
| 5x5 (25 px) | 1,92 h | 1,15 h | 0,38 h | 2 |
| 5x5 (25 px) | 3,84 h | 2,30 h | 0,77 h | 4 |
| 8x8 (64 px) | 0,37 h | 0,22 h | 0,07 h | 1 |
| 8x8 (64 px) | 0,75 h | 0,45 h | 0,15 h | 2 |
| 8x8 (64 px) | 1,50 h | 0,90 h | 0,30 h | 4 |

### Barra bateria 1x9 (propuesta en evaluacion, no decidida)

Capacidad por geometria de celda pouch (densidad supuesta 0,45-0,55 Wh/cm3; util = nominal x DoD 0,85 x boost 0,88):

| Celda | Volumen | Wh nominal | mAh (3,7V) | Wh util | Equiv. modulos 1x1 del modelo (1,80Wh util) |
|---|---:|---:|---:|---:|---:|
| 1x1, celda CAD 16x14x6 mm | 1,3 cm3 | 0,6-0,7 | 163-200 | 0,5-0,6 | 0,3-0,3 |
| Barra 12mm conservadora, celda 150x14x6,5 mm | 13,7 cm3 | 6,1-7,5 | 1660-2029 | 4,6-5,6 | 2,6-3,1 |
| Barra 12mm optimizada, celda 165x15x8 mm | 19,8 cm3 | 8,9-10,9 | 2408-2943 | 6,7-8,1 | 3,7-4,5 |
| Barra gruesa 16mm, celda 165x15x11 mm | 27,2 cm3 | 12,3-15,0 | 3311-4047 | 9,2-11,2 | 5,1-6,2 |

Inyeccion repartida (Rc=100mΩ, bus interno 5mΩ de lazo por segmento alimentado desde el centro; por contacto GND = I_borde/2 con el orden + GND D GND +, o I_borde entera si hubiera un solo GND):

| Escenario | I/pixel | I total | Vmin | I inyeccion borde peor | I por contacto GND (2 GND / 1 GND) | I borde pixel-pixel peor | A por barra |
|---|---|---:|---:|---:|---:|---:|---:|
| 3x3, 1 barra lateral centrada (3 seg. tocan) | 25mA | 0,23 A | 4,98 V | 0,08 A | 0,04 / 0,08 A | 0,05 A | 0,23 |
| 3x3, 1 barra lateral centrada (3 seg. tocan) | 75mA | 0,67 A | 4,95 V | 0,23 A | 0,11 / 0,23 A | 0,15 A | 0,68 |
| 3x3, 1 bateria 1x1 lateral (1 borde) | 25mA | 0,23 A | 4,96 V | 0,23 A | 0,11 / 0,23 A | 0,08 A | 0,23 |
| 3x3, 1 bateria 1x1 lateral (1 borde) | 75mA | 0,67 A | 4,88 V | 0,68 A | 0,34 / 0,68 A | 0,24 A | 0,68 |
| 5x5, 1 barra lateral (5 seg. tocan) | 25mA | 0,62 A | 4,95 V | 0,13 A | 0,07 / 0,13 A | 0,10 A | 0,63 |
| 5x5, 1 barra lateral (5 seg. tocan) | 75mA | 1,88 A | 4,86 V | 0,40 A | 0,20 / 0,40 A | 0,31 A | 1,88 |
| 8x8, 1 barra en un lado (8 seg. + 1 voladizo) | 25mA | 1,60 A | 4,89 V | 0,23 A | 0,11 / 0,23 A | 0,18 A | 1,60 |
| 8x8, 1 barra en un lado (8 seg. + 1 voladizo) | 75mA | 4,80 A | 4,66 V | 0,68 A | 0,34 / 0,68 A | 0,55 A | 4,80 |
| 8x8, 2 barras en lados opuestos | 25mA | 1,60 A | 4,97 V | 0,11 A | 0,06 / 0,11 A | 0,08 A | 0,80/0,80 |
| 8x8, 2 barras en lados opuestos | 75mA | 4,80 A | 4,90 V | 0,34 A | 0,17 / 0,34 A | 0,24 A | 2,40/2,40 |
| 8x8, 1 barra cruzando entre filas 4/5 (parte la pantalla) | 25mA | 1,60 A | 4,96 V | 0,13 A | 0,06 / 0,13 A | 0,08 A | 1,60 |
| 8x8, 1 barra cruzando entre filas 4/5 (parte la pantalla) | 75mA | 4,80 A | 4,89 V | 0,38 A | 0,19 / 0,38 A | 0,25 A | 4,80 |
| 8x8, 4 baterias 1x1 laterales (1 por lado) | 25mA | 1,60 A | 4,93 V | 0,40 A | 0,20 / 0,40 A | 0,13 A | 0,40/0,40/0,40/0,40 |
| 8x8, 4 baterias 1x1 laterales (1 por lado) | 75mA | 4,80 A | 4,78 V | 1,20 A | 0,60 / 1,20 A | 0,40 A | 1,20/1,20/1,20/1,20 |

Autonomia con Wh utiles (barra optimizada ~7,4Wh utiles, punto medio del rango de arriba; el blanco de 8x8 con 1 barra exige 4,8A de su boost, ver texto en modulos.md):

| Fuente | Wh util | 3x3 tipico/blanco | 5x5 tipico/blanco | 8x8 tipico/blanco |
|---|---:|---:|---:|---:|
| 1 modulo 1x1 (modelo) | 1,8 | 1,60 / 0,53 h | 0,58 / 0,19 h | 0,23 / 0,07 h |
| 2 modulos 1x1 | 3,6 | 3,20 / 1,07 h | 1,15 / 0,38 h | 0,45 / 0,15 h |
| 4 modulos 1x1 | 7,2 | 6,40 / 2,13 h | 2,30 / 0,77 h | 0,90 / 0,30 h |
| 6 modulos 1x1 | 10,8 | 9,60 / 3,20 h | 3,46 / 1,15 h | 1,35 / 0,45 h |
| 1 barra conservadora (~5,0Wh) | 5,0 | 4,44 / 1,48 h | 1,60 / 0,53 h | 0,62 / 0,21 h |
| 1 barra optimizada (~7,4Wh) | 7,4 | 6,58 / 2,19 h | 2,37 / 0,79 h | 0,93 / 0,31 h |
| 2 barras optimizadas | 14,8 | 13,16 / 4,39 h | 4,74 / 1,58 h | 1,85 / 0,62 h |

### Calentamiento de un contacto de potencia (P=I^2*Rc, dT=P*Rth)

| I/contacto | Rc | P | dT Rth=50 | dT Rth=100 | dT Rth=200 K/W |
|---:|---:|---:|---:|---:|---:|
| 0,25 A | 50 mΩ | 3 mW | 0 K | 0 K | 1 K |
| 0,25 A | 100 mΩ | 6 mW | 0 K | 1 K | 1 K |
| 0,25 A | 250 mΩ | 16 mW | 1 K | 2 K | 3 K |
| 0,25 A | 500 mΩ | 31 mW | 2 K | 3 K | 6 K |
| 0,50 A | 50 mΩ | 12 mW | 1 K | 1 K | 2 K |
| 0,50 A | 100 mΩ | 25 mW | 1 K | 2 K | 5 K |
| 0,50 A | 250 mΩ | 62 mW | 3 K | 6 K | 12 K |
| 0,50 A | 500 mΩ | 125 mW | 6 K | 12 K | 25 K |
| 1,00 A | 50 mΩ | 50 mW | 2 K | 5 K | 10 K |
| 1,00 A | 100 mΩ | 100 mW | 5 K | 10 K | 20 K |
| 1,00 A | 250 mΩ | 250 mW | 12 K | 25 K | 50 K |
| 1,00 A | 500 mΩ | 500 mW | 25 K | 50 K | 100 K |
| 1,60 A | 50 mΩ | 128 mW | 6 K | 13 K | 26 K |
| 1,60 A | 100 mΩ | 256 mW | 13 K | 26 K | 51 K |
| 1,60 A | 250 mΩ | 640 mW | 32 K | 64 K | 128 K |
| 1,60 A | 500 mΩ | 1280 mW | 64 K | 128 K | 256 K |

### Realimentacion por datos (phantom): rail 3,3V sin energía

Escenario exacto: D (y GND) acoplan pero '+' no (acople parcial/inclinado, flexión, '+' sucio o abierto); si '+' acopla, el píxel recibe energía legítima por el bus y no hay phantom. Con el orden + GND D GND + hay 1 línea D por borde: máximo 4 líneas, no 8. Columnas: (a) valores antiguos 4,7kΩ/220Ω sin aislamiento, (b) valores adoptados 10kΩ/1kΩ sin aislamiento, (c) solución completa (aislamiento power-off + bleed 22kΩ + supervisor 2,93V), Ioff típica 1µA/línea y peor caso 10µA/línea. Carga del rail: 10kΩ=dormido/fugas, 1kΩ=intentando arrancar, 220Ω=MCU activo (~15mA).

| Líneas D | Carga rail | (a) V_rail 4,7k/220 | (b) V_rail 10k/1k | (c) V_rail solución típ. | (c) V_rail solución peor caso |
|---:|---:|---:|---:|---:|---:|
| 1 | 10000 Ω | 1,85 V | 1,27 V | 0,007 V | 0,069 V |
| 1 | 1000 Ω | 0,46 V | 0,22 V | 0,001 V | 0,010 V |
| 1 | 220 Ω | 0,11 V | 0,05 V | 0,000 V | 0,002 V |
| 2 | 10000 Ω | 2,23 V | 1,75 V | 0,014 V | 0,138 V |
| 2 | 1000 Ω | 0,78 V | 0,40 V | 0,002 V | 0,019 V |
| 2 | 220 Ω | 0,22 V | 0,10 V | 0,000 V | 0,004 V |
| 4 | 10000 Ω | 2,48 V | 2,15 V | 0,028 V | 0,275 V |
| 4 | 1000 Ω | 1,23 V | 0,70 V | 0,004 V | 0,038 V |
| 4 | 220 Ω | 0,41 V | 0,19 V | 0,001 V | 0,009 V |

### Cortocircuito +/GND al acoplar torcido: corriente prospectiva

| Rc/contacto | Solo contactos+pista | +fuente USB 0,2Ω | +polyfuse frío 0,3Ω | +eFuse 30mΩ (sin límite) |
|---:|---:|---:|---:|---:|
| 10 mΩ | 125,0 A | 20,8 A | 14,7 A | 71,4 A |
| 50 mΩ | 41,7 A | 15,6 A | 11,9 A | 33,3 A |
| 100 mΩ | 22,7 A | 11,9 A | 9,6 A | 20,0 A |
| 250 mΩ | 9,6 A | 6,9 A | 6,1 A | 9,1 A |

### Magnitudes sueltas

- R_borde Rc=50mΩ: + GND D GND + = 0,07 Ω frente a + D GND D + = 0,10 Ω (-26 % de caída).
- R_borde Rc=100mΩ: + GND D GND + = 0,12 Ω frente a + D GND D + = 0,17 Ω (-29 % de caída).
- R_borde Rc=250mΩ: + GND D GND + = 0,27 Ω frente a + D GND D + = 0,40 Ω (-32 % de caída).
- Reparto 70/30 entre los dos contactos de un rail ('+' o GND) con I_borde=1A y Rc=100mΩ: el cargado disipa 49 mW frente a 25 mW con reparto 50/50; si un contacto no toca, el otro lleva 1A y disipa 100 mW (la redundancia no duplica la capacidad garantizada).
- Desplazamiento de masa entre vecinos (bounce GND, dos GND en paralelo): I_borde=0,50A, Rc=100mΩ -> 25 mV de referencia de datos corrida.
- Desplazamiento de masa entre vecinos (bounce GND, dos GND en paralelo): I_borde=1,00A, Rc=100mΩ -> 50 mV de referencia de datos corrida.
- Desplazamiento de masa entre vecinos (bounce GND, dos GND en paralelo): I_borde=1,00A, Rc=250mΩ -> 125 mV de referencia de datos corrida.
- Desplazamiento de masa entre vecinos (bounce GND, dos GND en paralelo): I_borde=1,60A, Rc=250mΩ -> 200 mV de referencia de datos corrida.
- Dos fuentes 5V en paralelo con ΔV=50mV y lazo 200mΩ: corriente de pelea/reparto 0,25 A sin diodo ideal OR-ing.
- Dos fuentes 5V en paralelo con ΔV=100mV y lazo 200mΩ: corriente de pelea/reparto 0,50 A sin diodo ideal OR-ing.
- Dos fuentes 5V en paralelo con ΔV=100mV y lazo 50mΩ: corriente de pelea/reparto 2,00 A sin diodo ideal OR-ing.
- Dos fuentes 5V en paralelo con ΔV=200mV y lazo 100mΩ: corriente de pelea/reparto 2,00 A sin diodo ideal OR-ing.
- Hot-plug 1 px x 100µF: Q=0,5 mC, E=1,2 mJ; pico inicial con lazo 0,2Ω ~25 A durante ~0,02 ms (constante RC) si no hay arranque suave.
- Hot-plug 9 px x 100µF: Q=4,5 mC, E=11,2 mJ; pico inicial con lazo 0,2Ω ~25 A durante ~0,18 ms (constante RC) si no hay arranque suave.
- Hot-plug 25 px x 100µF: Q=12,5 mC, E=31,2 mJ; pico inicial con lazo 0,2Ω ~25 A durante ~0,50 ms (constante RC) si no hay arranque suave.
- Hot-plug 25 px x 22µF: Q=2,8 mC, E=6,9 mJ; pico inicial con lazo 0,2Ω ~25 A durante ~0,11 ms (constante RC) si no hay arranque suave.
- Boost entregando 1,12 W con celda a 3,2V: la celda da 0,40 A (0,6C en una de 650mAh).
- Boost entregando 3,12 W con celda a 3,2V: la celda da 1,11 A (1,7C en una de 650mAh).
- Boost entregando 5,00 W con celda a 3,2V: la celda da 1,78 A (2,7C en una de 650mAh).
- Contacto D cortocircuitado a +5V (desplazamiento de un paso): inyección al rail 3,3V via ESD con serie 100Ω = 12,0 mA.
- Contacto D cortocircuitado a +5V (desplazamiento de un paso): inyección al rail 3,3V via ESD con serie 220Ω = 5,5 mA.
- Contacto D cortocircuitado a +5V (desplazamiento de un paso): inyección al rail 3,3V via ESD con serie 1000Ω = 1,2 mA.
- Polyfuse de 500mA (R frío típico 0,1-0,5Ω, supuesto 0,3Ω) en la rama local de un pixel a 75mA: caída 22 mV (ok). El mismo en el bus llevando 1A: caída 300 mV y 300 mW de calor (mal sitio).
- 5x5 blanco, 2 baterías esquinas: cada fuente entrega 0,94/0,94 A (límite propuesto por modulo 1,00 A).
- 8x8 blanco, 4 baterías: cada fuente entrega 1,20/1,20/1,20/1,20 A (límite propuesto por modulo 1,00 A).
- 8x8 típico, 1 batería esquina: cada fuente entrega 1,60 A (límite propuesto por modulo 1,00 A).
- Cadena máxima desde un extremo (típico 25mA, Rc=50mΩ, Vmin>=4,2V): 30 pixeles (el borde junto a la fuente llevaria 0,73 A, 0,36 A por contacto).
- Cadena máxima desde un extremo (típico 25mA, Rc=100mΩ, Vmin>=4,2V): 23 pixeles (el borde junto a la fuente llevaria 0,55 A, 0,28 A por contacto).
- Cadena máxima desde un extremo (típico 25mA, Rc=250mΩ, Vmin>=4,2V): 15 pixeles (el borde junto a la fuente llevaria 0,35 A, 0,18 A por contacto).
- Cadena máxima desde un extremo (blanco 75mA, Rc=50mΩ, Vmin>=4,2V): 17 pixeles (el borde junto a la fuente llevaria 1,20 A, 0,60 A por contacto).
- Cadena máxima desde un extremo (blanco 75mA, Rc=100mΩ, Vmin>=4,2V): 13 pixeles (el borde junto a la fuente llevaria 0,90 A, 0,45 A por contacto).
- Cadena máxima desde un extremo (blanco 75mA, Rc=250mΩ, Vmin>=4,2V): 9 pixeles (el borde junto a la fuente llevaria 0,60 A, 0,30 A por contacto).
- 8x8 con LED apagado: 0,96 A / 4,8 W solo de base (MCU+LDO). Si el reposo bajara a 2mA/px serian 0,13 A / 0,64 W: el sleep manda en autonomia.
- Datos adoptados (pull-up 10kΩ, serie 1kΩ/lado, aislamiento Ron~15Ω supuesto): nivel bajo en receptor 0,55 V; corriente que hunde el transmisor ~0,33 mA por su pull-up más 0,28 mA del pull-up remoto.
- Datos open-drain 115200 bit/s (bit=8,68µs): pull-up efectivo 5,0kΩ, C_línea=50pF -> tau=0,25µs, subida 10-90% ~0,55µs.
- Datos open-drain 115200 bit/s (bit=8,68µs): pull-up efectivo 5,0kΩ, C_línea=100pF -> tau=0,50µs, subida 10-90% ~1,10µs.
- Datos open-drain 115200 bit/s (bit=8,68µs): pull-up efectivo 5,0kΩ, C_línea=200pF -> tau=1,00µs, subida 10-90% ~2,20µs.
- Datos open-drain 115200 bit/s (bit=8,68µs): pull-up efectivo 10,0kΩ, C_línea=50pF -> tau=0,50µs, subida 10-90% ~1,10µs.
- Datos open-drain 115200 bit/s (bit=8,68µs): pull-up efectivo 10,0kΩ, C_línea=100pF -> tau=1,00µs, subida 10-90% ~2,20µs.
- Datos open-drain 115200 bit/s (bit=8,68µs): pull-up efectivo 10,0kΩ, C_línea=200pF -> tau=2,00µs, subida 10-90% ~4,40µs.
- Autonomía 3x3 típico con 1 batería de 500mAh: 1,23 h; 5x5 típico: 0,44 h.
- Autonomía 3x3 típico con 1 batería de 650mAh: 1,60 h; 5x5 típico: 0,58 h.
- Autonomía 3x3 típico con 1 batería de 800mAh: 1,97 h; 5x5 típico: 0,71 h.

