// TacMag — CAD paramétrico inicial (OpenSCAD)
// ============================================================
// Maqueta mecánica para discutir aspecto, encajes y fabricación.
// NO es todavía un diseño listo para imprimir sin revisar tolerancias,
// electrónica real, polaridad de imanes y contactos.
//
// Uso: cambia `variant` y pulsa F5/F6 en OpenSCAD.
//   "esclavo"  píxel fino LED+táctil
//   "maestro"  píxel coordinador (más grueso, USB-C)
//   "usb"      píxel fino alimentado por USB-C
//   "bateria"  módulo batería no-pantalla (USB-C de carga + botón táctil)
//   "sonido"   módulo altavoz no-pantalla
//   "radio"    módulo radio opcional Wi-Fi/Bluetooth no-pantalla
//   "explotada" capas de un píxel esclavo separadas y etiquetables por color
//   "3x3"      conjunto tres en raya (maestro en el centro)
//   "modulos"  batería + maestro + sonido + radio en fila
//
// Unidades: milímetros. Eje Z hacia arriba (cara luminosa en +Z).

/* [Variante] */
variant = "esclavo"; // [esclavo, maestro, usb, bateria, sonido, radio, explotada, 3x3, modulos]
show_internals = true;   // PCB, LED, batería, altavoz, imanes y contactos
show_shell = true;       // carcasa
shell_alpha = 0.92;      // 1 = opaca; baja para ver el interior

/* [Píxel] */
pixel_size = 20;         // lado del píxel (2x2 cm)
corner_radius = 2.2;     // radio de esquinas en planta
wall = 1.2;              // grosor de pared lateral
floor_t = 1.0;           // suelo de la carcasa
top_t = 0.9;             // marco superior alrededor del difusor
slave_h = 7;             // grosor esclavo/USB
master_h = 10;           // grosor maestro
battery_h = 12;          // grosor módulo batería
sound_h = 10;            // grosor módulo sonido
radio_h = 10;            // grosor módulo radio opcional
gap = 0.6;               // separación visual entre piezas en conjuntos

/* [Difusor y luz] */
diffuser_size = 15.5;    // ventana luminosa cuadrada
diffuser_t = 1.0;        // grosor del difusor translúcido
diffuser_radius = 2.0;
led_size = 5.0;          // WS2812B 5050 aprox.
led_h = 1.6;
electrode_outer = 13.5;  // anillo capacitivo bajo el difusor
electrode_inner = 8.0;
electrode_t = 0.25;

/* [Electrónica] */
pcb_size = 16.8;
pcb_t = 1.0;
pcb_z = 2.2;             // altura de la cara inferior de la PCB
chip_size = 5.0;         // MCU píxel sin radio aprox. (referencia visual)
chip_h = 0.9;
touch_chip = [3.0, 3.0, 0.8]; // TTP223 aprox. en prototipo

/* [Imanes y contactos laterales] */
// Borde simétrico: + D GND D +  (duplicados + y D, masa central)
magnet_d = 4.0;          // imán cilíndrico por lado, eje horizontal
magnet_depth = 2.0;
magnet_offset = 7.4;     // distancia del centro a cada imán a lo largo del borde
contact_w = 1.5;         // ancho de cada contacto
contact_h = 2.2;         // alto de la ventana de contacto
contact_pitch = 2.3;     // separación entre centros de contacto
contact_depth = 0.8;
contact_z_ratio = 0.52;  // altura del centro de contactos / grosor

/* [Batería, sonido y radio] */
battery_size = [16, 14, 6];   // LiPo plana orientativa
speaker_d = 13;               // altavoz mini orientativo
speaker_h = 3.2;
speaker_hole_d = 1.1;
speaker_hole_pitch = 2.0;
battery_touch_d = 8.0;       // botón táctil superior: pulsación larga on/off
antenna_size = [14, 5];      // zona de antena del módulo radio (referencia)

/* [USB-C] */
usbc_w = 9.0;
usbc_h = 3.2;

/* [Tolerancias de impresión] */
fit_clearance = 0.25;    // holgura general de encaje
magnet_clearance = 0.15; // holgura del hueco del imán
diffuser_clearance = 0.2;

$fn = 48;
eps = 0.02;

// ---------- utilidades ----------
module rounded_rect_2d(w, d, r) {
    hull() {
        for (x = [-w/2 + r, w/2 - r])
            for (y = [-d/2 + r, d/2 - r])
                translate([x, y]) circle(r = r);
    }
}

module rounded_plate(w, d, h, r) {
    linear_extrude(height = h) rounded_rect_2d(w, d, r);
}

// Caja con cantos superiores biselados (ayuda al giro entre piezas).
module beveled_shell_body(size, h, r, bevel = 0.8) {
    hull() {
        rounded_plate(size, size, 0.1, r);
        translate([0, 0, h - bevel])
            rounded_plate(size, size, 0.1, r);
        translate([0, 0, h - 0.1])
            rounded_plate(size - 2*bevel, size - 2*bevel, 0.1, max(0.5, r - bevel));
    }
}

function height_for(kind) =
    kind == "maestro" ? master_h :
    kind == "bateria" ? battery_h :
    kind == "sonido"  ? sound_h :
    kind == "radio"   ? radio_h : slave_h;

function shell_color(kind) =
    kind == "maestro" ? [0.16, 0.18, 0.24] :
    kind == "bateria" ? [0.20, 0.42, 0.30] :
    kind == "sonido"  ? [0.45, 0.30, 0.55] :
    kind == "radio"   ? [0.20, 0.45, 0.65] :
    kind == "usb"     ? [0.25, 0.35, 0.55] :
                        [0.88, 0.89, 0.92];

// ---------- huecos laterales: imanes + contactos ----------
module side_features(h) {
    // Una cara (sur, y = -pixel/2). Se rota para las cuatro.
    // Huecos de imán: cilindros horizontales entrando desde la cara.
    for (x = [-magnet_offset, magnet_offset])
        translate([x, -pixel_size/2 - eps, h/2])
            rotate([-90, 0, 0])
                cylinder(h = magnet_depth + eps,
                         d = magnet_d + 2*magnet_clearance);
    // Ventanas de contacto + D GND D +
    for (i = [-2 : 2])
        translate([i * contact_pitch - contact_w/2,
                   -pixel_size/2 - eps,
                   h * contact_z_ratio - contact_h/2])
            cube([contact_w, contact_depth + 2*eps, contact_h]);
}

module all_side_features(h) {
    for (a = [0, 90, 180, 270])
        rotate([0, 0, a]) side_features(h);
}

// ---------- carcasa ----------
module shell(kind) {
    h = height_for(kind);
    color(concat(shell_color(kind), [shell_alpha]))
    difference() {
        beveled_shell_body(pixel_size, h, corner_radius);
        // Cavidad interior (deja marco superior que retiene el difusor)
        translate([0, 0, floor_t])
            rounded_plate(pixel_size - 2*wall, pixel_size - 2*wall,
                          h - floor_t - top_t, max(0.5, corner_radius - wall));
        // Ventana superior según tipo
        if (kind == "esclavo" || kind == "maestro" || kind == "usb") {
            translate([0, 0, h - top_t - eps])
                rounded_plate(diffuser_size + 2*diffuser_clearance,
                              diffuser_size + 2*diffuser_clearance,
                              top_t + 2*eps, diffuser_radius);
        }
        if (kind == "sonido") {
            // Rejilla de altavoz: agujeros en la cara superior
            for (x = [-3 : 3])
                for (y = [-3 : 3])
                    if (x*x + y*y <= 10)
                        translate([x * speaker_hole_pitch,
                                   y * speaker_hole_pitch, h - top_t - eps])
                            cylinder(h = top_t + 2*eps, d = speaker_hole_d);
        }
        if (kind == "bateria") {
            // Ventana de indicador de carga (4 puntos se modelan aparte)
            translate([-4.5, -6.1, h - top_t - eps])
                cube([9, 2.2, top_t + 2*eps]);
            // Botón táctil: rebaje circular distinguible al tacto
            translate([0, 2.5, h - 0.45])
                cylinder(h = 0.45 + eps, d = battery_touch_d);
        }
        if (kind == "radio") {
            // Ventana/zona de antena en la cara superior (sin metal encima)
            translate([-antenna_size[0]/2, 3.0, h - top_t - eps])
                cube([antenna_size[0], antenna_size[1], top_t + 2*eps]);
        }
        // USB-C cara sur: maestro/USB (alimentación+datos) y
        // batería (carga de la celda externa)
        if (kind == "maestro" || kind == "usb" || kind == "bateria") {
            translate([-usbc_w/2, -pixel_size/2 - eps, 1.4])
                cube([usbc_w, wall + 2*eps, usbc_h]);
        }
        all_side_features(h);
    }
}

// ---------- internos visibles ----------
module magnets_and_contacts(h) {
    for (a = [0, 90, 180, 270])
        rotate([0, 0, a]) {
            // Imanes (gris oscuro). La polaridad real se decide al montar:
            // caras enfrentadas deben atraerse en cualquier giro de 90°.
            color([0.25, 0.25, 0.28])
            for (x = [-magnet_offset, magnet_offset])
                translate([x, -pixel_size/2 + 0.15, h/2])
                    rotate([-90, 0, 0])
                        cylinder(h = magnet_depth - 0.15, d = magnet_d);
            // Contactos dorados + D GND D + (masa central más ancha visual)
            for (i = [-2 : 2]) {
                w = (i == 0) ? contact_w * 1.35 : contact_w;
                color(i == 0 ? [0.75, 0.62, 0.25] : [0.85, 0.68, 0.20])
                translate([i * contact_pitch - w/2,
                           -pixel_size/2 + 0.05,
                           h * contact_z_ratio - contact_h/2 + 0.15])
                    cube([w, contact_depth - 0.1, contact_h - 0.3]);
            }
        }
}

module pcb_and_chips(kind) {
    h = height_for(kind);
    // PCB
    color([0.05, 0.35, 0.18])
        translate([0, 0, pcb_z])
            rounded_plate(pcb_size, pcb_size, pcb_t, 1.2);
    // Microcontrolador (referencia de ocupación)
    color([0.08, 0.08, 0.10])
        translate([-chip_size/2 - 3.5, -chip_size/2 - 3.5, pcb_z + pcb_t])
            cube([chip_size, chip_size, chip_h]);
    // Chip táctil TTP223 (prototipo; el ESP32-C3 no trae tacto propio)
    if (kind == "esclavo" || kind == "maestro" || kind == "usb")
        color([0.12, 0.12, 0.16])
            translate([3.8, -5.2, pcb_z + pcb_t])
                cube(touch_chip);
}

module light_stack(kind) {
    h = height_for(kind);
    // LED central
    color([1.0, 0.85, 0.45])
        translate([-led_size/2, -led_size/2, pcb_z + pcb_t])
            cube([led_size, led_size, led_h]);
    // Electrodo capacitivo en anillo bajo el difusor
    color([0.72, 0.45, 0.20, 0.9])
        translate([0, 0, h - top_t - diffuser_t - electrode_t - 0.25])
            difference() {
                cylinder(h = electrode_t, d = electrode_outer);
                translate([0, 0, -eps])
                    cylinder(h = electrode_t + 2*eps, d = electrode_inner);
            }
    // Difusor translúcido
    color([1.0, 0.97, 0.88, 0.75])
        translate([0, 0, h - diffuser_t])
            rounded_plate(diffuser_size, diffuser_size, diffuser_t,
                          diffuser_radius);
}

module radio_internals() {
    // Módulo con radio + antena en la franja superior; único con Wi-Fi/BT.
    color([0.10, 0.25, 0.45])
        translate([-antenna_size[0]/2, 3.0, radio_h - top_t - 0.8])
            cube([antenna_size[0], antenna_size[1], 0.8]);
    color([0.08, 0.08, 0.10])
        translate([-4, -6, pcb_z + pcb_t]) cube([8, 8, 1.2]);
}

module battery_internals() {
    color([0.75, 0.78, 0.82])
        translate([-battery_size[0]/2, -battery_size[1]/2, floor_t + 0.4])
            cube(battery_size);
    // Indicador de carga: 4 puntos verdes en la ventana superior
    for (i = [0 : 3])
        color([0.25, 0.95, 0.45])
            translate([-3.6 + i * 2.4, -5.0, battery_h - top_t/2])
                cylinder(h = top_t/2, d = 1.5);
    // Electrodo del botón táctil (pulsación larga enciende/apaga)
    color([0.72, 0.45, 0.20, 0.9])
        translate([0, 2.5, battery_h - 0.65])
            cylinder(h = 0.25, d = battery_touch_d - 1.5);
}

module sound_internals() {
    // Altavoz cilíndrico bajo la rejilla
    color([0.15, 0.15, 0.18])
        translate([0, 0, sound_h - top_t - speaker_h - 0.3])
            cylinder(h = speaker_h, d = speaker_d);
    color([0.55, 0.58, 0.62])
        translate([0, 0, sound_h - top_t - speaker_h - 0.3])
            cylinder(h = 0.5, d = speaker_d * 0.55);
}

module module_piece(kind) {
    h = height_for(kind);
    if (show_shell) shell(kind);
    if (show_internals) {
        magnets_and_contacts(h);
        pcb_and_chips(kind);
        if (kind == "esclavo" || kind == "maestro" || kind == "usb")
            light_stack(kind);
        if (kind == "bateria") battery_internals();
        if (kind == "sonido") sound_internals();
        if (kind == "radio") radio_internals();
    }
}

// ---------- vista explotada de un píxel ----------
module exploded() {
    // Capas separadas en Z con la misma planta; colores = leyenda en docs.
    translate([0, 0, 26]) // difusor
        color([1.0, 0.97, 0.88, 0.8])
            rounded_plate(diffuser_size, diffuser_size, diffuser_t,
                          diffuser_radius);
    translate([0, 0, 21]) // electrodo capacitivo
        color([0.72, 0.45, 0.20])
            difference() {
                cylinder(h = electrode_t + 0.4, d = electrode_outer);
                translate([0, 0, -eps])
                    cylinder(h = electrode_t + 0.4 + 2*eps, d = electrode_inner);
            }
    translate([0, 0, 16]) // LED
        color([1.0, 0.85, 0.45])
            translate([-led_size/2, -led_size/2, 0])
                cube([led_size, led_size, led_h]);
    translate([0, 0, 10]) { // PCB con chips
        color([0.05, 0.35, 0.18])
            rounded_plate(pcb_size, pcb_size, pcb_t, 1.2);
        color([0.08, 0.08, 0.10])
            translate([-chip_size/2 - 3.5, -chip_size/2 - 3.5, pcb_t])
                cube([chip_size, chip_size, chip_h]);
        color([0.12, 0.12, 0.16])
            translate([3.8, -5.2, pcb_t]) cube(touch_chip);
    }
    // Base/carcasa con imanes y contactos
    shell("esclavo");
    magnets_and_contacts(slave_h);
}

// ---------- conjuntos ----------
module grid_3x3() {
    step = pixel_size + gap;
    for (x = [-1 : 1])
        for (y = [-1 : 1])
            translate([x * step, y * step, 0])
                module_piece((x == 0 && y == 0) ? "maestro" : "esclavo");
}

module modules_row() {
    step = pixel_size + gap;
    translate([-1.5 * step, 0, 0]) module_piece("bateria");
    translate([-0.5 * step, 0, 0]) module_piece("maestro");
    translate([ 0.5 * step, 0, 0]) module_piece("sonido");
    translate([ 1.5 * step, 0, 0]) module_piece("radio");
}

// ---------- selección ----------
if (variant == "explotada") exploded();
else if (variant == "3x3") grid_3x3();
else if (variant == "modulos") modules_row();
else module_piece(variant);

// Comprobaciones de cordura (se ven en la consola de OpenSCAD)
echo(str("TacMag CAD: variant=", variant,
         " pixel=", pixel_size, "mm",
         " esclavo_h=", slave_h, " maestro_h=", master_h,
         " bateria_h=", battery_h, " sonido_h=", sound_h,
         " radio_h=", radio_h));
assert(pixel_size >= 16, "Píxel demasiado pequeño para imanes/contactos actuales");
assert(magnet_offset + magnet_d/2 < pixel_size/2,
       "Los imanes se salen del borde");
assert(2*contact_pitch + contact_w/2 < magnet_offset - magnet_d/2,
       "Contactos e imanes se solapan en el borde");
