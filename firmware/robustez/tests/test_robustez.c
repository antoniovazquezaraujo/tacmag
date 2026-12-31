/*
 * Escenarios de robustez de protocolo/malla sobre el simulador
 * temporizado (tacmag_rsim): lógica portable real de esclavo y maestro,
 * enlaces semidúplex a 19200 baudios con CSMA/backoff, colisiones,
 * pérdidas/corrupción/duplicados, microcortes, hot-plug, fragmento sin
 * energía, maestro que desaparece, dos maestros y escalado.
 * Imprime líneas MEDIDA con los números que recoge
 * docs/historia/validacion-protocolo.md.
 */
#include <stdio.h>
#include <string.h>

#include "tacmag_idle.h"
#include "tacmag_rsim.h"

static int failures, checks;
#define CHECK(cond) do { checks++; if (!(cond)) { \
    printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static rsim_t sim; /* grande: no en pila */

#define MASTER_ID 0x1000u
static uint32_t slave_id(int x, int y)
{
    return 0x2000u + (uint32_t)(y * 32 + x) + 1u;
}

/* Rejilla w x h con maestro en (0,0) y esclavos en el resto.
 * Devuelve id del esclavo de la esquina opuesta. */
static uint32_t build_grid(int w, int h, uint32_t seed)
{
    int x, y;
    rsim_init(&sim, seed);
    rsim_add_master(&sim, 0, 0, MASTER_ID);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            if (x || y)
                rsim_add_slave(&sim, x, y, slave_id(x, y));
    return slave_id(w - 1, h - 1);
}

static uint32_t build_line(int slaves, uint32_t seed)
{
    int i;
    rsim_init(&sim, seed);
    rsim_add_master(&sim, 0, 0, MASTER_ID);
    for (i = 1; i <= slaves; i++)
        rsim_add_slave(&sim, i, 0, slave_id(i, 0));
    return slave_id(slaves, 0);
}

static int shape_count(uint32_t master_id)
{
    rsim_node_t *m = rsim_find(&sim, master_id);
    tacmag_shape_t shape;
    if (!m)
        return -1;
    tacmag_master_shape(&m->master, &shape);
    return shape.count;
}

static bool all_coordinated(uint32_t master_id)
{
    int i;
    for (i = 0; i < sim.node_count; i++) {
        rsim_node_t *n = &sim.nodes[i];
        if (n->used && !n->is_master && n->present && n->powered &&
            n->node.coordinator_id != master_id)
            return false;
    }
    return true;
}

/* Espera a forma completa + coordinador aprendido por todos.
 * Devuelve ms transcurridos o -1 si agota el timeout. */
static int wait_discovery(uint32_t master_id, int expected,
                          int timeout_ms)
{
    int elapsed = 0;
    while (elapsed <= timeout_ms) {
        if (shape_count(master_id) >= expected &&
            all_coordinated(master_id))
            return elapsed;
        rsim_step_ms(&sim, 10);
        elapsed += 10;
    }
    return -1;
}

static int wait_touch(uint32_t master_id, int before, int timeout_ms)
{
    rsim_node_t *m = rsim_find(&sim, master_id);
    int elapsed = 0;
    while (elapsed <= timeout_ms) {
        if (m->touches > before)
            return elapsed;
        rsim_step_ms(&sim, 1);
        elapsed++;
    }
    return -1;
}

static bool led_is(uint32_t id, uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t lr, lg, lb;
    rsim_led(&sim, id, &lr, &lg, &lb);
    return lr == r && lg == g && lb == b;
}

static int wait_led(uint32_t id, uint8_t r, uint8_t g, uint8_t b,
                    int timeout_ms)
{
    int elapsed = 0;
    while (elapsed <= timeout_ms) {
        if (led_is(id, r, g, b))
            return elapsed;
        rsim_step_ms(&sim, 1);
        elapsed++;
    }
    return -1;
}

static int count_led(uint8_t r, uint8_t g, uint8_t b)
{
    int i, count = 0;
    for (i = 0; i < sim.node_count; i++) {
        rsim_node_t *n = &sim.nodes[i];
        if (n->used && !n->is_master && n->present && n->powered &&
            led_is(n->id, r, g, b))
            count++;
    }
    return count;
}

/* La malla sigue enviando informes NEIGHBOR en reposo. Comprobamos la
 * política portable entre tramas, sin simular el WFI físico del chip. */
static void test_idle_grid(void)
{
    bool reached_deep[RSIM_MAX_NODES] = {false};
    int deep_count = 0;
    int ms, i;

    build_grid(8, 8, 1);
    for (ms = 0; ms < 60000; ms += 10) {
        rsim_step_ms(&sim, 10);
        for (i = 0; i < sim.node_count; i++) {
            const rsim_node_t *n = &sim.nodes[i];
            if (n->is_master || reached_deep[i])
                continue;
            tacmag_idle_input_t in = {
                .now_ms = rsim_now_ms(&sim),
                .last_activity_ms = n->node.last_user_activity_ms,
                .work_pending = n->node.ack_pending
            };
            if (tacmag_idle_plan(&in).level == TACMAG_IDLE_DEEP) {
                reached_deep[i] = true;
                deep_count++;
            }
        }
    }
    printf("MEDIDA reposo 8x8 en 60 s: %d/63 esclavos alcanzan DEEP\n",
           deep_count);
    CHECK(deep_count == 63);
    CHECK(shape_count(MASTER_ID) == 64 && all_coordinated(MASTER_ID));
    rsim_free(&sim);
}

static void print_frame_sizes(void)
{
    struct { const char *name; uint8_t type; uint8_t plen; } kinds[] = {
        {"HELLO", TACMAG_MSG_HELLO, 4}, {"HEARTBEAT", TACMAG_MSG_HEARTBEAT, 5},
        {"ACK", TACMAG_MSG_ACK, 6}, {"NEIGHBOR", TACMAG_MSG_NEIGHBOR, 6},
        {"TOUCH", TACMAG_MSG_TOUCH, 3}, {"LIGHT", TACMAG_MSG_LIGHT, 4},
        {"BLINK", TACMAG_MSG_BLINK, 8}, {"OFF", TACMAG_MSG_OFF, 0},
        {"max payload", TACMAG_MSG_LIGHT, TACMAG_MAX_PAYLOAD},
    };
    size_t i;
    for (i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++) {
        tacmag_frame_t fr;
        uint8_t wire[TACMAG_MAX_WIRE];
        size_t len = 0;
        memset(&fr, 0, sizeof(fr));
        fr.type = kinds[i].type;
        fr.src = 0x11223344u;
        fr.dst = 0x55667788u;
        fr.seq = 0x1234;
        fr.ttl = 16;
        fr.payload_len = kinds[i].plen;
        memset(fr.payload, 0x5A, fr.payload_len);
        tacmag_encode(&fr, wire, sizeof(wire), &len);
        printf("MEDIDA trama %-11s %2zu bytes cable, %.2f ms a 19200, "
               "max %.0f/s por enlace\n",
               kinds[i].name, len, (double)len * 10.0 / 19.2,
               1920.0 / (double)len);
    }
}

/* Sin camino alternativo: ambos sentidos deben atravesar al secundario.
 * El esclavo solo ve al secundario al oeste y no anuncia esa arista. */
static void test_master_relay(void)
{
    const uint32_t mid = MASTER_ID + 1u, end = slave_id(2, 0);
    rsim_node_t *winner, *relay;
    const tacmag_master_node_t *pixel;

    rsim_init(&sim, 12345);
    rsim_add_master(&sim, 0, 0, MASTER_ID);
    rsim_add_master(&sim, 1, 0, mid);
    rsim_add_slave(&sim, 2, 0, end);
    winner = rsim_find(&sim, MASTER_ID);
    relay = rsim_find(&sim, mid);
    rsim_step_ms(&sim, 5000);
    CHECK(tacmag_master_is_coordinator(&winner->master));
    CHECK(!tacmag_master_is_coordinator(&relay->master));
    CHECK(all_coordinated(MASTER_ID));
    CHECK(shape_count(MASTER_ID) == 3);
    pixel = tacmag_master_find(&winner->master, end);
    CHECK(pixel && pixel->has_coord && pixel->x == 2 && pixel->y == 0);

    CHECK(rsim_master_light(&sim, MASTER_ID, mid, 12, 34, 56, 80));
    rsim_step_ms(&sim, 500);
    CHECK(relay->light_type == TACMAG_MSG_LIGHT && relay->light_len == 4 &&
          !memcmp(relay->light_payload, (uint8_t[]){12, 34, 56, 80}, 4));
    CHECK(rsim_master_light(&sim, MASTER_ID, end, 255, 0, 0, 96));
    CHECK(wait_led(end, 96, 0, 0, 2000) >= 0);
    CHECK(relay->light_type == TACMAG_MSG_LIGHT && relay->light_payload[0] == 12);
    CHECK(!rsim_master_off(&sim, mid, end));
    CHECK(rsim_master_off(&sim, MASTER_ID, mid));
    rsim_step_ms(&sim, 500);
    CHECK(relay->light_type == TACMAG_MSG_OFF && relay->light_len == 0);

    rsim_touch(&sim, end, true);
    rsim_step_ms(&sim, 700);
    CHECK(winner->touches == 1 && winner->last_touch_src == end &&
          winner->last_touch_pressed);
    rsim_touch(&sim, end, false);
    rsim_step_ms(&sim, 500);
    CHECK(winner->touches == 2 && !winner->last_touch_pressed);
    tacmag_master_local_touch(&relay->master, true, 0);
    rsim_step_ms(&sim, 900);
    CHECK(winner->touches == 3 && winner->last_touch_src == mid &&
          winner->last_touch_pressed);
    pixel = tacmag_master_find(&winner->master, mid);
    CHECK(pixel && pixel->touch_pressed && pixel->last_touch_held_ms >= 600);
    tacmag_master_local_touch(&relay->master, false, 900);
    rsim_step_ms(&sim, 500);
    CHECK(winner->touches == 4 && !winner->last_touch_pressed &&
          winner->last_touch_src == mid && winner->last_touch_held_ms == 900);
    CHECK(relay->touches == 0);

    /* Una esquina más exige consumir el salto este antes de girar al sur. */
    rsim_add_slave(&sim, 2, 1, slave_id(2, 1));
    CHECK(wait_discovery(MASTER_ID, 4, 8000) >= 0);
    CHECK(rsim_master_light(&sim, MASTER_ID, slave_id(2, 1), 0, 255, 0, 96));
    CHECK(wait_led(slave_id(2, 1), 0, 96, 0, 2000) >= 0);
    rsim_remove(&sim, end);
    rsim_step_ms(&sim, 6000);
    CHECK(shape_count(MASTER_ID) == 2);
    rsim_remove(&sim, MASTER_ID);
    rsim_step_ms(&sim, 6000);
    CHECK(tacmag_master_is_coordinator(&relay->master));
    tacmag_master_local_touch(&relay->master, true, 0);
    CHECK(relay->touches == 1 && relay->last_touch_src == mid);
    CHECK(rsim_master_light(&sim, mid, mid, 1, 2, 3, 80));
    CHECK(relay->light_type == TACMAG_MSG_LIGHT && relay->light_payload[0] == 1);
    rsim_free(&sim);
}

int main(void)
{
    uint32_t far;
    int t, i;

    setvbuf(stdout, NULL, _IOLBF, 0);
    print_frame_sizes();
    test_idle_grid();

    /* ---- Latencia por saltos en línea ---- */
    {
        int hops_list[] = {1, 2, 4, 8, 14};
        size_t k;
        for (k = 0; k < sizeof(hops_list) / sizeof(hops_list[0]); k++) {
            int hops = hops_list[k];
            rsim_node_t *m;
            int before, touch_ms, order_ms, disc;
            far = build_line(hops, 100 + (uint32_t)hops);
            disc = wait_discovery(MASTER_ID, hops + 1, 15000);
            CHECK(disc >= 0);
            m = rsim_find(&sim, MASTER_ID);
            before = m->touches;
            rsim_touch(&sim, far, true);
            touch_ms = wait_touch(MASTER_ID, before, 2000);
            CHECK(touch_ms >= 0 && m->last_touch_src == far);
            rsim_master_light(&sim, MASTER_ID, far, 255, 0, 0, 255);
            order_ms = wait_led(far, 96, 0, 0, 2000);
            CHECK(order_ms >= 0);
            printf("MEDIDA linea %2d saltos: descubrimiento %d ms, "
                   "toque->maestro %d ms, orden->LED %d ms\n",
                   hops, disc, touch_ms, order_ms);
            rsim_free(&sim);
        }
    }

    /* ---- Escalado: descubrimiento, reposo, actualización completa ---- */
    {
        struct { int w, h; const char *name; } grids[] = {
            {3, 3, "3x3"}, {5, 5, "5x5"}, {8, 8, "8x8"},
            {11, 5, "panel letras 11x5"},
        };
        size_t gi;
        for (gi = 0; gi < sizeof(grids) / sizeof(grids[0]); gi++) {
            int w = grids[gi].w, h = grids[gi].h, cells = w * h;
            uint64_t frames0, busy0, bytes0;
            int disc, slaves = cells - 1, sent = 0, lit, elapsed;
            far = build_grid(w, h, 200 + (uint32_t)gi);
            disc = wait_discovery(MASTER_ID, cells, 30000);
            CHECK(disc >= 0);
            printf("MEDIDA %s: descubrimiento completo %d ms, "
                   "%llu tramas, %llu bytes, colisiones %llu, "
                   "cola max %d, espera cola max %llu ms\n",
                   grids[gi].name, disc,
                   (unsigned long long)sim.stats.frames_tx,
                   (unsigned long long)sim.stats.bytes_tx,
                   (unsigned long long)sim.stats.collisions,
                   sim.stats.max_queue_depth,
                   (unsigned long long)(sim.stats.max_queue_wait_ticks /
                                        RSIM_TICKS_PER_MS));
            /* Reposo: primero asentarse (ronda de repetición de
             * informes a los 3 s) y luego medir 10 s de fondo. La
             * forma no debe caducar sin actividad. */
            rsim_step_ms(&sim, 5000);
            frames0 = sim.stats.frames_tx;
            bytes0 = sim.stats.bytes_tx;
            busy0 = rsim_max_link_busy_ticks(&sim);
            rsim_step_ms(&sim, 10000);
            CHECK(shape_count(MASTER_ID) == cells);
            CHECK(all_coordinated(MASTER_ID));
            printf("MEDIDA %s reposo 10 s: %llu tramas, %llu bytes, "
                   "utilizacion enlace cuello %.1f%%\n",
                   grids[gi].name,
                   (unsigned long long)(sim.stats.frames_tx - frames0),
                   (unsigned long long)(sim.stats.bytes_tx - bytes0),
                   100.0 * (double)(rsim_max_link_busy_ticks(&sim) - busy0) /
                       (10000.0 * RSIM_TICKS_PER_MS));
            CHECK((double)(rsim_max_link_busy_ticks(&sim) - busy0) /
                      (10000.0 * RSIM_TICKS_PER_MS) < 0.20);
            /* Actualización completa en ráfaga: la cola de órdenes
             * del maestro dosifica por lado de salida. */
            frames0 = sim.stats.frames_tx;
            busy0 = rsim_max_link_busy_ticks(&sim);
            for (i = 0; i < sim.node_count; i++) {
                rsim_node_t *n = &sim.nodes[i];
                if (n->used && !n->is_master) {
                    if (rsim_master_light(&sim, MASTER_ID, n->id,
                                          255, 0, 0, 255))
                        sent++;
                }
            }
            elapsed = 0;
            while (count_led(96, 0, 0) < slaves && elapsed < 10000) {
                rsim_step_ms(&sim, 10);
                elapsed += 10;
            }
            lit = count_led(96, 0, 0);
            CHECK(sent == slaves);
            CHECK(lit == slaves);
            printf("MEDIDA %s actualizacion completa %d ordenes "
                   "en rafaga: %d ms hasta ultimo LED, "
                   "%llu tramas en el medio (%.1f/orden), "
                   "utilizacion cuello %.0f%%, drops cola %llu\n",
                   grids[gi].name, sent, elapsed,
                   (unsigned long long)(sim.stats.frames_tx - frames0),
                   (double)(sim.stats.frames_tx - frames0) / sent,
                   100.0 * (double)(rsim_max_link_busy_ticks(&sim) - busy0) /
                       (elapsed * (double)RSIM_TICKS_PER_MS),
                   (unsigned long long)sim.stats.queue_drops);
            rsim_free(&sim);
        }
    }

    /* ---- Letras: solo píxeles que cambian (diff) vs panel entero ---- */
    {
        int changed = 0, elapsed;
        uint64_t frames0;
        build_grid(11, 5, 300);
        CHECK(wait_discovery(MASTER_ID, 55, 30000) >= 0);
        frames0 = sim.stats.frames_tx;
        for (i = 0; i < sim.node_count; i++) {
            rsim_node_t *n = &sim.nodes[i];
            if (n->used && !n->is_master && (i % 3) == 0) {
                rsim_master_light(&sim, MASTER_ID, n->id, 0, 255, 0, 255);
                changed++;
            }
        }
        elapsed = 0;
        while (count_led(0, 96, 0) < changed && elapsed < 5000) {
            rsim_step_ms(&sim, 10);
            elapsed += 10;
        }
        CHECK(count_led(0, 96, 0) == changed);
        printf("MEDIDA letras paso de scroll diff %d/%d pixeles: %d ms, "
               "%llu tramas -> %.1f pasos/s sostenibles\n",
               changed, 54, elapsed,
               (unsigned long long)(sim.stats.frames_tx - frames0),
               1000.0 / elapsed);
        rsim_free(&sim);
    }

    /* ---- Ráfaga sin acompasar: la cola TX manda ---- */
    {
        int lit;
        build_grid(11, 5, 301);
        CHECK(wait_discovery(MASTER_ID, 55, 30000) >= 0);
        sim.tx_queue_frames = 8; /* anillo pequeño tipo HAL 256 B */
        for (i = 0; i < sim.node_count; i++) {
            rsim_node_t *n = &sim.nodes[i];
            if (n->used && !n->is_master)
                rsim_master_light(&sim, MASTER_ID, n->id, 255, 0, 0, 255);
        }
        rsim_step_ms(&sim, 3000);
        lit = count_led(96, 0, 0);
        printf("MEDIDA rafaga 54 ordenes cola HAL=8/lado: %d/54 LED, "
               "%llu drops de cola (el ritmo del maestro protege)\n",
               lit, (unsigned long long)sim.stats.queue_drops);
        /* Lo que se pierda por cola pequeña lo sana el refresco
         * periódico de la aplicación reenviando lo que falta. */
        for (i = 0; i < sim.node_count; i++) {
            rsim_node_t *n = &sim.nodes[i];
            if (n->used && !n->is_master && !led_is(n->id, 96, 0, 0))
                rsim_master_light(&sim, MASTER_ID, n->id, 255, 0, 0, 255);
        }
        rsim_step_ms(&sim, 3000);
        CHECK(count_led(96, 0, 0) == 54);
        rsim_free(&sim);
    }

    /* ---- Pérdidas, corrupción y duplicados (línea de 4 saltos) ---- */
    {
        struct { const char *name; double drop, corrupt, dup; } cfgs[] = {
            {"perdida 5%", 0.05, 0, 0}, {"perdida 10%", 0.10, 0, 0},
            {"perdida 20%", 0.20, 0, 0}, {"corrupcion 10%", 0, 0.10, 0},
            {"corrupcion 20%", 0, 0.20, 0}, {"duplicado 50%", 0, 0, 0.5},
            {"perdida+corrupcion 10%+10%", 0.10, 0.10, 0},
        };
        size_t ci;
        for (ci = 0; ci < sizeof(cfgs) / sizeof(cfgs[0]); ci++) {
            rsim_node_t *m;
            int delivered = 0, trials = 50;
            far = build_line(4, 400 + (uint32_t)ci);
            CHECK(wait_discovery(MASTER_ID, 5, 15000) >= 0);
            sim.drop_p = cfgs[ci].drop;
            sim.corrupt_p = cfgs[ci].corrupt;
            sim.dup_p = cfgs[ci].dup;
            m = rsim_find(&sim, MASTER_ID);
            for (i = 0; i < trials; i++) {
                int before = m->touches;
                rsim_touch(&sim, far, (i & 1) == 0);
                rsim_step_ms(&sim, 700);
                if (m->touches > before)
                    delivered++;
                CHECK(m->touches - before <= 1); /* dedup: nunca doble */
            }
            printf("MEDIDA %s toque 4 saltos: %d/%d entregados, "
                   "descartadas %llu corruptas %llu duplicadas %llu\n",
                   cfgs[ci].name, delivered, trials,
                   (unsigned long long)sim.stats.dropped_fault,
                   (unsigned long long)sim.stats.corrupted_fault,
                   (unsigned long long)sim.stats.duplicated_fault);
            if (cfgs[ci].dup > 0)
                CHECK(delivered == trials);
            else
                CHECK(delivered >= trials * 4 / 5);
            rsim_free(&sim);
        }
    }

    /* Órdenes con pérdida: el reintento del maestro recupera. */
    {
        int delivered = 0, trials = 30;
        far = build_line(4, 450);
        CHECK(wait_discovery(MASTER_ID, 5, 15000) >= 0);
        sim.drop_p = 0.10;
        sim.corrupt_p = 0.10;
        for (i = 0; i < trials; i++) {
            uint8_t want = (i & 1) ? 96 : 0;
            if (i & 1)
                rsim_master_light(&sim, MASTER_ID, far, 255, 0, 0, 255);
            else
                rsim_master_off(&sim, MASTER_ID, far);
            rsim_step_ms(&sim, 700);
            if (led_is(far, want, 0, 0))
                delivered++;
        }
        printf("MEDIDA perdida+corrupcion 10%%+10%% orden 4 saltos: "
               "%d/%d aplicadas\n", delivered, trials);
        CHECK(delivered >= trials * 4 / 5);
        rsim_free(&sim);
    }

    /* ---- Colisiones: CSMA sí/no, toques simultáneos ---- */
    {
        int delivered_csma = 0, delivered_raw = 0;
        uint64_t coll_csma, coll_raw, garbled_raw;
        build_grid(3, 3, 500);
        CHECK(wait_discovery(MASTER_ID, 9, 15000) >= 0);
        for (i = 0; i < sim.node_count; i++)
            if (!sim.nodes[i].is_master)
                rsim_touch(&sim, sim.nodes[i].id, true);
        rsim_step_ms(&sim, 3000);
        delivered_csma = rsim_find(&sim, MASTER_ID)->touches;
        coll_csma = sim.stats.collisions;
        rsim_free(&sim);

        build_grid(3, 3, 500);
        sim.csma = false;
        /* Sin CSMA el descubrimiento puede no completar: es el
         * contraste que se mide, no un requisito. */
        rsim_step_ms(&sim, 10000);
        printf("MEDIDA sin CSMA forma tras 10 s: %d/9\n",
               shape_count(MASTER_ID));
        {
            int before = rsim_find(&sim, MASTER_ID)->touches;
            for (i = 0; i < sim.node_count; i++)
                if (!sim.nodes[i].is_master)
                    rsim_touch(&sim, sim.nodes[i].id, true);
            rsim_step_ms(&sim, 3000);
            delivered_raw = rsim_find(&sim, MASTER_ID)->touches - before;
        }
        coll_raw = sim.stats.collisions;
        garbled_raw = sim.stats.garbled_bytes;
        printf("MEDIDA 8 toques simultaneos 3x3: CSMA %d/8 "
               "(colisiones %llu), sin CSMA %d/8 (colisiones %llu, "
               "bytes garabateados %llu)\n",
               delivered_csma, (unsigned long long)coll_csma,
               delivered_raw, (unsigned long long)coll_raw,
               (unsigned long long)garbled_raw);
        CHECK(delivered_csma == 8);
        CHECK(coll_raw > coll_csma);
        rsim_free(&sim);
    }

    /* ---- Microcortes y rebotes de contacto ---- */
    {
        rsim_node_t *m;
        int before;
        far = build_line(3, 600);
        CHECK(wait_discovery(MASTER_ID, 4, 15000) >= 0);
        m = rsim_find(&sim, MASTER_ID);
        /* Corte global de 200 ms justo al tocar: reintentos ACK. */
        before = m->touches;
        rsim_microcut(&sim, 200);
        rsim_touch(&sim, far, true);
        t = wait_touch(MASTER_ID, before, 3000);
        CHECK(t >= 0);
        printf("MEDIDA microcorte global 200 ms: toque entregado en "
               "%d ms, bytes cortados %llu\n", t,
               (unsigned long long)sim.stats.cut_bytes);
        /* Corte de 1 s en un enlace: supera reintentos del primer
         * salto si el toque nace en el corte; al volver, el siguiente
         * toque entra y no hay vecino dado por perdido (< 3,5 s). */
        rsim_link_cut(&sim, slave_id(2, 0), far, 1000);
        before = m->touches;
        rsim_touch(&sim, far, false);
        rsim_step_ms(&sim, 700);
        printf("MEDIDA corte enlace 1 s: toque durante el corte %s\n",
               m->touches > before ? "entregado" : "perdido (esperado)");
        rsim_step_ms(&sim, 600);
        before = m->touches;
        rsim_touch(&sim, far, true);
        CHECK(wait_touch(MASTER_ID, before, 2000) >= 0);
        CHECK(shape_count(MASTER_ID) == 4);
        /* Rebote: 5 ms abierto / 5 ms cerrado durante 500 ms. */
        before = m->touches;
        rsim_touch(&sim, far, false);
        for (i = 0; i < 50; i++) {
            rsim_link_cut(&sim, slave_id(2, 0), far, 5);
            rsim_step_ms(&sim, 10);
        }
        rsim_step_ms(&sim, 1000);
        printf("MEDIDA rebote 5/5 ms x500 ms: toque %s\n",
               m->touches > before ? "entregado" : "perdido");
        /* Corte largo 4 s: vecino perdido y recuperación al volver. */
        rsim_link_cut(&sim, slave_id(2, 0), far, 4000);
        rsim_step_ms(&sim, 4500);
        printf("MEDIDA corte enlace 4 s: forma durante %d/4, "
               "coordinador del aislado %s\n", shape_count(MASTER_ID),
               rsim_find(&sim, far)->node.coordinator_id ? "recordado"
                                                          : "olvidado");
        rsim_step_ms(&sim, 3000);
        before = m->touches;
        rsim_touch(&sim, far, true);
        CHECK(wait_touch(MASTER_ID, before, 2000) >= 0);
        CHECK(shape_count(MASTER_ID) == 4);
        rsim_free(&sim);
    }

    /* ---- Hot-plug: quitar/poner, añadir en caliente ---- */
    {
        rsim_node_t *m;
        int before;
        far = build_line(3, 700);
        CHECK(wait_discovery(MASTER_ID, 4, 15000) >= 0);
        m = rsim_find(&sim, MASTER_ID);
        rsim_remove(&sim, slave_id(2, 0)); /* parte la línea */
        rsim_step_ms(&sim, 500);
        before = m->touches;
        rsim_touch(&sim, far, true);
        rsim_step_ms(&sim, 800);
        CHECK(m->touches == before);
        rsim_place(&sim, slave_id(2, 0));
        t = wait_discovery(MASTER_ID, 4, 10000);
        CHECK(t >= 0);
        before = m->touches;
        rsim_touch(&sim, far, true);
        CHECK(wait_touch(MASTER_ID, before, 2000) >= 0);
        printf("MEDIDA hot-plug puente linea: recomposicion %d ms\n", t);
        /* Añadir un píxel nuevo al final en caliente. */
        rsim_add_slave(&sim, 4, 0, slave_id(4, 0));
        t = wait_discovery(MASTER_ID, 5, 10000);
        CHECK(t >= 0);
        before = m->touches;
        rsim_touch(&sim, slave_id(4, 0), true);
        CHECK(wait_touch(MASTER_ID, before, 2000) >= 0);
        printf("MEDIDA hot-plug pixel nuevo: descubierto en %d ms\n", t);
        /* Quitar el vecino directo del maestro: la forma lo nota. */
        rsim_remove(&sim, slave_id(1, 0));
        {
            int elapsed = 0;
            while (shape_count(MASTER_ID) >= 5 && elapsed < 10000) {
                rsim_step_ms(&sim, 50);
                elapsed += 50;
            }
            printf("MEDIDA quitar vecino directo: forma %d/5 tras "
                   "%d ms\n", shape_count(MASTER_ID), elapsed);
            CHECK(shape_count(MASTER_ID) < 5);
        }
        rsim_free(&sim);
    }

    /* Quitar el centro de una 3x3: la malla rodea el hueco. */
    {
        rsim_node_t *m;
        int before;
        far = build_grid(3, 3, 701);
        CHECK(wait_discovery(MASTER_ID, 9, 15000) >= 0);
        rsim_remove(&sim, slave_id(1, 1));
        rsim_step_ms(&sim, 5000); /* timeout de vecino 3,5 s */
        m = rsim_find(&sim, MASTER_ID);
        before = m->touches;
        rsim_touch(&sim, far, true);
        CHECK(wait_touch(MASTER_ID, before, 2000) >= 0);
        CHECK(shape_count(MASTER_ID) == 8);
        printf("MEDIDA 3x3 sin centro: toque esquina OK, forma %d/9\n", shape_count(MASTER_ID));
        rsim_free(&sim);
    }

    /* ---- Fragmento sin energía ---- */
    {
        rsim_node_t *m;
        int before, x, y;
        build_grid(5, 5, 800);
        CHECK(wait_discovery(MASTER_ID, 25, 20000) >= 0);
        /* Mitad derecha sin energía: apagada del todo. */
        for (y = 0; y < 5; y++)
            for (x = 3; x < 5; x++)
                rsim_set_power(&sim, slave_id(x, y), false);
        rsim_step_ms(&sim, 5000);
        printf("MEDIDA fragmento sin energia 5x5 (10 pixeles off): "
               "forma %d/25\n", shape_count(MASTER_ID));
        CHECK(shape_count(MASTER_ID) == 15);
        CHECK(led_is(slave_id(4, 4), 0, 0, 0));
        m = rsim_find(&sim, MASTER_ID);
        before = m->touches;
        rsim_touch(&sim, slave_id(4, 4), true); /* sin energía: nada */
        rsim_touch(&sim, slave_id(2, 4), true); /* con energía: llega */
        CHECK(wait_touch(MASTER_ID, before, 2000) >= 0);
        rsim_step_ms(&sim, 500);
        CHECK(m->touches == before + 1);
        /* Vuelve la energía: boot + redescubrimiento. */
        for (y = 0; y < 5; y++)
            for (x = 3; x < 5; x++)
                rsim_set_power(&sim, slave_id(x, y), true);
        t = wait_discovery(MASTER_ID, 25, 20000);
        CHECK(t >= 0);
        printf("MEDIDA fragmento re-energizado: forma completa en "
               "%d ms\n", t);
        rsim_free(&sim);
    }

    /* ---- El maestro desaparece y vuelve (reinicio) ---- */
    {
        rsim_node_t *m;
        int before;
        far = build_grid(3, 3, 900);
        CHECK(wait_discovery(MASTER_ID, 9, 15000) >= 0);
        rsim_master_light(&sim, MASTER_ID, far, 0, 0, 255, 255);
        CHECK(wait_led(far, 0, 0, 96, 2000) >= 0);
        rsim_remove(&sim, MASTER_ID);
        rsim_step_ms(&sim, 5000);
        /* Sin maestro: coordinador olvidado, luz conservada, toque
         * en broadcast sin colgar el nodo. */
        CHECK(rsim_find(&sim, far)->node.coordinator_id == 0);
        CHECK(led_is(far, 0, 0, 96));
        rsim_touch(&sim, far, true);
        rsim_step_ms(&sim, 1000);
        printf("MEDIDA maestro ausente 5 s: coordinador olvidado, "
               "luz conservada, timeouts ACK esquina %lu\n",
               (unsigned long)rsim_find(&sim, far)->node.stat_ack_timeouts);
        rsim_place(&sim, MASTER_ID); /* maestro reiniciado */
        t = wait_discovery(MASTER_ID, 9, 20000);
        CHECK(t >= 0);
        m = rsim_find(&sim, MASTER_ID);
        before = m->touches;
        rsim_touch(&sim, far, true);
        CHECK(wait_touch(MASTER_ID, before, 2000) >= 0);
        printf("MEDIDA maestro reiniciado: redescubrimiento %d ms\n", t);
        rsim_free(&sim);
    }

    /* ---- Dos maestros: elección determinista y relevo ---- */
    {
        const uint32_t master_b = 0x0F00u; /* id menor: gana */
        rsim_node_t *ma, *mb;
        int before;
        rsim_init(&sim, 1000);
        rsim_add_master(&sim, 0, 0, MASTER_ID);
        rsim_add_slave(&sim, 1, 0, slave_id(1, 0));
        rsim_add_slave(&sim, 2, 0, slave_id(2, 0));
        rsim_add_slave(&sim, 0, 1, slave_id(0, 1));
        rsim_add_slave(&sim, 1, 1, slave_id(1, 1));
        rsim_add_slave(&sim, 2, 1, slave_id(2, 1));
        rsim_add_slave(&sim, 0, 2, slave_id(0, 2));
        rsim_add_slave(&sim, 1, 2, slave_id(1, 2));
        rsim_add_master(&sim, 2, 2, master_b);
        rsim_step_ms(&sim, 8000);
        CHECK(all_coordinated(master_b));
        ma = rsim_find(&sim, MASTER_ID);
        mb = rsim_find(&sim, master_b);
        before = mb->touches;
        rsim_touch(&sim, slave_id(1, 1), true);
        rsim_step_ms(&sim, 1000);
        CHECK(mb->touches == before + 1);
        printf("MEDIDA dos maestros: esclavos con el de id menor, "
               "toque al ganador (A vio %d, B vio %d)\n",
               ma->touches, mb->touches);
        /* Orden del maestro perdedor a su vecino: ignorada. */
        rsim_master_light(&sim, MASTER_ID, slave_id(1, 0),
                          255, 0, 0, 255);
        rsim_step_ms(&sim, 1000);
        CHECK(led_is(slave_id(1, 0), 0, 0, 0));
        rsim_master_light(&sim, master_b, slave_id(1, 0),
                          255, 0, 0, 255);
        CHECK(wait_led(slave_id(1, 0), 96, 0, 0, 3000) >= 0);
        /* Se va el ganador: relevo al otro tras expiración. */
        rsim_remove(&sim, master_b);
        t = wait_discovery(MASTER_ID, 8, 20000);
        CHECK(t >= 0);
        CHECK(all_coordinated(MASTER_ID));
        before = ma->touches;
        rsim_touch(&sim, slave_id(1, 1), true);
        CHECK(wait_touch(MASTER_ID, before, 2000) >= 0);
        printf("MEDIDA dos maestros, se va el ganador: relevo en "
               "%d ms\n", t);
        rsim_free(&sim);
    }

    /* ---- Reinicios repetidos: la secuencia no debe enmudecer ---- */
    {
        rsim_node_t *m;
        int delivered = 0, cycles = 20;
        far = build_line(3, 1100);
        CHECK(wait_discovery(MASTER_ID, 4, 15000) >= 0);
        m = rsim_find(&sim, MASTER_ID);
        for (i = 0; i < cycles; i++) {
            int before;
            rsim_set_power(&sim, far, false);
            rsim_step_ms(&sim, 50);
            rsim_set_power(&sim, far, true);
            rsim_step_ms(&sim, 300);
            before = m->touches;
            rsim_touch(&sim, far, true);
            rsim_step_ms(&sim, 700);
            if (m->touches > before)
                delivered++;
        }
        printf("MEDIDA reinicio esclavo x%d: toque tras boot %d/%d\n",
               cycles, delivered, cycles);
        CHECK(delivered == cycles);
        rsim_free(&sim);
    }

    /* ---- Duplicados, reordenación y tramas forjadas inyectadas ---- */
    {
        rsim_node_t *m;
        int before;
        tacmag_frame_t fr;
        uint8_t wire[TACMAG_MAX_WIRE];
        size_t wl = 0;
        far = build_line(2, 1200);
        CHECK(wait_discovery(MASTER_ID, 3, 15000) >= 0);
        m = rsim_find(&sim, MASTER_ID);
        /* TOUCH duplicado exacto inyectado dos veces: cuenta una. */
        memset(&fr, 0, sizeof(fr));
        fr.type = TACMAG_MSG_TOUCH;
        fr.src = far;
        fr.dst = MASTER_ID;
        fr.seq = 0x7000;
        fr.ttl = 16;
        fr.payload_len = (uint8_t)tacmag_payload_touch(fr.payload, true, 0, 1);
        tacmag_encode(&fr, wire, sizeof(wire), &wl);
        before = m->touches;
        rsim_inject_wire(&sim, slave_id(1, 0), TACMAG_SIDE_EAST,
                         wire, wl, 0);
        rsim_inject_wire(&sim, slave_id(1, 0), TACMAG_SIDE_EAST,
                         wire, wl, 200);
        rsim_step_ms(&sim, 1000);
        CHECK(m->touches == before + 1);
        /* Reordenación press/release: hoy gana el último en llegar
         * (limitación documentada, sin orden por secuencia). */
        fr.seq = 0x7001;
        fr.payload_len = (uint8_t)tacmag_payload_touch(fr.payload, true, 0, 1);
        tacmag_encode(&fr, wire, sizeof(wire), &wl);
        rsim_inject_wire(&sim, slave_id(1, 0), TACMAG_SIDE_EAST,
                         wire, wl, 300); /* press retardado */
        fr.seq = 0x7002;
        fr.payload_len = (uint8_t)tacmag_payload_touch(fr.payload, false, 0, 1);
        tacmag_encode(&fr, wire, sizeof(wire), &wl);
        rsim_inject_wire(&sim, slave_id(1, 0), TACMAG_SIDE_EAST,
                         wire, wl, 0); /* release primero */
        rsim_step_ms(&sim, 1000);
        printf("MEDIDA reordenacion press/release: estado final en "
               "maestro pressed=%d (limitacion conocida)\n",
               m->last_touch_pressed ? 1 : 0);
        /* Luz forjada de un src que no es el coordinador: ignorada. */
        memset(&fr, 0, sizeof(fr));
        fr.type = TACMAG_MSG_LIGHT;
        fr.src = 0x9999u;
        fr.dst = far;
        fr.seq = 1;
        fr.ttl = 16;
        fr.payload_len = (uint8_t)tacmag_payload_light(fr.payload,
                                                       255, 0, 0, 255);
        tacmag_encode(&fr, wire, sizeof(wire), &wl);
        rsim_inject_wire(&sim, far, TACMAG_SIDE_WEST, wire, wl, 0);
        rsim_step_ms(&sim, 500);
        CHECK(led_is(far, 0, 0, 0));
        /* Ruido crudo en un parser y recuperación inmediata. */
        {
            uint8_t noise[200];
            int j;
            for (j = 0; j < 200; j++)
                noise[j] = (uint8_t)(j * 73 + 19);
            rsim_inject_noise(&sim, far, TACMAG_SIDE_WEST,
                              noise, sizeof(noise), 0);
            rsim_step_ms(&sim, 500);
        }
        rsim_master_light(&sim, MASTER_ID, far, 0, 255, 0, 255);
        CHECK(wait_led(far, 0, 96, 0, 3000) >= 0);
        rsim_free(&sim);
    }

    /* ---- Alcance TTL 128: línea de 40 saltos (antes 16) ---- */
    {
        rsim_node_t *m;
        int before;
        build_line(40, 1300);
        CHECK(wait_discovery(MASTER_ID, 41, 60000) >= 0);
        m = rsim_find(&sim, MASTER_ID);
        before = m->touches;
        rsim_touch(&sim, slave_id(40, 0), true);
        CHECK(wait_touch(MASTER_ID, before, 10000) >= 0);
        CHECK(m->last_touch_src == slave_id(40, 0));
        rsim_master_light(&sim, MASTER_ID, slave_id(40, 0),
                          255, 0, 0, 255);
        CHECK(wait_led(slave_id(40, 0), 96, 0, 0, 10000) >= 0);
        printf("MEDIDA TTL 128: salto 40 alcanza en ambos sentidos "
               "(forma %d)\n", shape_count(MASTER_ID));
        rsim_free(&sim);
    }


    /* ---- Descubrimiento con cola TX pequeña (anillo HAL 256 B) ---- */
    {
        build_grid(8, 8, 1400);
        sim.tx_queue_frames = 11;
        t = wait_discovery(MASTER_ID, 64, 30000);
        printf("MEDIDA 8x8 descubrimiento cola TX=11/lado: %d ms, "
               "drops cola %llu, cola max %d\n", t,
               (unsigned long long)sim.stats.queue_drops,
               sim.stats.max_queue_depth);
        CHECK(t >= 0);
        rsim_free(&sim);
    }

    /* ---- Boot escalonado frente a sincronizado (8x8) ---- */
    {
        int x, y;
        rsim_init(&sim, 1401);
        rsim_add_master(&sim, 0, 0, MASTER_ID);
        for (y = 0; y < 8; y++)
            for (x = 0; x < 8; x++)
                if (x || y) {
                    rsim_add_slave(&sim, x, y, slave_id(x, y));
                    rsim_step_ms(&sim, 7); /* encendido escalonado */
                }
        t = wait_discovery(MASTER_ID, 64, 30000);
        printf("MEDIDA 8x8 boot escalonado 7 ms/pixel: forma completa "
               "%d ms tras el ultimo, colisiones %llu\n", t,
               (unsigned long long)sim.stats.collisions);
        CHECK(t >= 0);
        rsim_free(&sim);
    }

    /* ---- Toque bajo carga: actualización completa en curso ---- */
    {
        rsim_node_t *m;
        int before;
        far = build_grid(8, 8, 1402);
        CHECK(wait_discovery(MASTER_ID, 64, 30000) >= 0);
        for (i = 0; i < sim.node_count; i++) {
            rsim_node_t *n = &sim.nodes[i];
            if (n->used && !n->is_master)
                rsim_master_light(&sim, MASTER_ID, n->id,
                                  255, 255, 255, 255);
        }
        rsim_step_ms(&sim, 100); /* actualización en pleno vuelo */
        m = rsim_find(&sim, MASTER_ID);
        before = m->touches;
        rsim_touch(&sim, far, true);
        t = wait_touch(MASTER_ID, before, 5000);
        printf("MEDIDA toque esquina durante actualizacion 8x8: "
               "%d ms\n", t);
        CHECK(t >= 0);
        rsim_step_ms(&sim, 3000);
        CHECK(count_led(96, 96, 96) == 63);
        rsim_free(&sim);
    }

    /* ---- Wrap del reloj de 32 bits (49,7 días) ---- */
    {
        rsim_node_t *m;
        int before;
        rsim_init(&sim, 1403);
        /* Arrancar 2 s antes del wrap de now_ms. */
        rsim_jump_ms(&sim, 0xFFFFFFFFu - 2000u);
        rsim_add_master(&sim, 0, 0, MASTER_ID);
        rsim_add_slave(&sim, 1, 0, slave_id(1, 0));
        rsim_add_slave(&sim, 2, 0, slave_id(2, 0));
        rsim_step_ms(&sim, 3000); /* cruza el wrap */
        m = rsim_find(&sim, MASTER_ID);
        before = m->touches;
        rsim_touch(&sim, slave_id(2, 0), true);
        CHECK(wait_touch(MASTER_ID, before, 2000) >= 0);
        rsim_master_light(&sim, MASTER_ID, slave_id(2, 0),
                          255, 0, 0, 255);
        CHECK(wait_led(slave_id(2, 0), 96, 0, 0, 2000) >= 0);
        printf("MEDIDA wrap reloj 32 bits: toque y orden OK tras "
               "cruzar\n");
        rsim_free(&sim);
    }

    /* ---- Dos píxeles con el mismo id: degradación sin cuelgue ---- */
    {
        rsim_init(&sim, 1404);
        rsim_add_master(&sim, 0, 0, MASTER_ID);
        rsim_add_slave(&sim, 1, 0, 0x2001u);
        rsim_add_slave(&sim, 2, 0, 0x2001u); /* id duplicado */
        rsim_add_slave(&sim, 3, 0, slave_id(3, 0));
        rsim_step_ms(&sim, 5000);
        printf("MEDIDA id duplicado: forma %d (un solo nodo logico), "
               "sin cuelgue\n", shape_count(MASTER_ID));
        rsim_free(&sim);
    }

    test_master_relay();
    printf("%d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
