// Incluido después de comun.scad. La diagonal NO–SE invierte X/Y y Z.
usb_sides = ["norte", "este", "sur", "oeste"];
usb_vectors = [[0,1,0],[1,0,0],[0,-1,0],[-1,0,0]];
plug_size = [12, 16, 6]; // envolvente de sobremolde propuesta
plug_axis = detail_pcb_z + detail_pcb_t;
plug_clearance = min(plug_axis, pixel_h-plug_axis) - plug_size[2]/2;
assert(plug_clearance > 0, "El cable toca la mesa");

module usb_place(side, distance = pixel_size) {
    assert(side >= 0 && side < 4);
    translate(distance * usb_vectors[side])
        if (side == 0)
            multmatrix([[0,-1,0,0],[-1,0,0,0],[0,0,-1,pixel_h],[0,0,0,1]])
                children();
        else children();
}

module usb_plug(pull = 0) {
    translate([0,-pixel_size/2-pull,plug_axis]) {
        color("silver") difference() {
            translate([-4,0,-1.15]) cube([8,6.3,2.3]);
            translate([-3.5,0.5,-0.6]) cube([7,6,1.2]);
        }
        color("#314457") {
            translate([0,-plug_size[1]/2,0]) cube(plug_size, center=true);
            translate([0,-plug_size[1],0]) rotate([90,0,0]) cylinder(d=3.6,h=18);
        }
    }
}

module usb_grid() {
    for (x=[-1:1], y=[-1:1])
        translate([x*pixel_size,y*pixel_size,0])
            detail_pixel(x==0 && y==0 ? "maestro" : "esclavo");
}

// El volteo norte lleva el acero este bajo a la altura del imán norte.
// La fila de cinco contactos permanece centrada aunque se invierta.
assert(abs(pixel_h-rigid_magnet_z_low-rigid_magnet_z_high)<0.001);
assert(abs(pixel_h-2*rigid_rib_z)<0.001);
assert(abs(rigid_spring_deflection-0.35)<0.001);
for (j=[0:4]) assert(rigid_tracks[j]==rigid_tracks[4-j]);
