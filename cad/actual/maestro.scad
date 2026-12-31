// ACTUAL — píxel maestro TacMag, detalle completo 25 × 25 × 10 mm.
// Cuatro bordes de acople. La pasarela externa está en usb.scad.
// variant: "detalle" (defecto) | "explotada"
include <comun.scad>
variant = "detalle"; // [detalle, explotada]
if (variant == "explotada") detail_exploded("maestro");
else detail_pixel("maestro");
