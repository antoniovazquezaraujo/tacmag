// Plantilla de interfaz de módulos externos. El sólido representa el
// volumen reservado al módulo, sin definir el interior ni la electrónica.
module perimetro(n, lado) {
    for (i=[0:n-1]) {
        x = i*pixel_size;
        if (lado=="oeste" && i==0) children();
        if (lado=="este" && i==n-1) translate([x,0,0]) children();
        if (lado=="norte" || lado=="sur")
            translate([x,0,0]) rotate([0,0,-90]) children();
    }
}

module modulo_base(n=1) {
    assert(n>=1 && n==floor(n));
    difference() {
        translate([(n-1)*pixel_size/2,0,0])
            rounded_plate(n*pixel_size,pixel_size,pixel_h,rigid_corner_r);
        for (lado=["oeste","norte"]) perimetro(n,lado) {
            rigid_magnet_pockets_west(lado=="oeste" ? rigid_magnet_z_low : rigid_magnet_z_high);
            for (i=[-2:2])
                translate([-pixel_size/2-rigid_rib_out-eps,i*rigid_track_pitch,rigid_rib_z])
                    rotate([0,90,0]) cylinder(h=3.5+eps,d=rigid_pogo_barrel_d+0.1);
        }
        for (lado=["este","sur"]) perimetro(n,lado) {
            rigid_female_cut_east(full=true);
            rigid_steel_pockets_east(lado=="este" ? rigid_magnet_z_low : rigid_magnet_z_high);
        }
    }
    for (lado=["oeste","norte"]) perimetro(n,lado) {
        rigid_male_west(full=true);
        rigid_magnets_west(lado=="oeste" ? rigid_magnet_z_low : rigid_magnet_z_high);
    }
    for (lado=["este","sur"]) perimetro(n,lado) {
        rigid_female_lining_east(full=true,holes=true);
        rigid_steel_east(lado=="este" ? rigid_magnet_z_low : rigid_magnet_z_high);
    }
}
