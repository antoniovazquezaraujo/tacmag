> **Documento vigente de detalle** (2026-12-31). La especificación normativa y corta es [especificacion.md](especificacion.md); si hay conflicto, manda la especificación y el registro en [../decisiones.md](../decisiones.md).

# Elección de LED (propuesta, 2026-12-30)

Pendiente de decisión de Antonio. Cifras de datasheet/fuentes citadas;
autonomías con batería 2×1 (650 mAh, 1,80 Wh útiles) y corriente base
de píxel 15 mA (MCU+LDO+tacto) del modelo `sim/potencia.py`.

## Hallazgo principal

El WS2812B «60 mA en blanco» es la regla de diseño antigua (20 mA/canal).
El WS2812B actual (V5/V6, Worldsemi) es de **12 mA/canal = 36 mA en
blanco**, con 310/780/215 mcd típicos R/G/B. Nuestro modelo asumía
60 mA: era pesimista en un 40 %.

## Candidatos

| LED | mA/canal | Blanco | mcd R/G/B | mcd/mA | Precio |
|---|---:|---:|---|---:|---|
| WS2812B-V6 5050 | 12 | 36 mA | 310/780/215 | ~36 | ~0,055 $ @1000 LCSC |
| Variante 5 mA (XL-1615/2020) | 5 | 15 mA | ~100/300/100 | ~33 | similar |
| SK6812 RGB | 12 | 36 mA | similar | ~36 | similar |
| APA102/HD107S | 20 | 60 mA | mayor | peor | mayor |
| RGB discreto 5050 @20 mA | 20 | 60 mA | 700/1550/700 | ~49 | ~0,05–0,15 € |
| RGB discreto diseñado a 5 mA | 5 | 15 mA | ~175/390/175 | ~49 | idem |

La eficiencia (luz por mA) es parecida en los integrados: la variante
de 5 mA no ahorra, solo da menos luz máxima. El discreto es ~35 % más
eficiente en mcd/mA y permite fijar la corriente por diseño, pero exige
3 PWM + resistencias y alimentarlo del raíl de 3,3 V para no quemar
la diferencia en resistencias desde 5 V.

Ojo: la corriente base de 15 mA/píxel domina a brillo típico. Bajarla
(sueño del MCU entre eventos) ahorra tanto como cambiar de LED.

## Autonomía con una batería 2×1 (1,80 Wh útiles)

Brillo típico = límite firmware 96/255. Incluye base 15 mA/píxel.

| Panel | WS2812B-V6 típico | V6 blanco máx | 5 mA típico | 5 mA blanco máx |
|---|---:|---:|---:|---:|
| 3×3 | 1,4 h | 0,78 h | 1,9 h | 1,3 h |
| 5×5 | 0,51 h | 0,28 h | 0,70 h | 0,48 h |
| 8×8 | 0,20 h | 0,11 h | 0,27 h | 0,19 h |

(8×8 con una sola batería no es el uso previsto: hacen falta varias
repartidas; la tabla solo escala la energía.)
Corriente por el borde peor en 8×8 desde una esquina, blanco máximo:
~1,6 A con V6 y ~0,94 A con la variante de 5 mA (antes 2,36 A con el
supuesto de 60 mA). Sigue haciendo falta reparto de fuentes.

## Recomendación

- **Prototipo:** tira WS2812B normal (la ya presupuestada); medir su
  corriente real en blanco, porque la tira puede traer V5/V6 (36 mA)
  o un clon de 60 mA.
- **PCB final:** WS2812B-V6 5050 (12 mA/canal, VIH 0,55·VDD compatible
  con lógica 3,3 V, reposo <1 µA, ~0,055 $ en cantidad). Límite de
  brillo firmware por defecto 96/255, con techo global según fuentes.
- Actualizar `sim/potencia.py`: `i_led_max` 0,060 → 0,036 A si se
  adopta el V6, y revisar autonomías de `docs/actual/modulos.md` al alza.

Fuentes: datasheet Worldsemi WS2812B-V5/V6 (12 mA/canal,
310/780/215 mcd); LCSC WS2812B-B-V6 (precio/stock); Xinglight
XL-1615/XL-2020 (5 mA/canal); SK6812 (12 mA/canal); APA102
(20 mA/canal); Adafruit SMT RGB 5050 (600–800/1300–1800/600–800 mcd
@20 mA).
