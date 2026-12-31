# CAD TacMag

Para explorar la unión de dos píxeles y la extracción central, abre el
[visor 3D](../3d/mecanismo.html) o la [lámina PDF](../3d/mecanismo.pdf).

## Actual — un archivo por pieza vigente

- **[actual/esclavo.scad](actual/esclavo.scad)** — píxel esclavo, detalle completo 8,0 mm (`variant`: detalle/explotada).
- **[actual/maestro.scad](actual/maestro.scad)** — píxel maestro, detalle completo 8,0 mm, USB-C al sur.
- **[actual/extraccion.scad](actual/extraccion.scad)** — pareja rígida extraíble con huecos y 3×3 con centro levantado.
- **[actual/comun.scad](actual/comun.scad)** — parámetros y módulos compartidos; no se abre solo.
- Sondas y análisis en `actual/validacion-mecanica-probes.scad` y `actual/analisis_mecanica.py`.

## Cotas nominales en mm

El cuerpo mide **20 × 20 × 8**. El paso entre centros es de 20. Las lengüetas
y las puntas sobresalen del cuerpo. El origen vertical es la cara inferior.

| Elemento | Centro en Z | Intervalo vertical |
|---|---:|---:|
| Imán oeste | 2,25 | 0,75–3,75 |
| Acero este | 2,25 | 0,65–3,85 |
| Contactos | 4,00 | Punta Ø 0,70 |
| Imán norte | 5,75 | 4,25–7,25 |
| Acero sur del esclavo | 5,75 | 4,15–7,35 |

El maestro actual tiene USB-C al sur. Los dos rebajes de la cara inferior
del difusor dejan 0,15 de holgura vertical sobre los imanes del norte y
0,60 de material. En la raíz de la lengüeta, dos chaflanes de 0,15 × 0,15
evitan que sus extremos compartan una arista con los imanes. La anchura
de guía sigue siendo 11,60 y el saliente sigue siendo 1,20.

## Verificación

Desde la raíz, con Python 3 y OpenSCAD 2021.01, ejecutar

```sh
python3 cad/actual/analisis_mecanica.py
python3 3d/actualizar_cotas.py --check
node --test 3d/tests/*.test.js
```

El análisis mide intersecciones en los dos modelos, acople y extracción.
Los controles positivos comprueban que se detectan los choques al quitar
los rebajes y al levantar el píxel sin retraer el pin. El contacto entre
caras tiene volumen cero. Los errores de OpenSCAD interrumpen la prueba.

Las cajas de los componentes siguen teniendo **5 solapes en el esclavo y 10
en el maestro**. A1–A4 son los 1206 y B1–B4 los 0805, en el orden del SCAD.
El análisis los enumera y falla ante cualquier pareja nueva o aumento de
volumen. Con `--strict` falla ante cualquier solape, incluidos los conocidos.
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
