# CAD TacMag

Para explorar la unión de dos píxeles y la extracción central, abre el
[visor 3D](../3d/mecanismo.html) o la [lámina PDF](../3d/mecanismo.pdf).

## Actual — un archivo por pieza vigente

- **[actual/esclavo.scad](actual/esclavo.scad)** — píxel esclavo, detalle completo 10 mm (`variant`: detalle/explotada).
- **[actual/maestro.scad](actual/maestro.scad)** — píxel maestro, detalle completo 10 mm, cuatro bordes de acople.
- **[actual/usb.scad](actual/usb.scad)** — pasarela reversible. Elige `variant="cuatro"` o `"malla"` y ajusta `lado` y `retirada`. [Orientación y cotas](../docs/actual/usb.md).
- **[actual/extraccion.scad](actual/extraccion.scad)** — pareja rígida extraíble con huecos y 3×3 con centro levantado.
- **[actual/comun.scad](actual/comun.scad)** — parámetros y módulos compartidos; no se abre solo.
- [actual/modulo.scad](actual/modulo.scad) — envolvente externa de 1, 2 o 9 celdas, sin electrónica.
- Sondas y análisis en `actual/validacion-mecanica-probes.scad` y `actual/analisis_mecanica.py`.

## Cotas nominales en mm

El cuerpo mide **25 × 25 × 10**. El paso entre centros es de 25.
Los salientes del macho se miden desde el plano de cara. El origen vertical
es la base. `pixel_size` y `pixel_h` gobiernan el cuerpo en `comun.scad`.
Los encapsulados, el paso de los pines y los imanes tienen medidas propias.

| Elemento | Centro en Z | Intervalo vertical |
|---|---:|---:|
| Imán oeste | 3 | 1,50–4,50 |
| Acero este | 3 | 1,40–4,60 |
| Contactos | 5 | Punta Ø 0,70 |
| Imán norte | 7 | 5,50–8,50 |
| Acero sur de los píxeles | 7 | 5,40–8,60 |

El maestro lleva el grabado. El sur de la pasarela aloja el USB-C.
La guía mide 12 × 10 y sobresale 1,20. La ranura mide 12,60 de ancho
y 1,90 de fondo. El opal plano de 20 × 20 × 1 apoya sobre cuatro
salientes. Activar `second_diffuser=true` en maestro o esclavo para ensayar
la segunda lámina. [Cotas, márgenes y límites](../docs/actual/peso-y-mecanica.md).

## Verificación

Desde la raíz, con Python 3 y OpenSCAD 2021.01, ejecutar

```sh
python3 cad/actual/analisis_mecanica.py
python3 3d/actualizar_cotas.py --check
node --test 3d/tests/*.test.js
```

El análisis mide intersecciones en los tres modelos, acople y extracción.
Los controles positivos comprueban que se detectan los choques al bajar
el difusor 1 mm y al levantar el píxel sin retraer el pin. El contacto entre
caras tiene volumen cero. Los errores de OpenSCAD interrumpen la prueba.

El análisis falla ante cualquier intersección de las cajas de componentes.
Los tres modelos pasan con las posiciones nominales. Se comprueba también
el barrido del cable frente al perímetro de la malla y al maestro aislado.
No se comprueban pistas, soldaduras ni tolerancias reales.

`sh cad/actual/render-validacion.sh` ejecuta el análisis y guarda un informe
JSON, texto y los STL de conjunto en `cad/actual/render/`. Los PNG requieren
`xvfb-run`. Para exportar solo el difusor se puede ejecutar

```sh
openscad -D 'probe="difusor"' -o /tmp/difusor.stl cad/actual/validacion-mecanica-probes.scad
```

## Historia

El [análisis del prototipo de 7 mm](historia/analisis_mecanica_7mm.py)
se conserva para consultar los cálculos originales con imanes cilíndricos.


- **[historia/tacmag-monolito.scad](historia/tacmag-monolito.scad)** — monolito archivado íntegro, con variantes superadas (bisagra, rígido sin extracción, tiras, maquetas de módulos). No normativo.

Especificación: [../docs/actual/especificacion.md](../docs/actual/especificacion.md).
