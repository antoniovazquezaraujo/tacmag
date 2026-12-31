// ACTUAL — píxel esclavo TacMag, detalle completo 25 × 25 × 10 mm.
// variant: "detalle" (defecto) | "explotada"
include <comun.scad>
variant = "detalle"; // [detalle, explotada]
if (variant == "explotada") detail_exploded("esclavo");
else detail_pixel("esclavo");
