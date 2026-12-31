# CAD TacMag

Para explorar la unión de dos píxeles y la extracción central, abre el
[visor 3D](../3d/mecanismo.html) o la [lámina PDF](../3d/mecanismo.pdf).

## Actual — un archivo por pieza vigente

- **[actual/esclavo.scad](actual/esclavo.scad)** — píxel esclavo, detalle completo 8,0 mm (`variant`: detalle/explotada).
- **[actual/maestro.scad](actual/maestro.scad)** — píxel maestro, detalle completo 8,0 mm, USB-C al sur.
- **[actual/extraccion.scad](actual/extraccion.scad)** — pareja rígida extraíble con huecos y 3×3 con centro levantado.
- **[actual/comun.scad](actual/comun.scad)** — parámetros y módulos compartidos; no se abre solo.
- Sondas y análisis en `actual/validacion-mecanica-probes.scad` y `actual/analisis_mecanica.py`.

## Historia

- **[historia/tacmag-monolito.scad](historia/tacmag-monolito.scad)** — monolito archivado íntegro, con variantes superadas (bisagra, rígido sin extracción, tiras, maquetas de módulos). No normativo.

Especificación: [../docs/actual/especificacion.md](../docs/actual/especificacion.md).
