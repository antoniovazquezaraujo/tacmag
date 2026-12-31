// Pasarela USB-C reversible. Seleccionar vista en el personalizador.
include <comun.scad>
include <acople-usb.scad>
variant = "detalle"; // [detalle,explotada,acople,cuatro,malla]
lado = 0; // [0:Norte,1:Este,2:Sur,3:Oeste]
retirada = 0; // [0:0.5:15]
cable = true;

module gateway() {
    detail_pixel("usb");
    if (cable) usb_plug(retirada);
}

if (variant=="detalle") gateway();
else if (variant=="explotada") detail_exploded("usb");
else if (variant=="malla") {
    usb_grid();
    usb_place(lado,2*pixel_size) gateway();
} else if (variant=="acople") {
    detail_pixel("maestro");
    usb_place(lado) gateway();
} else if (variant=="cuatro")
    for (i=[0:3]) translate([(i%2)*105,-floor(i/2)*108,0]) {
        detail_pixel("maestro");
        usb_place(i) gateway();
    }
else assert(false,"Vista desconocida");
