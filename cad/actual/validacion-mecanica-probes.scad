// Sondas de validación mecánica TacMag (2026-12-30).
// No modifica tacmag.scad: importa sus módulos con `use` y mide
// intersecciones (volumen > 0 = solape real, no simple contacto).
// Uso:
//   openscad -D probe='"inter-ew"' -o /tmp/inter-ew.stl \
//       cad/actual/validacion-mecanica-probes.scad
// El volumen del STL resultante se calcula con cad/actual/analisis_mecanica.py.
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
else if (probe == "inter-bajos-altos")
    // Esquinas del mismo píxel: elementos bajos (imanes oeste +
    // acero este, z=1,75) contra altos (imanes norte + acero sur,
    // z=5,25). Cubre los 4 cruces de esquina (NW imán-imán, NE/SW
    // imán-acero, SE acero-acero): debe ser vacío (sin archivo STL).
    // Con el diseño cilíndrico anterior a z=3,5 el cruce NW solo
    // ya daba 23,026 mm3.
    intersection() { rigid_elements_low(); rigid_elements_high(); }
else if (probe == "pixel-huecos") rigid_pixel(full = true, holes = true);
else if (probe == "inter-huecos-ew")
    // Pareja de huecos asentada a paso 20: solape debe ser 0.
    intersection() {
        rigid_pixel(full = true, holes = true);
        translate([20, 0, 0]) rigid_pixel(full = true, holes = true);
    }
else if (probe == "inter-huecos-lift05")
    // Vecino levantado 0,5 mm con la punta ya retraída por el
    // chaflán del detente: solape debe ser 0.
    intersection() {
        rigid_pixel(full = true, holes = true);
        translate([20, 0, 0.5])
            rigid_pixel(full = true, holes = true,
                        retract = 0.10); // = extract_hole_proud (use no importa variables)
    }
else if (probe == "inter-huecos-lift05-sin-retraer")
    // Lo mismo sin retraer: debe solapar (es el material que el
    // chaflán convierte en fuerza de retracción).
    intersection() {
        rigid_pixel(full = true, holes = true);
        translate([20, 0, 0.5]) rigid_pixel(full = true, holes = true);
    }
else if (probe == "inter-huecos-lift25")
    intersection() {
        rigid_pixel(full = true, holes = true);
        translate([20, 0, 2.5])
            rigid_pixel(full = true, holes = true,
                        retract = 0.10); // = extract_hole_proud (use no importa variables)
    }

else if (probe == "detalle-esclavo") detail_pixel("esclavo");
else if (probe == "detalle-maestro") detail_pixel("maestro");
else if (probe == "inter-detalle-bajos-altos")
    // Esquinas del detalle 7,5: bajos z=2,25 contra altos z=5,75.
    intersection() {
        union() { rigid_magnets_west(2.25); rigid_steel_east(2.25); }
        union() {
            rotate([0, 0, -90]) rigid_magnets_west(5.75);
            rotate([0, 0, -90]) rigid_steel_east(5.75);
        }
    }
else if (probe == "inter-detalle-electronica-carcasa-esclavo")
    intersection() {
        union() { detail_pcb("esclavo"); detail_components("esclavo");
                  detail_optics(); }
        detail_shell("esclavo");
    }
else if (probe == "inter-detalle-electronica-carcasa-maestro")
    intersection() {
        union() { detail_pcb("maestro"); detail_components("maestro");
                  detail_optics(); }
        detail_shell("maestro");
    }
else if (probe == "inter-detalle-mecanica-carcasa-esclavo")
    intersection() { detail_mechanics("esclavo"); detail_shell("esclavo"); }
else if (probe == "inter-detalle-mecanica-carcasa-maestro")
    intersection() { detail_mechanics("maestro"); detail_shell("maestro"); }
else if (probe == "inter-detalle-electronica-mecanica-esclavo")
    intersection() {
        union() { detail_pcb("esclavo"); detail_components("esclavo"); }
        detail_mechanics("esclavo");
    }
else if (probe == "inter-detalle-electronica-mecanica-maestro")
    intersection() {
        union() { detail_pcb("maestro"); detail_components("maestro"); }
        detail_mechanics("maestro");
    }
else assert(false, str("probe desconocida: ", probe));
echo(str("PROBE ", probe));
