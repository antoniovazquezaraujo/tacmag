// ACTUAL — píxel maestro TacMag, detalle completo 8,0 mm.
// OJO: USB-C sale por el sur y ese borde no acopla (ver comun.scad).
// variant: "detalle" (defecto) | "explotada"
include <comun.scad>
variant = "detalle"; // [detalle, explotada]
if (variant == "explotada") detail_exploded("maestro");
else detail_pixel("maestro");
