/* Demo en consola del emulador: línea de 3 esclavos + maestro. */
#include <stdio.h>

#include "tacmag_mesh_sim.h"

int main(void)
{
    tacmag_sim_t sim;
    uint8_t r, g, b;
    tacmag_sim_init(&sim);
    tacmag_sim_add_master(&sim, 0, 0, 0x1000);
    tacmag_sim_add_slave(&sim, 1, 0, 0x2001);
    tacmag_sim_add_slave(&sim, 2, 0, 0x2002);
    tacmag_sim_add_slave(&sim, 3, 0, 0x2003);
    tacmag_sim_step(&sim, 50);
    printf("malla montada: maestro + 3 esclavos en línea\n");

    tacmag_sim_touch(&sim, 0x2003, true);
    tacmag_sim_step(&sim, 100);
    printf("toque en el extremo -> maestro lo recibió: %s\n",
           tacmag_sim_find(&sim, 0x1000)->m_touches ? "sí" : "no");

    tacmag_sim_master_light(&sim, 0x2003, 255, 0, 0, 255);
    tacmag_sim_step(&sim, 100);
    tacmag_sim_led(&sim, 0x2003, &r, &g, &b);
    printf("orden de luz al extremo -> LED r=%u g=%u b=%u (límite 96)\n", r, g, b);

    tacmag_sim_microcut(&sim, 200);
    tacmag_sim_touch(&sim, 0x2002, true);
    tacmag_sim_step(&sim, 800);
    printf("microcorte 200 ms al tocar -> recuperado por reintento: %s\n",
           tacmag_sim_find(&sim, 0x1000)->m_last_touch_src == 0x2002 ? "sí" : "no");
    return 0;
}
