// Sondas de validación mecánica TacMag (2026-12-30).
// No modifica tacmag.scad: importa sus módulos con `use` y mide
// intersecciones (volumen > 0 = solape real, no simple contacto).
// Uso:
//   openscad -D probe='"inter-ew"' -o /tmp/inter-ew.stl \
//       cad/validacion-mecanica-probes.scad
// El volumen del STL resultante se calcula con cad/analisis_mecanica.py.
use <tacmag.scad>

probe = "pixel-rigido";

if (probe == "pixel-rigido") rigid_pixel();
else if (probe == "carcasa-esclavo") shell("esclavo");
else if (probe == "inter-ew")
    intersection() { rigid_pixel(); translate([20, 0, 0]) rigid_pixel(); }
else if (probe == "inter-ns")
    intersection() { rigid_pixel(); translate([0, 20, 0]) rigid_pixel(); }
else if (probe == "inter-diag")
    intersection() { rigid_pixel(); translate([20, 20, 0]) rigid_pixel(); }
else if (probe == "inter-ew-gap001")
    intersection() { rigid_pixel(); translate([20.01, 0, 0]) rigid_pixel(); }
else if (probe == "inter-ew-gap010")
    intersection() { rigid_pixel(); translate([20.10, 0, 0]) rigid_pixel(); }
else if (probe == "inter-ew-gap050")
    intersection() { rigid_pixel(); translate([20.50, 0, 0]) rigid_pixel(); }
else if (probe == "inter-ew-gap105")
    intersection() { rigid_pixel(); translate([21.05, 0, 0]) rigid_pixel(); }
else if (probe == "inter-ew-gap110")
    intersection() { rigid_pixel(); translate([21.10, 0, 0]) rigid_pixel(); }
else if (probe == "inter-ew-gap130")
    // Justo cuando la punta del nervio toca el plano de cara vecino:
    // si la intersección sale vacía, el bloqueo empieza aquí (gap=1,3).
    intersection() { rigid_pixel(); translate([21.30, 0, 0]) rigid_pixel(); }
else if (probe == "inter-macho-macho")
    // Píxel girado 180°: macho contra macho (debe bloquear, no encajar).
    intersection() {
        rotate([0, 0, 180]) rigid_pixel();
        translate([20, 0, 0]) rigid_pixel();
    }
else if (probe == "inter-hembra-hembra")
    intersection() {
        rigid_pixel();
        translate([20, 0, 0]) rotate([0, 0, 180]) rigid_pixel();
    }
else assert(false, str("probe desconocida: ", probe));

echo(str("PROBE ", probe));
