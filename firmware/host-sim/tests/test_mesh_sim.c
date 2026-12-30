/* Tests del emulador de malla: protocolo real entre nodos virtuales. */
#include <stdio.h>

#include "tacmag_mesh_sim.h"

static int failures, checks;
#define CHECK(cond) do { checks++; if (!(cond)) { \
    printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

#define MASTER 0x1000u
#define S1 0x2001u
#define S2 0x2002u
#define S3 0x2003u

/* Línea maestro - S1 - S2 - S3 (multi-salto). */
static void line(tacmag_sim_t *sim)
{
    tacmag_sim_init(sim);
    tacmag_sim_add_master(sim, 0, 0, MASTER);
    tacmag_sim_add_slave(sim, 1, 0, S1);
    tacmag_sim_add_slave(sim, 2, 0, S2);
    tacmag_sim_add_slave(sim, 3, 0, S3);
    tacmag_sim_step(sim, 50);
}

int main(void)
{
    tacmag_sim_t sim;
    uint8_t r, g, b;
    tacmag_sim_node_t *m;

    /* Toque del extremo llega al maestro por reenvío multi-salto. */
    line(&sim);
    m = tacmag_sim_find(&sim, MASTER);
    tacmag_sim_touch(&sim, S3, true);
    tacmag_sim_step(&sim, 100);
    CHECK(m->m_touches >= 1 && m->m_last_touch_src == S3 &&
          m->m_last_touch_pressed);
    CHECK(tacmag_sim_find(&sim, S2)->node.stat_forwarded >= 1);
    CHECK(tacmag_sim_find(&sim, S1)->node.stat_forwarded >= 1);

    /* Orden de luz del maestro llega al esclavo lejano (con límite 96). */
    tacmag_sim_master_light(&sim, S3, 255, 0, 0, 255);
    tacmag_sim_step(&sim, 100);
    tacmag_sim_led(&sim, S3, &r, &g, &b);
    CHECK(r == 96 && g == 0 && b == 0);
    /* Y no enciende a los intermedios. */
    tacmag_sim_led(&sim, S1, &r, &g, &b);
    CHECK(r == 0 && g == 0 && b == 0);

    /* Fragmento sin energía: apagado, no responde ni reenvía.
     * S2 sin energía parte la línea: S3 queda aislado y su toque
     * no llega; S2 no luce aunque se le ordene. */
    tacmag_sim_set_power(&sim, S2, false);
    tacmag_sim_led(&sim, S2, &r, &g, &b);
    CHECK(r == 0 && g == 0 && b == 0);
    int touches_before = m->m_touches;
    tacmag_sim_touch(&sim, S3, true);
    tacmag_sim_step(&sim, 1200); /* agota reintentos ACK (~1 s) */
    CHECK(m->m_touches == touches_before);
    CHECK(tacmag_sim_find(&sim, S3)->node.stat_ack_timeouts >= 1);
    /* Al volver la energía, boot + HELLO y el toque vuelve a llegar. */
    tacmag_sim_set_power(&sim, S2, true);
    tacmag_sim_step(&sim, 50);
    tacmag_sim_touch(&sim, S3, false); /* suelta antes de re-tocar */
    tacmag_sim_step(&sim, 100);
    touches_before = m->m_touches;
    tacmag_sim_touch(&sim, S3, true);
    tacmag_sim_step(&sim, 100);
    CHECK(m->m_touches == touches_before + 1);

    /* Microcorte: enlaces caídos 200 ms justo al tocar; el reintento
     * ACK (120 ms x3) lo recupera sin intervención. */
    line(&sim);
    m = tacmag_sim_find(&sim, MASTER);
    tacmag_sim_microcut(&sim, 200);
    tacmag_sim_touch(&sim, S2, true);
    tacmag_sim_step(&sim, 800);
    CHECK(sim.stat_cut > 0);
    CHECK(m->m_touches >= 1 && m->m_last_touch_src == S2);

    /* Bytes corruptos: la orden se descarta (CRC) y al repetir llega. */
    line(&sim);
    tacmag_sim_corrupt_next(&sim, 22) /* una trama de luz entera */;
    tacmag_sim_master_light(&sim, S1, 0, 255, 0, 255);
    tacmag_sim_step(&sim, 100);
    tacmag_sim_led(&sim, S1, &r, &g, &b);
    CHECK(g == 0);
    CHECK(sim.stat_corrupted > 0);
    /* Al corromperse también el terminador 0x00, el parser se
     * resincroniza en el siguiente 0x00 y puede perder una trama
     * extra: repetir la orden la hace llegar (comportamiento real
     * del COBS, no un fallo del emulador). */
    tacmag_sim_master_light(&sim, S1, 0, 255, 0, 255);
    tacmag_sim_step(&sim, 100);
    tacmag_sim_master_light(&sim, S1, 0, 255, 0, 255);
    tacmag_sim_step(&sim, 100);
    tacmag_sim_led(&sim, S1, &r, &g, &b);
    CHECK(g == 96);

    /* Quitar y poner un píxel: al quitarlo parte la malla; al ponerlo
     * hace boot y la malla se recompone. */
    line(&sim);
    m = tacmag_sim_find(&sim, MASTER);
    tacmag_sim_remove(&sim, S1);
    tacmag_sim_touch(&sim, S2, true);
    tacmag_sim_step(&sim, 1200);
    CHECK(m->m_touches == 0);
    tacmag_sim_place(&sim, S1);
    tacmag_sim_step(&sim, 50);
    tacmag_sim_touch(&sim, S2, false);
    tacmag_sim_step(&sim, 100);
    m->m_touches = 0;
    tacmag_sim_touch(&sim, S2, true);
    tacmag_sim_step(&sim, 100);
    CHECK(m->m_touches == 1 && m->m_last_touch_src == S2);

    /* 2x2: el toque llega por algún camino aunque haya bucle (dedup). */
    tacmag_sim_init(&sim);
    tacmag_sim_add_master(&sim, 0, 0, MASTER);
    tacmag_sim_add_slave(&sim, 1, 0, S1);
    tacmag_sim_add_slave(&sim, 0, 1, S2);
    tacmag_sim_add_slave(&sim, 1, 1, S3);
    tacmag_sim_step(&sim, 50);
    m = tacmag_sim_find(&sim, MASTER);
    tacmag_sim_touch(&sim, S3, true);
    tacmag_sim_step(&sim, 200);
    CHECK(m->m_touches >= 1 && m->m_last_touch_src == S3);

    printf("%d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
