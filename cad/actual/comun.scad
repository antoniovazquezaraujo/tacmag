// ACTUAL — base común CAD TacMag (2026-12-31).
// Parámetros y módulos compartidos por las piezas vigentes:
// esclavo.scad, maestro.scad y extraccion.scad. Las variantes
// superadas (bisagra, rígido sin extracción, tiras, maquetas de
// módulos) viven solo en ../historia/tacmag-monolito.scad.
// Especificación: docs/actual/especificacion.md
// Unidades: milímetros. Z hacia arriba, cara luminosa en +Z.

shell_alpha = 0.92;      // 1 = opaca; baja para ver el interior

/* [Píxel] */
pixel_size = 20;         // lado del píxel (2x2 cm)
pixel_h = 8;             // altura de maestro, esclavo y maqueta de extracción
rigid_rib_z = pixel_h/2; // centros de los contactos
magnet_z_offset = 1.75;  // distancia al plano medio, simétrica al voltear
rigid_magnet_z_low = rigid_rib_z - magnet_z_offset;  // oeste y este
rigid_magnet_z_high = rigid_rib_z + magnet_z_offset; // norte y sur

/* [Difusor y luz] */
diffuser_size = 15.5;
diffuser_radius = 2.0;
electrode_outer = 13.5;
electrode_inner = 8.0;

/* [Rígido macho/hembra sin giro] */
// Decisión de Antonio (2026-12-29): primero probar la idea con píxeles
// pegados y sin giro; la bisagra queda para después. Norte/oeste macho:
// nervio somero con contactos en la punta e imanes a ras de cara.
// Este/sur hembra: ranura con pistas sobre acero en el fondo y placas
// de acero a ras. Las caras planas se tocan: paso entre centros = 20.
// Corrección 2026-12-30 (la pareja anterior no cerraba: el disco de
// acero Ø3,4 a ±8 invadía la boca de la ranura ±7,2 y chocaba con el
// nervio de 14 mm cuando quedaban 1,3 mm entre caras). Nuevo reparto
// del borde de 20 mm: nervio corto de 11,6 + contactos a paso 2,3 en
// el centro e imán/acero fuera del paso del nervio.
// Segunda corrección 2026-12-30 (esquinas): con imanes cilíndricos
// Ø4x3 a ±7,8 y z=3,5 en los cuatro bordes, los elementos
// perpendiculares se intersectaban DENTRO del mismo píxel (esquina
// noroeste imán-imán: 23,026 mm³; noreste/suroeste imán-acero:
// 3,273 mm³ cada una; sureste acero-acero: 0,854 mm³). Ahora el
// imán es de BLOQUE 4,0 (ancho en el borde) x 3,0 (alto z) x 3,0
// (profundidad axial) y las cotas z se escalonan por orientación:
// oeste/este bajos (centro z=2,25; imán 0,75-3,75) y norte/sur
// altos (centro z=5,75; imán 4,25-7,25), así en cada esquina un
// elemento va bajo y el perpendicular alto, sin solape. La placa
// de acero pasa a rectangular 3,6 (ancho) x 3,2 (alto) x 0,8, con
// centro a 8,1 (de 6,3 a 9,9: fuera del paso del nervio ±5,8 más
// su juego 0,3) y la misma z que el imán al que se enfrenta.
// Contactos elásticos: pogo (o lámina equivalente) en el macho con
// compresión nominal explícita; el modelo se dibuja ACOPLADO, es
// decir con el pogo ya comprimido rigid_spring_deflection.
rigid_corner_r = 1.2;    // esquina del píxel rígido (cara plana a ±8,8)
rigid_rib_len = 11.6;    // longitud del nervio macho (antes 14,0)
rigid_rib_h = 3.0;       // solo para la sonda de nervio corto
rigid_rib_out = 1.2;     // cuánto sobresale el nervio de la cara macho
rigid_rib_chamfer = 0.4; // chaflán 45° de la punta del nervio
rigid_groove_depth = 1.9;// profundidad de la ranura hembra
rigid_groove_clear = 0.3;// holgura nervio->ranura por lado (impresión FDM)
rigid_groove_flare = 0.3;// abocardado de la boca de la ranura (z; en
                         // los extremos vale rigid_groove_flare_y)
rigid_groove_flare_y = 0.2;
rigid_track_w = 1.55;    // ancho de cada pad hembra + GND D GND +
rigid_track_pitch = 2.3; // separación entre centros de contacto
rigid_pad_t = 0.1;       // grosor del pad hembra sobre el yugo
rigid_yoke_t = 0.4;      // chapa/yugo de acero del fondo de la ranura
// Contacto elástico macho (pogo de baja fuerza o lámina equivalente):
rigid_spring_free_proud = 0.55; // lo que sobresale libre de la punta
                                // del nervio (alcance libre 1,75)
rigid_spring_deflection = 0.35; // compresión nominal con caras a 0
rigid_spring_travel_max = 0.70; // recorrido útil máximo del pogo
rigid_spring_force_n = 0.25;    // fuerza máx. a especificar por contacto
rigid_pogo_barrel_d = 1.1;      // barril del pogo (empotrado en el nervio)
rigid_pogo_tip_d = 0.7;         // punta móvil del pogo
// Imán/acero de bloque escalonados en z (ver cabecera del bloque y
// docs/actual/peso-y-mecanica.md). Antes: cilindro Ø4x3 contra acero en D
// Ø4,2x0,8, todo a z=3,5, con cruces en las esquinas del píxel.
rigid_magnet_w = 4.0;    // ancho del bloque a lo largo del borde
rigid_magnet_h = 3.0;    // alto del bloque en z
rigid_magnet_t = 3.0;    // profundidad axial del bloque (a ras de cara)
rigid_magnet_off = 7.8;  // distancia del centro a cada imán (2 por borde)
rigid_steel_w = 3.6;     // ancho de la placa a lo largo del borde
rigid_steel_h = 3.2;     // alto de la placa en z
rigid_steel_t = 0.8;     // grosor axial de la placa (antes 0,25: saturaba)
rigid_steel_off = 8.1;   // centro de la placa: de 6,3 a 9,9, fuera del
                         // paso del nervio (±5,8) + juego (0,3) + 0,2
rigid_magnet_pocket_clear = 0.15; // holgura del bolsillo del imán
rigid_steel_pocket_clear = 0.10;  // holgura del bolsillo del acero
rigid_face_gap = 0;      // hueco diseñado entre caras acopladas
// Extracción central (2026-12-30, problema detectado por Antonio):
// con lengüeta de 3 mm en ranura con labio arriba y abajo, un píxel
// central no puede salir en vertical (bloquea a los 0,3 mm de juego)
// ni deslizar en el plano (cada dirección la cierra la lengüeta
// opuesta): cambiarlo obligaría a desmontar una fila/columna.
// Solución: lengüeta y ranura A TODA LA ALTURA (cola de milano en
// planta). El encaje sigue alineando en el plano y los imanes dan el
// registro en z; el píxel central desliza en vertical contra la
// fricción magnética y los pogo recorren pads verticales sin puentear.
extract_mouth_flare = 0.4; // abocardado en y de la boca sup./inf. de
                           // la ranura, en los últimos extract_mouth_h
extract_mouth_h = 1.2;     // alto del abocardado de boca
extract_lift = 5;          // cuánto se levanta el centro en la variante
                           // de validación (8 = totalmente fuera)
// Huecos hembra en vez de tiras (propuesta de Antonio, 2026-12-30):
// no hace falta mantener contacto mientras se arrastra. El pad existe
// solo en la posición asentada y una placa aislante con un hueco por
// contacto, achaflanado, hace de detente: al levantar, el chaflán
// obliga a la punta del pogo a retraerse por presión (compresión
// extra = extract_hole_proud) y luego desliza sobre el aislante, ya
// sin contacto. La placa real sería más gruesa, embutida en el yugo;
// lo que manda es su plano frontal, extract_hole_proud por delante
// del pad (y 0,10 por detrás de la punta de la lengüeta vecina).
extract_hole_proud = 0.10; // detente: compresión extra al salir
extract_hole_w = 1.4;      // ancho del hueco (punta Ø0,7 + juego
                           // lateral 0,3 por lado + margen)
extract_hole_h_back = 1.3; // alto del hueco junto al pad (juego en
                           // z de ±0,3 sobre la punta Ø0,7)
extract_hole_flare = 0.2;  // chaflán: el hueco se abre esto por lado
                           // (z e y) entre el pad y el frente
extract_pad_h = 2.4;       // alto del pad asentado (ya no tira)

/* [Tolerancias de impresión] */
diffuser_clearance = 0.2;

$fn = 48;
eps = 0.02;


// ---------- utilidades ----------
rigid_tracks = ["+", "GND", "D", "GND", "+"];
function track_color(i) =
    rigid_tracks[i+2] == "GND" ? [0.72, 0.55, 0.18] : [0.90, 0.70, 0.22]; // GND / + y D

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

function shell_color(kind) =
    kind == "maestro" ? [0.16, 0.18, 0.24] :
    kind == "bateria" ? [0.20, 0.42, 0.30] :
    kind == "sonido"  ? [0.45, 0.30, 0.55] :
    kind == "radio"   ? [0.20, 0.45, 0.65] :
    kind == "usb"     ? [0.25, 0.35, 0.55] :
                        [0.88, 0.89, 0.92];


// ---------- rígido macho/hembra sin giro (decisión de Antonio) ----------
// Sin alivios ni eje: el nervio macho entra en la ranura hembra, las
// caras planas quedan pegadas (paso 20, difusor completo de 15,5) y los
// pogo elásticos de la punta del nervio quedan comprimidos 0,35 mm
// contra los pads del fondo de la ranura en el modelo; los aprieta
// la atracción del imán de bloque 4x3x3 (macho) contra la placa
// rectangular de acero (hembra), fuera del paso del nervio para que
// las caras cierren. Imanes/acero van escalonados en z por
// orientación (oeste/este bajos, norte/sur altos) para que los
// elementos perpendiculares no se crucen en las esquinas.
// Orientación fija,
// igual que la bisagra: macho norte/oeste, hembra este/sur.

// Imanes de bloque de UN borde macho (oeste en local; el norte es
// este mismo módulo rotado -90°). z = cota central de los bloques.
module rigid_magnets_west(z) {
    // A ras de la cara, a ambos lados del nervio (borde interior a
    // 5,8 = extremo del nervio, sin invadirlo; exterior a 9,8).
    color([0.25, 0.25, 0.28])
    for (s = [-1, 1])
        translate([-pixel_size/2,
                   s * rigid_magnet_off - rigid_magnet_w/2,
                   z - rigid_magnet_h/2])
            cube([rigid_magnet_t, rigid_magnet_w, rigid_magnet_h]);
}

// Bolsillos rectangulares de esos imanes (a restar de la carcasa),
// con holgura rigid_magnet_pocket_clear por lado en ancho y alto.
module rigid_magnet_pockets_west(z) {
    for (s = [-1, 1])
        translate([-pixel_size/2 - eps,
                   s * rigid_magnet_off
                       - (rigid_magnet_w
                          + 2*rigid_magnet_pocket_clear)/2,
                   z - (rigid_magnet_h
                        + 2*rigid_magnet_pocket_clear)/2])
            cube([rigid_magnet_t + eps,
                  rigid_magnet_w + 2*rigid_magnet_pocket_clear,
                  rigid_magnet_h + 2*rigid_magnet_pocket_clear]);
}

// Placas de acero de UN borde hembra (este en local; el sur es este
// mismo módulo rotado -90°), a ras de la cara y a la misma z que el
// imán vecino al que se enfrentan.
module rigid_steel_east(z) {
    color([0.55, 0.58, 0.62])
    for (s = [-1, 1])
        translate([pixel_size/2 - rigid_steel_t,
                   s * rigid_steel_off - rigid_steel_w/2,
                   z - rigid_steel_h/2])
            cube([rigid_steel_t, rigid_steel_w, rigid_steel_h]);
}

// Bolsillos rectangulares de esas placas (a restar de la carcasa),
// con holgura rigid_steel_pocket_clear por lado en ancho y alto.
module rigid_steel_pockets_east(z) {
    for (s = [-1, 1])
        translate([pixel_size/2 - rigid_steel_t,
                   s * rigid_steel_off
                       - (rigid_steel_w
                          + 2*rigid_steel_pocket_clear)/2,
                   z - (rigid_steel_h
                        + 2*rigid_steel_pocket_clear)/2])
            cube([rigid_steel_t + eps,
                  rigid_steel_w + 2*rigid_steel_pocket_clear,
                  rigid_steel_h + 2*rigid_steel_pocket_clear]);
}

// Conjuntos bajo/alto del píxel: en cada esquina se cruzan un
// elemento bajo y uno alto, nunca dos a la misma cota. Las sondas
// de validación intersectan estos dos conjuntos (debe dar vacío).
module rigid_elements_low() {
    rigid_magnets_west(rigid_magnet_z_low); // imanes oeste
    rigid_steel_east(rigid_magnet_z_low);   // acero este
}
module rigid_elements_high(south = true) {
    rotate([0, 0, -90]) rigid_magnets_west(rigid_magnet_z_high); // norte
    if (south) rotate([0, 0, -90]) rigid_steel_east(rigid_magnet_z_high);
}

// Nervio/lengüeta macho oeste + pogo (los imanes van aparte, en
// rigid_elements_low/high, por el escalonado en z).
module rigid_tongue(full = false, h = pixel_h, rib_z = rigid_rib_z) {
    // Nervio somero sobresaliendo de la cara oeste, con chaflán de
    // entrada en la punta (hull base->punta reducida en largo/alto).
    // full=true: lengüeta a toda la altura (extracción vertical);
    // el chaflán de punta queda en los extremos z como guía de entrada.
    rib_z0 = full ? 0 : rib_z - rigid_rib_h/2;
    rib_h  = full ? h : rigid_rib_h;
    color(concat(shell_color("esclavo"), [shell_alpha]))
    difference() {
    hull() {
        translate([-pixel_size/2 - 0.6,
                   -rigid_rib_len/2, rib_z0])
            cube([0.6,
                  rigid_rib_len, rib_h]);
        translate([-pixel_size/2 - rigid_rib_out,
                   -(rigid_rib_len/2 - rigid_rib_chamfer),
                   rib_z0 + rigid_rib_chamfer])
            cube([0.2, rigid_rib_len - 2*rigid_rib_chamfer,
                  rib_h - 2*rigid_rib_chamfer]);
    }
    // En la raíz, el extremo de la lengüeta y el imán se tocaban
    // solo por una arista. Chaflán interior de 0,15 × 0,15 mm en
    // planta. Se conserva el ancho de guía y el saliente nominal.
    for (side = [-1, 1])
        translate([-pixel_size/2, side*rigid_rib_len/2, rib_z0 - eps])
            scale([1, side, 1])
                linear_extrude(height = rib_h + 2*eps)
                    polygon([[eps, eps], [-rigid_magnet_pocket_clear - eps, eps],
                             [eps, -rigid_magnet_pocket_clear - eps]]);
    // Alojamientos de los barriles pogo (sin esto el barril quedaba
    // embutido en el sólido de la lengüeta: solape interno del modelo)
    for (i = [-2 : 2])
        translate([-pixel_size/2 - rigid_rib_out - eps,
                   i * rigid_track_pitch, rib_z])
            rotate([0, 90, 0])
                cylinder(h = 3.5 + eps, d = rigid_pogo_barrel_d + 0.1);
    }
}

module rigid_male_west(full = false, retract = 0, h = pixel_h, rib_z = rigid_rib_z) {
    rigid_tongue(full, h, rib_z);
    // Contactos elásticos + GND D GND +: pogo de baja fuerza (o lámina
    // equivalente con el mismo recorrido) empotrado en el nervio.
    // Libre sobresale rigid_spring_free_proud de la punta; el modelo
    // lo dibuja comprimido rigid_spring_deflection (estado acoplado,
    // caras a rigid_face_gap), tocando el pad hembra sin solaparlo.
    // retract: retracción extra de la punta (salida del detente de
    // huecos al extraer; lo usan las sondas de validación).
    proud = rigid_spring_free_proud - rigid_spring_deflection - retract;
    for (i = [-2 : 2]) {
        // Barril (empotrado: de la punta del nervio hacia el interior)
        color([0.35, 0.35, 0.38])
            translate([-pixel_size/2 - rigid_rib_out,
                       i * rigid_track_pitch, rib_z])
                rotate([0, 90, 0])
                    cylinder(h = 3.5, d = rigid_pogo_barrel_d);
        // Punta móvil dorada, comprimida en el estado dibujado
        color(track_color(i))
            translate([-pixel_size/2 - rigid_rib_out - proud,
                       i * rigid_track_pitch, rib_z])
                rotate([0, 90, 0])
                    cylinder(h = proud + 0.3, d = rigid_pogo_tip_d);
    }
}

// Ranura hembra del borde este (hueco a restar de la carcasa), con
// boca abocardada para autocentrar el nervio al acoplar a ciegas.
module rigid_female_cut_east(full = false, h = pixel_h) {
    if (full) {
        // Ranura a toda la altura, abierta por arriba y por abajo:
        // sin labio en z, la lengüeta vecina desliza en vertical.
        // Bocas abocardadas en y para guiar la entrada a ciegas.
        slot_half = rigid_rib_len/2 + rigid_groove_clear;
        translate([pixel_size/2 - rigid_groove_depth, -slot_half, -eps])
            cube([rigid_groove_depth + eps, 2*slot_half, h + 2*eps]);
        for (top = [true, false])
            hull() {
                translate([pixel_size/2 - rigid_groove_depth, -slot_half,
                           top ? h - extract_mouth_h : 0])
                    cube([rigid_groove_depth + eps, 2*slot_half, 0.01]);
                translate([pixel_size/2 - rigid_groove_depth,
                           -(slot_half + extract_mouth_flare),
                           top ? h - 0.01 : -eps])
                    cube([rigid_groove_depth + eps,
                          2*(slot_half + extract_mouth_flare), 0.01 + eps]);
            }
    } else hull() {
        // Fondo de la ranura (sección nominal + holgura por lado)
        translate([pixel_size/2 - rigid_groove_depth,
                   -(rigid_rib_len/2 + rigid_groove_clear),
                   rigid_rib_z - rigid_rib_h/2 - rigid_groove_clear])
            cube([rigid_groove_depth - rigid_groove_flare,
                  rigid_rib_len + 2*rigid_groove_clear,
                  rigid_rib_h + 2*rigid_groove_clear]);
        // Boca abocardada en el plano de cara
        translate([pixel_size/2 - 0.01,
                   -(rigid_rib_len/2 + rigid_groove_clear
                     + rigid_groove_flare_y),
                   rigid_rib_z - rigid_rib_h/2 - rigid_groove_clear
                   - rigid_groove_flare])
            cube([0.01 + eps,
                  rigid_rib_len + 2*(rigid_groove_clear
                                     + rigid_groove_flare_y),
                  rigid_rib_h + 2*(rigid_groove_clear
                                   + rigid_groove_flare)]);
    }
}

// Yugo de acero del fondo + pads de la ranura este (las placas de
// acero a ras van aparte, en rigid_elements_low/high, por el
// escalonado en z; su borde interior a 6,3 queda fuera del paso del
// nervio con su juego lateral máximo, y las caras cierran a
// rigid_face_gap).
module rigid_female_lining_east(full = false, holes = false, h = pixel_h, rib_z = rigid_rib_z) {
    // Yugo de acero en el fondo (respalda los pads; en la carcasa real
    // debería unirse por dentro a las placas como retorno de flujo)
    color([0.55, 0.58, 0.62])
        translate([pixel_size/2 - rigid_groove_depth, -rigid_rib_len/2,
                   full ? 0 : rib_z - rigid_rib_h/2])
            cube([rigid_yoke_t, rigid_rib_len,
                  full ? h : rigid_rib_h]);
    // Pads + GND D GND + enfrentados a los pogo del nervio. Su cara está
    // a groove_depth - yoke_t - pad_t = 1,4 mm tras el plano de cara;
    // la punta del pogo comprimida llega a rib_out + proud = 1,4 mm
    // del plano macho: contacto exacto con compresión 0,35 mm.
    for (i = [-2 : 2]) {
        w = (abs(i) == 1) ? rigid_track_w * 1.2 : rigid_track_w; // GND
        // full=true: pad como tira vertical a toda la altura; al
        // extraer, la punta del pogo recorre su propio pad (sin
        // puentear vecinos ni tocar el yugo) hasta salir por arriba.
        // holes=true: pad solo en la posición asentada; fuera de ahí
        // manda la placa aislante con huecos (abajo).
        color(track_color(i))
            translate([pixel_size/2 - rigid_groove_depth + rigid_yoke_t,
                       i * rigid_track_pitch - w/2,
                       holes ? rib_z - extract_pad_h/2 :
                       full ? 0 : rib_z - rigid_rib_h/2 + 0.3])
                cube([rigid_pad_t, w,
                      holes ? extract_pad_h :
                      full ? h : rigid_rib_h - 0.6]);
    }
    if (holes) {
        // Placa aislante a toda la altura con un hueco achaflanado
        // por contacto. Su frente queda extract_hole_proud por
        // delante del pad: asentada, la punta del pogo entra en el
        // hueco y toca el pad; al levantar, el chaflán superior la
        // obliga a retraerse esa distancia y el contacto se abre a
        // los ~0,5 mm, sin arrastrar sobre el pad. Entre huecos
        // quedan 0,9 mm de aislante: la punta (Ø0,7, juego lateral
        // 0,3) no puede puentear al vecino al salir.
        pad_x = pixel_size/2 - rigid_groove_depth + rigid_yoke_t
                + rigid_pad_t;
        color([0.16, 0.16, 0.20])
        difference() {
            translate([pad_x, -rigid_rib_len/2, 0])
                cube([extract_hole_proud, rigid_rib_len, h]);
            for (i = [-2 : 2])
                hull() {
                    // Boca junto al pad
                    translate([pad_x - eps,
                               i * rigid_track_pitch - extract_hole_w/2,
                               rib_z - extract_hole_h_back/2])
                        cube([eps, extract_hole_w, extract_hole_h_back]);
                    // Boca frontal, abierta por el chaflán
                    translate([pad_x + extract_hole_proud,
                               i * rigid_track_pitch
                                   - (extract_hole_w/2 + extract_hole_flare),
                               rib_z
                                   - (extract_hole_h_back/2
                                      + extract_hole_flare)])
                        cube([eps,
                              extract_hole_w + 2*extract_hole_flare,
                              extract_hole_h_back
                                  + 2*extract_hole_flare]);
                }
        }
    }
}

// Grabado en el marco, en la esquina donde se encuentran los dos machos.
// Los flancos a 45° hacen visible la marca sin pintura ni salientes.
mark_depth = 0.15;
mark_width = 0.50;
mark_arm = 2.2; // distancia entre centros de los extremos redondeados
mark_inset = 1.1;

module orientation_mark() {
    corner = pixel_size/2 - mark_inset;
    translate([-corner, corner, pixel_h - mark_depth])
        for (dir = [[1,0,0], [0,-1,0]])
            hull()
                for (d = [0, mark_arm])
                    translate(d * dir)
                        cylinder(h = mark_depth + eps, r1 = mark_width/2 - mark_depth,
                                 r2 = mark_width/2 + eps, $fn = 16);
}

module rigid_pixel(center = false, full = false, holes = false,
                   retract = 0) {
    // La extracción usa las mismas piezas de detalle, sin electrónica.
    if (full && holes) {
        detail_shell("esclavo", center);
        detail_mechanics("esclavo", retract);
        detail_optics();
    } else rigid_fixture(center, full, retract);
}

// Sondas históricas de nervio corto y pistas continuas.
module rigid_fixture(center, full, retract) {
    color(concat(center ? shell_color("maestro") : shell_color("esclavo"),
                 [shell_alpha]))
    difference() {
        rounded_plate(pixel_size, pixel_size, pixel_h, rigid_corner_r);
        if (center) orientation_mark();
        rigid_female_cut_east(full);                    // este hembra
        rotate([0, 0, -90]) rigid_female_cut_east(full); // sur hembra
        // Bolsillos rectangulares de imán (oeste bajo / norte alto)
        // y de acero (este bajo / sur alto), con su holgura: sin
        // ellos los elementos quedaban embutidos en el sólido de la
        // carcasa. Con el escalonado en z tampoco los bolsillos se
        // cruzan en las esquinas (hueco en z de 0,10 entre el techo
        // del bolsillo bajo y el suelo del alto; ver asserts).
        rigid_magnet_pockets_west(rigid_magnet_z_low);
        rotate([0, 0, -90])
            rigid_magnet_pockets_west(rigid_magnet_z_high);
        rigid_steel_pockets_east(rigid_magnet_z_low);
        rotate([0, 0, -90])
            rigid_steel_pockets_east(rigid_magnet_z_high);
    }
    color([1.0, 0.97, 0.88, 0.85])
        translate([0, 0, pixel_h - 0.30])
            rounded_plate(diffuser_size, diffuser_size, 0.3,
                          diffuser_radius);
    rigid_male_west(full, retract);              // oeste macho
    rotate([0, 0, -90]) rigid_male_west(full, retract); // norte macho
    rigid_female_lining_east(full, false);             // pistas este
    rotate([0, 0, -90]) rigid_female_lining_east(full, false); // sur
    rigid_elements_low();   // imanes oeste + acero este (z=2,25)
    rigid_elements_high();  // imanes norte + acero sur (z=5,75)
}

// Dos píxeles pegados este(hembra)-oeste(macho): paso = pixel_size.
module rigid_pair(full = false, holes = false) {
    translate([-pixel_size/2, 0, 0]) rigid_pixel(full = full, holes = holes);
    translate([ pixel_size/2, 0, 0]) rigid_pixel(full = full, holes = holes);
    echo(str("Rigido corregido: paso=", pixel_size,
             " hueco_entre_caras=", rigid_face_gap,
             " nervio=", rigid_rib_len, "x", full ? pixel_h : rigid_rib_h,
             " sobresale=", rigid_rib_out,
             " ranura_prof=", rigid_groove_depth,
             " holgura_lado=", rigid_groove_clear,
             " acero_de=", rigid_steel_off - rigid_steel_w/2,
             " a=", rigid_steel_off + rigid_steel_w/2,
             " iman_z=", rigid_magnet_z_low, "/", rigid_magnet_z_high,
             " compresion_contacto=", rigid_spring_deflection,
             "/", rigid_spring_travel_max));
}

// Malla 3x3 rígida sin huecos (centro tintado como maestro, mismo grosor
// para que las caras sigan pegadas).
module rigid_3x3(full = false, center_lift = 0, holes = false) {
    for (x = [-1 : 1])
        for (y = [-1 : 1])
            translate([x * pixel_size, y * pixel_size,
                       (x == 0 && y == 0) ? center_lift : 0])
                // Con huecos y el centro levantado, los pogo que
                // apuntan al centro (los suyos y los de los vecinos
                // este/sur) ya salieron del detente: se dibujan
                // retraídos extract_hole_proud, deslizando sobre
                // la placa aislante.
                rigid_pixel(x == 0 && y == 0, full, holes,
                            retract = (holes && center_lift > 0
                                       && ((x == 0 && y == 0)
                                           || (x == 1 && y == 0)
                                           || (x == 0 && y == -1)))
                                      ? extract_hole_proud : 0);
}


// ---------- detalle completo maestro/esclavo, grosor común ----------
// Antonio (2026-12-31): maestro y esclavos deben tener el MISMO
// grosor o la plancha sobre la mesa deja de ser plana. Aquí va el
// interior completo con componentes a tamaño de encapsulado para
// ver qué manda en el stackup. Resultado: 7,0 mm cierra sobre el
// papel sin margen. El grosor común de 8 mm deja margen.
// Ver docs/actual/peso-y-mecanica.md.
//
// Stackup z (mm), igual en ambos. El MCU va en la cara INFERIOR
// de la PCB: un 7x7 y el LED 5050 central no caben en planta en
// la misma cara de un píxel de 20 mm sin solaparse.
//   0,00-0,80  suelo de carcasa
//   0,80-2,50  MCU cara inferior (CH32 LQFP 1,4 de cuerpo; RP2354A
//              QFN 0,9, con holgura) + mitad baja del USB-C
//   2,50-4,10  PCB de 1,6 mm (recortada en esquinas y bordes este/
//              sur para no invadir imanes, acero ni yugos)
//   4,10-5,70  componentes cara superior: LED 5050 de 1,6 mm manda;
//              regulador SOT-223 igual; USB-C mid-mount llega a 5,73
//   5,70-6,85  cámara de mezcla de luz
//   6,85-7,00  electrodo capacitivo (película sobre el difusor)
//   7,00-8,00  difusor de 1,0 mm, cara superior a ras del marco
// Imanes/acero escalonados como en el rígido, recentrados:
// bajos centro z=2,25 y altos centro z=5,75 (sin cruces de esquina).
// Contactos/pogo a z=4,00, centro del grosor. Mínimo teórico con
// todo apretado ~7,4 mm; 8,0 deja tolerancias y mezcla de luz.
// El receptáculo se monta únicamente en la pasarela USB reversible.
detail_floor_t = 0.8;
detail_wall = 1.0;
detail_pcb_t = 1.6;
detail_pcb_z = 2.5;      // cara inferior de la PCB
detail_pcb_size = 17.2;  // con recortes de esquina/borde (abajo)
detail_diffuser_t = 1.0;
detail_electrode_t = 0.15;
// Los dos rebajes inferiores del difusor siguen la envolvente de
// los imanes norte, con la misma holgura en los tres ejes.
diffuser_base_z = pixel_h - detail_diffuser_t;
relief_top_z = rigid_magnet_z_high + rigid_magnet_h/2 + rigid_magnet_pocket_clear;
relief_depth = relief_top_z - diffuser_base_z;
detail_usbc = [8.94, 7.4, 3.26];    // receptáculo mid-mount típico
detail_led = [5.0, 5.0, 1.6];       // WS2812B-V6 5050
detail_mcu_slave = [7.0, 7.0, 1.4]; // CH32V203C8T6 LQFP-48 (cuerpo)
detail_mcu_master = [7.0, 7.0, 0.9];// RP2354A QFN-60
detail_reg = [6.5, 3.5, 1.6];       // regulador SOT-223
detail_touch_ic = [2.9, 2.8, 1.1];  // TTP223 SOT-23-6 (solo maestro)

// Carcasa hueca de detalle: suelo, paredes, marco superior con
// ventana de difusor, ranura(s) hembra a toda la altura, bolsillos
// de imán/acero y, en el módulo USB, boca USB-C al sur.
module detail_shell(kind, center = false) {
    color(concat((center || kind == "maestro") ? shell_color("maestro")
                                   : shell_color(kind),
                 [shell_alpha]))
    difference() {
        rounded_plate(pixel_size, pixel_size, pixel_h, rigid_corner_r);
        if (kind == "maestro") orientation_mark();
        // Cavidad interior hasta la cara inferior del difusor
        translate([0, 0, detail_floor_t])
            rounded_plate(pixel_size - 2*detail_wall,
                          pixel_size - 2*detail_wall,
                          diffuser_base_z - detail_floor_t,
                          max(0.5, rigid_corner_r - detail_wall));
        // Ventana del difusor (15,5 + holgura), cara a ras
        translate([0, 0, diffuser_base_z - eps])
            rounded_plate(diffuser_size + 2*diffuser_clearance,
                          diffuser_size + 2*diffuser_clearance,
                          detail_diffuser_t + 2*eps, diffuser_radius);
        // Este hembra siempre; sur hembra en los dos píxeles
        rigid_female_cut_east(full = true);
        if (kind != "usb")
            rotate([0, 0, -90])
                rigid_female_cut_east(full = true);
        // Bolsillos imán oeste/norte y acero este/(sur)
        rigid_magnet_pockets_west(rigid_magnet_z_low);
        rotate([0, 0, -90])
            rigid_magnet_pockets_west(rigid_magnet_z_high);
        rigid_steel_pockets_east(rigid_magnet_z_low);
        if (kind != "usb")
            rotate([0, 0, -90])
                rigid_steel_pockets_east(rigid_magnet_z_high);
        // Boca USB-C sur del módulo (con holgura de montaje)
        if (kind == "usb")
            translate([-(detail_usbc[0] + 0.3)/2, -pixel_size/2 - eps,
                       detail_pcb_z + detail_pcb_t - detail_usbc[2]/2 - 0.15])
                cube([detail_usbc[0] + 0.3, detail_wall + 2*eps,
                      detail_usbc[2] + 0.3]);
        // Alojamientos de barriles pogo en las paredes oeste/norte
        for (a = [0, -90]) rotate([0, 0, a])
            for (i = [-2 : 2])
                translate([-pixel_size/2 - rigid_rib_out - eps,
                           i * rigid_track_pitch, rigid_rib_z])
                    rotate([0, 90, 0])
                        cylinder(h = 3.5 + eps,
                                 d = rigid_pogo_barrel_d + 0.1);
        // Agujeros de tornillo M1,6 en el suelo (cierre base/PCB;
        // sin tornillos en esquinas: las ocupan imanes/acero)
        for (pos = [[-6, -6], [6, -6], [6, 6]]) {
            translate([pos[0], pos[1], -eps])
                cylinder(h = detail_floor_t + 2*eps, d = 1.7);
            translate([pos[0], pos[1], -eps])
                cylinder(h = 0.5 + eps, d1 = 2.7, d2 = 1.7);
        }
    }
}

// Mecánica de acople de detalle: lengüetas+pogo norte/oeste,
// yugo+pads+placa de huecos este/(sur), imanes y acero.
module detail_mechanics(kind, retract = 0) {
    rigid_male_west(full = true, retract = retract);
    rotate([0, 0, -90])
        rigid_male_west(full = true, retract = retract);
    rigid_female_lining_east(full = true, holes = true);
    if (kind != "usb")
        rotate([0, 0, -90])
            rigid_female_lining_east(full = true, holes = true);
    rigid_elements_low();
    rigid_elements_high(kind != "usb");
    // Tornillos M1,6 avellanados desde abajo hasta la PCB
    color([0.60, 0.62, 0.65])
    // Tres, no cuatro: el cuarto caería sobre el MCU inferior
    for (pos = [[-6, -6], [6, -6], [6, 6]]) {
        translate([pos[0], pos[1], 0])
            cylinder(h = 0.5, d1 = 2.6, d2 = 1.6);
        translate([pos[0], pos[1], 0.5])
            cylinder(h = detail_pcb_z - 0.5, d = 1.6);
    }
}

// PCB recortada: esquinas fuera (imanes/acero) y muescas este/sur
// frente a los yugos; en el módulo, ventana sur para el USB-C
// mid-mount. Sin estos recortes la PCB de 17,2 solaparía la
// mecánica: es parte del diseño, no un detalle cosmético.
module detail_pcb(kind) {
    color([0.05, 0.35, 0.18])
    difference() {
        translate([0, 0, detail_pcb_z])
            rounded_plate(detail_pcb_size, detail_pcb_size,
                          detail_pcb_t, 1.0);
        // Muescas donde imanes oeste/norte invaden la planta de la PCB
        translate([-8.9, 5.7, detail_pcb_z - eps])
            cube([2.0, 3.2, detail_pcb_t + 2*eps]);   // noroeste
        translate([5.7, 6.9, detail_pcb_z - eps])
            cube([3.2, 2.0, detail_pcb_t + 2*eps]);   // noreste
        translate([-8.9, -8.9, detail_pcb_z - eps])
            cube([2.0, 3.2, detail_pcb_t + 2*eps]);   // suroeste
        // Muescas oeste/norte para los barriles pogo
        for (i = [-2 : 2]) {
            translate([-8.9, i * rigid_track_pitch - 0.65,
                       detail_pcb_z - eps])
                cube([1.3, 1.3, detail_pcb_t + 2*eps]);
            translate([i * rigid_track_pitch - 0.65, 7.6,
                       detail_pcb_z - eps])
                cube([1.3, 1.3, detail_pcb_t + 2*eps]);
        }
        // Muesca este frente al yugo (x > 7,9 entre y -6..6)
        translate([7.9, -6, detail_pcb_z - eps])
            cube([1.0, 12, detail_pcb_t + 2*eps]);
        if (kind != "usb")
            translate([-6, -8.9, detail_pcb_z - eps])
                cube([12, 1.0, detail_pcb_t + 2*eps]);
        if (kind == "usb")
            // Ventana del USB-C mid-mount (el cuerpo cruza la PCB)
            translate([-detail_usbc[0]/2 - 0.15, -pixel_size/2,
                       detail_pcb_z - eps])
                cube([detail_usbc[0]+0.3, detail_usbc[1]+0.15,
                      detail_pcb_t + 2*eps]);
    }
}

// Componentes sobre la PCB a tamaño de encapsulado. Posiciones
// orientativas de layout. Pendiente resolver solapes entre encapsulados.
module detail_components(kind, report = false, group = "all") {
    // Las sondas reciben las mismas cajas que se dibujan en el modelo.
    module package(name, pos, size) {
        if (report) echo([name, pos, size]);
        if (group == "all" || name[0] == group) translate(pos) cube(size);
    }

    top = detail_pcb_z + detail_pcb_t; // 4,10
    if (kind == "usb") {
        // Envolventes de reserva. Revisar huellas, pasivos y pistas antes de fabricar.
        color([0.1,0.12,0.17]) {
            package("MCU", [-6.9,0.1,detail_pcb_z-detail_mcu_slave[2]], detail_mcu_slave);
            package("eFuse", [3.8,0,top], [3,3,0.8]);
            package("CC", [0.2,0,top], [3,3,1]);
            package("ESD", [-3.3,-1.7,top], [2.9,1.6,1.1]);
            package("Regulador", [-6.5,0,top], detail_reg);
            package("Cristal", [0.2,4.2,top], [3.2,2.5,0.8]);
        }
        color([0.70,0.72,0.75])
            difference() {
                package("USB", [-detail_usbc[0]/2,-pixel_size/2,top-detail_usbc[2]/2],
                        detail_usbc);
                translate([-4.15,-pixel_size/2-eps,top-1.25]) cube([8.3,6.6,2.5]);
            }
        color([0.15,0.18,0.22])
            translate([-3.2,-pixel_size/2+0.9,top-0.3]) cube([6.4,6,0.6]);
    } else {
        // LED WS2812B-V6 5050 en el centro, bajo el electrodo anular
        color([1.0, 0.85, 0.45])
            package("LED", [-detail_led[0]/2, -detail_led[1]/2, top], detail_led);
        // MCU en la cara inferior de la PCB, noroeste (en la superior
        // solaparía en planta con el LED central: 7x7 + 5x5 no caben)
        mcu = kind == "maestro" ? detail_mcu_master : detail_mcu_slave;
        color([0.08, 0.08, 0.10])
            package("MCU", [-6.9, 0.1, detail_pcb_z - mcu[2]], mcu);
        // Regulador 3,3 V SOT-223 al este, girado
        color([0.15, 0.15, 0.18])
            package("Regulador", [7.6 - detail_reg[1], -2.5, top], [detail_reg[1], detail_reg[0], detail_reg[2]]);
        // Condensadores 1206/0805 y resistencias: desacoplo,
        // guarda de datos y eFuse/protección de raíl
        color([0.65, 0.45, 0.25])
        for (p = [[-6.8, -4.45, "A1"], [-3.2, -4.45, "A2"], [0.4, -4.45, "A3"], [4.4, -4.45, "A4"]])
            package(p[2], [p[0], p[1], top], [3.2, 1.6, 1.1]); // 1206
        color([0.25, 0.25, 0.30])
        for (p = [[-6.8, -6.1, "B1"], [-4.6, -6.1, "B2"], [0.2, 3.4, "B3"], [-3.1, 3.4, "B4"]])
            package(p[2], [p[0], p[1], top], [2.0, 1.25, 0.6]); // 0805
        // Protección de raíl / eFuse (QFN orientativo) al sureste
        color([0.12, 0.12, 0.16])
            package("eFuse", [4.8, -7.6, top], [3.0, 3.0, 0.8]);
        if (kind == "maestro") {
            // TTP223 de tacto (el RP2354A no trae TouchKey) al noreste
            color([0.12, 0.12, 0.16])
                package("Tacto", [4.0, 4.1, top], detail_touch_ic);
            // Cristal 12 MHz 3,2x2,5 junto al MCU
            color([0.75, 0.78, 0.82])
                package("Cristal", [0.2, 5.0, top], [3.2, 2.5, 0.8]);
        } else {
            // Esclavo: sin TTP223 (TouchKey integrado en el CH32) ni
            // cristal/USB; queda sitio para guarda phantom-power
            // (supervisor + aislamiento, ver validación eléctrica)
            color([0.12, 0.12, 0.16])
                package("Guarda", [4.0, 4.1, top], [2.9, 2.8, 1.1]);
        }
    }
}

// El mismo bolsillo que en la carcasa, prolongado hacia el centro
// para dejar también holgura en profundidad. Cara superior continua.
module detail_diffuser() {
    difference() {
        translate([0, 0, diffuser_base_z])
            rounded_plate(diffuser_size, diffuser_size,
                          detail_diffuser_t, diffuser_radius);
        translate([0, -rigid_magnet_pocket_clear, 0])
            rotate([0, 0, -90]) rigid_magnet_pockets_west(rigid_magnet_z_high);
    }
}

module detail_optics() {
    color([0.72, 0.45, 0.20, 0.9])
        translate([0, 0, diffuser_base_z
                         - detail_electrode_t])
            difference() {
                cylinder(h = detail_electrode_t, d = electrode_outer);
                translate([0, 0, -eps])
                    cylinder(h = detail_electrode_t + 2*eps,
                             d = electrode_inner);
            }
    color([1.0, 0.97, 0.88, 0.75]) detail_diffuser();
}

module detail_cover(kind) {
    if (kind == "usb") color([0.04,0.62,0.58]) detail_diffuser();
    else detail_optics();
}

module detail_pixel(kind) {
    detail_shell(kind);
    detail_mechanics(kind);
    detail_pcb(kind);
    detail_components(kind);
    detail_cover(kind);
    echo(str("Detalle ", kind, ": grosor=", pixel_h,
             " PCB ", detail_pcb_z, "-", detail_pcb_z + detail_pcb_t,
             " tapa desde=", diffuser_base_z,
             " hasta ", pixel_h));
}

// Explotada de detalle: carcasa+mecánica abajo, PCB con componentes,
// electrodo y difusor separados en z.
module detail_exploded(kind) {
    detail_shell(kind);
    detail_mechanics(kind);
    translate([0, 0, 7]) { detail_pcb(kind); detail_components(kind); }
    translate([0, 0, 14]) detail_cover(kind);
}


// ---------- comprobaciones ----------
// La marca queda sobre el bolsillo norte y fuera de la ventana óptica.
assert(mark_depth > 0 && mark_width/2 > mark_depth &&
       pixel_h - mark_depth - relief_top_z >= 0.45 - 1e-6,
       "El grabado deja menos de 0,45 mm sobre el bolsillo del imán");
assert(mark_inset > mark_width/2 &&
       pixel_size/2 - mark_inset - mark_width/2 > diffuser_size/2 + diffuser_clearance,
       "La marca de orientación sale del marco");

// El borde interior de la placa de acero debe quedar fuera del
// nervio con su juego máximo: si no, el acero vuelve a bloquear
// el cierre (fallo original de la pareja que no cerraba).
assert(rigid_steel_off - rigid_steel_w/2
       > rigid_rib_len/2 + rigid_groove_clear,
       "La placa de acero invade el paso del nervio macho");
assert(rigid_magnet_off - rigid_magnet_w/2 >= rigid_rib_len/2 - 0.01,
       "El imán macho invade el nervio");
assert(rigid_magnet_off + rigid_magnet_w/2 <= pixel_size/2
       && rigid_steel_off + rigid_steel_w/2 <= pixel_size/2,
       "Imanes/acero rígidos se salen del borde");
// Comprobar tanto los bloques como los bolsillos con holgura.
assert(rigid_magnet_z_low
           + max(rigid_magnet_h, rigid_steel_h)/2
       < rigid_magnet_z_high
           - max(rigid_magnet_h, rigid_steel_h)/2,
       "Elementos bajo/alto se cruzan en z en las esquinas");
assert(rigid_magnet_z_low
           + max(rigid_magnet_h/2 + rigid_magnet_pocket_clear,
                 rigid_steel_h/2 + rigid_steel_pocket_clear)
       < rigid_magnet_z_high
           - max(rigid_magnet_h/2 + rigid_magnet_pocket_clear,
                 rigid_steel_h/2 + rigid_steel_pocket_clear),
       "Bolsillos bajo/alto se cruzan en z en las esquinas");
assert(rigid_magnet_z_low - rigid_steel_h/2 >= 0
       && rigid_magnet_z_high + rigid_steel_h/2 <= pixel_h
       && rigid_magnet_z_low - rigid_magnet_h/2 >= 0
       && rigid_magnet_z_high + rigid_magnet_h/2 <= pixel_h,
       "Imanes/acero escalonados se salen del grosor del píxel");
assert(2*rigid_track_pitch + (rigid_pogo_barrel_d + 0.1)/2
       < rigid_rib_len/2 - rigid_magnet_pocket_clear,
       "El chaflán de la raíz invade el alojamiento del pogo exterior");
assert(2*rigid_track_pitch + rigid_track_w*0.6 < rigid_rib_len/2,
       "Los contactos rígidos se salen del nervio");
// Stack axial de contactos: la punta del pogo comprimida toca justo
// el pad hembra cuando las caras cierran a rigid_face_gap, con
// compresión nominal dentro del recorrido útil (ni hueco ni fondo).
assert(abs((rigid_rib_out + rigid_spring_free_proud
            - rigid_spring_deflection)
           - (rigid_groove_depth - rigid_yoke_t - rigid_pad_t)
           - rigid_face_gap) < 0.001,
       "El stack pogo/pad no cierra con las caras");
assert(rigid_spring_deflection > 0.15
       && rigid_spring_deflection < rigid_spring_travel_max - 0.15,
       "Compresión nominal sin margen de tolerancias");
assert(rigid_rib_out < rigid_groove_depth - rigid_yoke_t,
       "El nervio rígido toca el fondo antes que las caras");
// Extracción central: la ranura extraíble no tiene labio en z (va de
// 0 a pixel_h) y la lengüeta cabe con la misma holgura en planta que
// la rígida; si alguien acorta la lengüeta o cierra la boca, el píxel
// central vuelve a quedar atrapado.
assert(extract_mouth_flare > 0 && extract_mouth_h < pixel_h/2,
       "Boca de extracción sin abocardado útil");
assert(rigid_rib_len + 2*rigid_groove_clear < pixel_size,
       "La lengüeta extraíble no cabe en el borde");
// Huecos hembra: el detente no debe chocar con la lengüeta vecina,
// ni agotar el recorrido del pogo al salir, ni atrapar la punta con
// el juego lateral máximo; y entre huecos debe quedar aislante.
assert(rigid_groove_depth - rigid_yoke_t - rigid_pad_t
       - extract_hole_proud - rigid_rib_out > 0.05,
       "La placa de huecos choca con la lengüeta vecina");
assert(rigid_spring_deflection + extract_hole_proud
       < rigid_spring_travel_max - 0.15,
       "Salir del detente agota el recorrido del pogo");
assert(extract_hole_w > rigid_pogo_tip_d + 2*rigid_groove_clear,
       "El hueco atrapa la punta con el juego lateral máximo");
assert(rigid_track_pitch - (extract_hole_w + 2*extract_hole_flare) >= 0.5,
       "Entre huecos no queda aislante suficiente");
assert(extract_pad_h > extract_hole_h_back + 2*extract_hole_flare,
       "El pad asentado no cubre la boca del hueco");

// Detalle grosor común: stackup y esquinas sin cruce a 8,0 mm
assert(pixel_h == 8.0, "Grosor común de detalle cambiado: revisar stackup");
assert(detail_pcb_z + detail_pcb_t + detail_led[2]
       < diffuser_base_z - detail_electrode_t,
       "El LED toca el electrodo/difusor");
assert(detail_pcb_z + detail_pcb_t + detail_usbc[2]/2
       < diffuser_base_z,
       "El USB-C mid-mount toca el difusor");
assert(detail_pcb_z + detail_pcb_t - detail_usbc[2]/2 > detail_floor_t,
       "El USB-C mid-mount toca el suelo de la carcasa");
assert(relief_depth > 0 && pixel_h - relief_top_z >= 0.60 - 0.0001,
       "El rebaje debe dejar al menos 0,60 mm de difusor");
