// Sondas de validación mecánica TacMag (2026-12-30).
// No modifica comun.scad: incluye sus módulos y cotas y mide
// intersecciones (volumen > 0 = solape real, no simple contacto).
// Uso:
//   openscad -D probe='"inter-ew"' -o /tmp/inter-ew.stl \
//       cad/actual/validacion-mecanica-probes.scad
// El volumen del STL resultante se calcula con cad/actual/analisis_mecanica.py.
include <comun.scad>
include <acople-usb.scad>
include <modulo-base.scad>

probe = "pixel-rigido";
function suffix(s, n) = [for (i = [len(s)-n : len(s)-1]) s[i]];
kind = suffix(probe, 3) == ["u","s","b"] ? "usb" :
    len(probe) >= 7 && suffix(probe, 7) == suffix("maestro", 7)
    ? "maestro" : "esclavo";

if (probe == "pixel-rigido") rigid_pixel();
else if (probe == "inter-ew")
    intersection() { rigid_pixel(); translate([pixel_size, 0, 0]) rigid_pixel(); }
else if (probe == "inter-ns")
    intersection() { rigid_pixel(); translate([0, pixel_size, 0]) rigid_pixel(); }
else if (probe == "inter-diag")
    intersection() { rigid_pixel(); translate([pixel_size, pixel_size, 0]) rigid_pixel(); }
else if (probe == "inter-ew-gap001")
    intersection() { rigid_pixel(); translate([pixel_size + 0.01, 0, 0]) rigid_pixel(); }
else if (probe == "inter-ew-gap010")
    intersection() { rigid_pixel(); translate([pixel_size + 0.10, 0, 0]) rigid_pixel(); }
else if (probe == "inter-ew-gap050")
    intersection() { rigid_pixel(); translate([pixel_size + 0.50, 0, 0]) rigid_pixel(); }
else if (probe == "inter-ew-gap105")
    intersection() { rigid_pixel(); translate([pixel_size + 1.05, 0, 0]) rigid_pixel(); }
else if (probe == "inter-ew-gap110")
    intersection() { rigid_pixel(); translate([pixel_size + 1.10, 0, 0]) rigid_pixel(); }
else if (probe == "inter-ew-gap130")
    intersection() { rigid_pixel(); translate([pixel_size + 1.30, 0, 0]) rigid_pixel(); }
else if (probe == "inter-macho-macho")
    // Píxel girado 180°: macho contra macho (debe bloquear, no encajar).
    intersection() {
        rotate([0, 0, 180]) rigid_pixel();
        translate([pixel_size, 0, 0]) rigid_pixel();
    }
else if (probe == "inter-hembra-hembra")
    intersection() {
        rigid_pixel();
        translate([pixel_size, 0, 0]) rotate([0, 0, 180]) rigid_pixel();
    }
else if (probe == "inter-bajos-altos")
    // Esquinas del mismo píxel: elementos bajos (imanes oeste +
    // acero este, z=3) contra altos (imanes norte + acero sur,
    // z=7). Cubre los 4 cruces de esquina (NW imán-imán, NE/SW
    // imán-acero, SE acero-acero): debe ser vacío (sin archivo STL).
    // Con el diseño cilíndrico anterior a z=3,5 el cruce NW solo
    // ya daba 23,026 mm3.
    intersection() { rigid_elements_low(); rigid_elements_high(); }
else if (probe == "pixel-huecos") rigid_pixel(full = true, holes = true);
else if (probe == "inter-huecos-ew")
    // Pareja de huecos asentada a paso 25: solape debe ser 0.
    intersection() {
        rigid_pixel(full = true, holes = true);
        translate([pixel_size, 0, 0]) rigid_pixel(full = true, holes = true);
    }
else if (probe == "inter-huecos-ns")
    intersection() {
        rigid_pixel(full = true, holes = true);
        translate([0, pixel_size, 0]) rigid_pixel(full = true, holes = true);
    }
else if (probe == "inter-huecos-lift05")
    // Vecino levantado 0,5 mm con la punta ya retraída por el
    // chaflán del detente: solape debe ser 0.
    intersection() {
        rigid_pixel(full = true, holes = true);
        translate([pixel_size, 0, 0.5])
            rigid_pixel(full = true, holes = true,
                        retract = extract_hole_proud);
    }
else if (probe == "inter-huecos-lift05-sin-retraer")
    // Lo mismo sin retraer: debe solapar (es el material que el
    // chaflán convierte en fuerza de retracción).
    intersection() {
        rigid_pixel(full = true, holes = true);
        translate([pixel_size, 0, 0.5]) rigid_pixel(full = true, holes = true);
    }
else if (probe == "inter-huecos-lift25")
    intersection() {
        rigid_pixel(full = true, holes = true);
        translate([pixel_size, 0, 2.5])
            rigid_pixel(full = true, holes = true,
                        retract = extract_hole_proud);
    }

else if (probe == "detalle-esclavo") detail_pixel("esclavo");
else if (probe == "detalle-maestro") detail_pixel("maestro");
else if (probe == "inter-detalle-bajos-altos")
    intersection() { rigid_elements_low(); rigid_elements_high(); }
else if (probe == "inter-detalle-holgura-difusor")
    // Espacio reservado al imán y a su holgura en los tres ejes.
    intersection() {
        detail_diffuser();
        translate([0, -rigid_magnet_pocket_clear, 0])
            rotate([0, 0, -90]) rigid_magnet_pockets_west(rigid_magnet_z_high);
    }
else if (probe == "control-difusor-bajo")
    intersection() { rigid_elements_high(); translate([0,0,-1]) detail_diffuser(); }
else if (probe == "inter-segunda-capa")
    intersection() {
        optical_sample();
        union() { detail_pixel("maestro"); detail_pixel("esclavo"); }
    }
else if (probe == "centro-05" || probe == "centro-50" || probe == "centro-fuera") {
    lift = probe == "centro-05" ? 0.5 : probe == "centro-50" ? pixel_h/2 : pixel_h+0.1;
    r = lift > rigid_rib_z + rigid_pogo_tip_d/2 ? 0 : extract_hole_proud;
    intersection() {
        translate([0,0,lift]) detail_pixel("maestro",r);
        union() for (v=usb_vectors) translate(pixel_size*v)
            rigid_pixel(full=true, holes=true, retract=(v.x==1 || v.y==-1) ? r : 0);
    }
}
else if (probe == "cotas")
    echo([pixel_size,pixel_h,rigid_magnet_z_low,rigid_rib_z,rigid_magnet_z_high,
          diffuser_size,detail_diffuser_t,diffuser_base_z-pocket_top,rigid_magnet_off,
          mix_height,plug_clearance,detail_pcb_size,plug_axis]);
else if (probe == "mag") rigid_magnets_west(rigid_magnet_z_low);
else if (probe == "steel") rigid_steel_east(rigid_magnet_z_low);
else if (probe == "board") detail_pcb("esclavo");
else if (probe == "screws") detail_screws();
else if (probe == "ring") detail_electrode();
else if (probe == "sample") optical_sample();
else if (probe == "barrel" || probe == "tip") rigid_male_west(full=true,group=probe);
else if (probe == "yoke" || probe == "pads" || probe == "socket")
    rigid_female_lining_east(full=true,holes=true,group=probe);
else if (probe == "LED" || probe == "MCU" || probe == "Regulador" || probe == "eFuse" || probe == "Guarda")
    detail_components("esclavo",group=probe);
else if (probe == "mcu-maestro") detail_components("maestro",group="MCU");
else if (probe == "Tacto" || probe == "Cristal") detail_components("maestro",group=probe);
else if (probe == "marco") detail_shell("esclavo");
else if (probe == "marco-maestro") detail_shell("maestro");
else if (probe == "difusor") detail_diffuser();
else if (probe == "lengueta") rigid_tongue(full = true);
else if (probe == str("componentes-", kind)) detail_components(kind, report = true);
else if (probe == str("inter-detalle-optica-mecanica-", kind))
    intersection() { detail_cover(kind); detail_mechanics(kind); }
else if (probe == str("inter-detalle-optica-electronica-", kind))
    intersection() { detail_cover(kind); electronics(); }
else if (probe == str("inter-detalle-electronica-carcasa-", kind))
    intersection() {
        union() { electronics(); detail_cover(kind); }
        detail_shell(kind);
    }
else if (probe == str("inter-detalle-mecanica-carcasa-", kind))
    intersection() { detail_mechanics(kind); detail_shell(kind); }
else if (probe == str("inter-detalle-electronica-mecanica-", kind))
    intersection() { electronics(); detail_mechanics(kind); }
else if (probe == "usb-shell") detail_shell("usb");
else if (probe == "usb-metal") detail_mechanics("usb");
else if (probe == "usb-board") detail_pcb("usb");
else if (probe == "usb-parts") detail_components("usb");
else if (probe == "usb-plug") translate([0,pixel_size,0]) usb_plug();
else if (probe == "pasivos-a") detail_components("esclavo", group="A");
else if (probe == "pasivos-b") detail_components("esclavo", group="B");
else if (probe == "inter-usb-perimetro") {
    // La caja incluye los nueve cuerpos y salientes de la malla.
    intersection() {
        translate([0,0,pixel_h/2])
            cube([3*pixel_size+4,3*pixel_size+4,pixel_h],center=true);
        union() for (i=[0:3]) usb_place(i,2*pixel_size)
            hull() { usb_plug(); usb_plug(15); }
    }
}
else if (probe == "inter-usb-placa")
    intersection() { detail_pcb("usb"); detail_components("usb"); }
else if (probe == "inter-usb-clavija")
    intersection() { detail_pixel("usb"); usb_plug(); }
else if (probe=="inter-modulo-doble")
    intersection() {
        modulo_base(2);
        union() for (v=[[-1,0,0],[2,0,0],[0,1,0],[1,1,0],[0,-1,0],[1,-1,0]])
            translate(v*pixel_size) rigid_pixel(full=true,holes=true);
    }
else if (probe == "inter-maestro-centro")
    intersection() {
        detail_pixel("maestro");
        union() for (v=usb_vectors) translate(pixel_size*v) detail_pixel("esclavo");
    }
else if (probe == "usb-norte" || probe == "usb-este" ||
         probe == "usb-sur" || probe == "usb-oeste") {
    for (i=[0:3]) if (probe == str("usb-",usb_sides[i]))
        intersection() {
            detail_pixel("maestro");
            usb_place(i) union() {
                detail_pixel("usb");
                // Envolvente exterior del cable durante toda la retirada.
                hull() { usb_plug(); usb_plug(15); }
            }
        }
} else assert(false, str("probe desconocida: ", probe));

module electronics() {
    detail_pcb(kind);
    detail_components(kind);
}
