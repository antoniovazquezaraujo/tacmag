# TacMag en 3D

## Mecanismo del píxel esclavo

Abre [mecanismo.html](mecanismo.html) en un navegador con WebGL 2. Si estás
en GitHub, descarga el archivo primero. El modelo está incluido en el HTML.
También hay una [lámina PDF](mecanismo.pdf) y una [vista previa](mecanismo.png).

- **Extracción**. Levanta el centro de una malla de 3 × 3. El corte lateral
  amplía los primeros 0,50 mm y se queda en esa posición al seguir subiendo.
- **Acople**. Acerca dos piezas. Usa **Ver ranura** para observar la cara
  opuesta y **Primer contacto** para localizar el inicio de la compresión.
- **Interior**. Separa el difusor, el electrodo y la placa con sus componentes.
- **Imanes**. Oculta la carcasa para ver los bloques a dos alturas y las
  placas de acero de los bordes opuestos.

Arrastra para girar y usa la rueda o dos dedos para acercar la cámara.
**Perspectiva** muestra las piezas cercanas más grandes. **Ortográfica**
mantiene la escala a cualquier distancia. **Centrar** recupera el encuadre.

### Procedencia y límites

El visor y la lámina usan el modelo de detalle del esclavo de 8 mm de
[`cad/actual/comun.scad`](../cad/actual/comun.scad) en la revisión `8b897a1`.
Las escenas de unión y extracción repiten ese mismo píxel. La maqueta de
[`extraccion.scad`](../cad/actual/extraccion.scad) usa un cuerpo simplificado
de 7 mm. El color turquesa identifica la pieza móvil y los imanes.

Las mallas están guardadas en `data` dentro del HTML. Al cambiar el CAD hay
que revisar las mallas, las cotas del corte, la lámina y la vista previa.
Las posiciones de los componentes y los movimientos son ilustrativos.
La [especificación](../docs/actual/especificacion.md) recoge las decisiones
vigentes. Las fuerzas y tolerancias siguen pendientes de validación física.

## Maqueta anterior

[La vista original](index.html) conserva las escenas de bisagra y módulos.
Algunas dimensiones y encajes corresponden a propuestas anteriores.

## Comprobaciones

Ejecuta `node --test 3d/tests/*.test.js` desde la raíz para comprobar las
escenas, los contactos y las proyecciones. Para revisar el renderizado,
abre el HTML en un navegador con WebGL 2 y alterna las dos cámaras.
