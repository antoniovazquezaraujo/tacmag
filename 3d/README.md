# TacMag en 3D

## Mecanismo y pasarela USB-C

Abre [index.html](index.html) desde la carpeta del proyecto para ver el modelo
de **25 × 25 × 10 mm**. Si descargas un único archivo desde GitHub, elige
[mecanismo.html](mecanismo.html). Incluye las mallas y funciona sin conexión
en un navegador con WebGL 2.
También hay una [lámina PDF](mecanismo.pdf) y una [vista previa](mecanismo.png).

- **Extracción**. Levanta el centro de una malla de 3 × 3. El corte lateral
  amplía los primeros 0,50 mm y se queda en esa posición al seguir subiendo.
- **Acople**. Acerca dos piezas. Usa **Ver ranura** para observar la cara
  opuesta y **Primer contacto** para localizar el inicio de la compresión.
- **Interior**. Separa las capas y activa **Segunda capa experimental** para ver la lámina de 0,30 mm dentro de la cámara óptica.
- **Imanes**. Oculta la carcasa para ver los bloques a dos alturas y las
  placas de acero de los bordes opuestos. El alzado acotado conserva la
  referencia de la base al girar y separar las piezas.

- **[USB-C](mecanismo.html?vista=4)**. Elige el borde y desliza la clavija.
  Desmarca la malla para acoplar la pasarela directamente al maestro.
  La [«L» grabada en el marco](orientacion.jpg) distingue al maestro
  de los ocho esclavos de marco liso.
  El PDF conserva las vistas del mecanismo del esclavo.

![Pasarela al sur de la malla](usb.png)

Arrastra para girar y usa la rueda o dos dedos para acercar la cámara.
**Perspectiva** muestra las piezas cercanas más grandes. **Ortográfica**
mantiene la escala a cualquier distancia. **Centrar** recupera el encuadre.

### Procedencia y límites

El visor y las dos páginas del PDF representan el píxel de detalle de
25 × 25 × 10 mm. La segunda página muestra las alturas y un corte del
difusor. El maestro, el esclavo y la extracción comparten las cotas de
[`comun.scad`](../cad/actual/comun.scad). El turquesa identifica la pieza
móvil y los imanes.

Tras cambiar el CAD, `python3 3d/actualizar_cotas.py` exporta con OpenSCAD
las cotas y las mallas de las piezas al HTML. Añade `--check`
para comprobar la sincronización sin escribir. Usar OpenSCAD 2021.01 para
repetir la triangulación. Los dibujos, el PDF y las vistas previas
requieren revisión manual. Las cajas de componentes caben en el modelo nominal. El movimiento es ilustrativo y falta la validación física.

## Maqueta anterior

[La vista original](../docs/historia/maqueta-3d.html) conserva las escenas de bisagra y módulos.
Algunas dimensiones y encajes corresponden a propuestas anteriores.

## Comprobaciones

Ejecuta `node --test 3d/tests/*.test.js` desde la raíz para comprobar las
escenas, los contactos y las proyecciones. Para revisar el renderizado,
abre el HTML en un navegador con WebGL 2 y alterna las dos cámaras.
