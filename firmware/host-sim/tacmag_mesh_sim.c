#include "tacmag_mesh_sim.h"

#include <string.h>

static const int DX[4] = {0, 1, 0, -1};   /* N E S O */
static const int DY[4] = {-1, 0, 1, 0};

static tacmag_sim_node_t *node_at(tacmag_sim_t *sim, int x, int y)
{
    int i;
    for (i = 0; i < sim->node_count; i++) {
        tacmag_sim_node_t *n = &sim->nodes[i];
        if (n->used && n->present && n->x == x && n->y == y)
            return n;
    }
    return NULL;
}

static void enqueue(tacmag_sim_t *sim, int target, tacmag_side_t side, uint8_t byte)
{
    int next = (sim->q_tail + 1) % TACMAG_SIM_QUEUE;
    if (next == sim->q_head)
        return; /* cola llena: se pierde, como un enlace saturado */
    sim->queue[sim->q_tail].deliver_ms = sim->now_ms + 1;
    sim->queue[sim->q_tail].target = target;
    sim->queue[sim->q_tail].side = side;
    sim->queue[sim->q_tail].byte = byte;
    sim->q_tail = next;
}

/* Transmisión por un lado: busca vecino en la rejilla y le encola los
 * bytes por su lado opuesto, aplicando fallos inyectados. */
static void link_tx(tacmag_sim_node_t *from, tacmag_side_t side,
                    const uint8_t *bytes, size_t len)
{
    tacmag_sim_t *sim = from->sim;
    tacmag_sim_node_t *to = node_at(sim, from->x + DX[side], from->y + DY[side]);
    size_t i;
    if (!to || !from->present)
        return;
    for (i = 0; i < len; i++) {
        uint8_t byte = bytes[i];
        sim->stat_bytes++;
        if (sim->now_ms < sim->cut_until_ms) {
            sim->stat_cut++;
            continue;
        }
        if (sim->drop_next_bytes > 0) {
            sim->drop_next_bytes--;
            sim->stat_dropped++;
            continue;
        }
        if (sim->corrupt_next_bytes > 0) {
            sim->corrupt_next_bytes--;
            byte ^= 0xFFu;
            sim->stat_corrupted++;
        }
        enqueue(sim, to->index, (tacmag_side_t)((side + 2) % 4), byte);
    }
}

static void slave_tx(void *ctx, tacmag_side_t side, const uint8_t *bytes, size_t len)
{
    link_tx((tacmag_sim_node_t *)ctx, side, bytes, len);
}
static void slave_led(void *ctx, uint8_t r, uint8_t g, uint8_t b)
{
    tacmag_sim_node_t *n = ctx;
    /* El LED visible se lee del motor de luz; aquí solo se registra
     * que el HAL fue llamado (el estado vive en node.light). */
    (void)r; (void)g; (void)b; (void)n;
}
static uint32_t sim_now(void *ctx)
{
    return ((tacmag_sim_node_t *)ctx)->sim->now_ms;
}

void tacmag_sim_init(tacmag_sim_t *sim)
{
    memset(sim, 0, sizeof(*sim));
    sim->now_ms = 1000;
}

static int add_node(tacmag_sim_t *sim, int x, int y, uint32_t id, bool master)
{
    tacmag_sim_node_t *n;
    int side;
    if (sim->node_count >= TACMAG_SIM_MAX_NODES || node_at(sim, x, y))
        return -1;
    n = &sim->nodes[sim->node_count];
    memset(n, 0, sizeof(*n));
    n->used = true;
    n->is_master = master;
    n->present = true;
    n->x = x; n->y = y; n->id = id;
    n->sim = sim;
    n->index = sim->node_count;
    /* Semilla de secuencia como el maestro real: no reutilizar
     * (src,seq) tras un reinicio simulado. */
    n->m_next_seq = (uint16_t)((id * 2654435761u) >> 16);
    tacmag_dedup_init(&n->m_dedup);
    for (side = 0; side < 4; side++)
        tacmag_parser_init(&n->m_parsers[side]);
    if (!master) {
        n->hal.ctx = n;
        n->hal.tx = slave_tx;
        n->hal.led_set = slave_led;
        n->hal.now_ms = sim_now;
        tacmag_node_init(&n->node, &n->hal, id);
        tacmag_node_set_power(&n->node, true);
    }
    return sim->node_count++;
}

int tacmag_sim_add_slave(tacmag_sim_t *sim, int x, int y, uint32_t id)
{
    return add_node(sim, x, y, id, false);
}
int tacmag_sim_add_master(tacmag_sim_t *sim, int x, int y, uint32_t id)
{
    return add_node(sim, x, y, id, true);
}

tacmag_sim_node_t *tacmag_sim_find(tacmag_sim_t *sim, uint32_t id)
{
    int i;
    for (i = 0; i < sim->node_count; i++)
        if (sim->nodes[i].used && sim->nodes[i].id == id)
            return &sim->nodes[i];
    return NULL;
}

void tacmag_sim_remove(tacmag_sim_t *sim, uint32_t id)
{
    tacmag_sim_node_t *n = tacmag_sim_find(sim, id);
    if (!n)
        return;
    n->present = false;
    if (!n->is_master)
        tacmag_node_set_power(&n->node, false);
}

void tacmag_sim_place(tacmag_sim_t *sim, uint32_t id)
{
    tacmag_sim_node_t *n = tacmag_sim_find(sim, id);
    if (!n)
        return;
    n->present = true;
    if (!n->is_master)
        tacmag_node_set_power(&n->node, true); /* boot: HELLO */
}

void tacmag_sim_set_power(tacmag_sim_t *sim, uint32_t id, bool powered)
{
    tacmag_sim_node_t *n = tacmag_sim_find(sim, id);
    if (n && !n->is_master)
        tacmag_node_set_power(&n->node, powered);
}

void tacmag_sim_microcut(tacmag_sim_t *sim, uint32_t duration_ms)
{
    sim->cut_until_ms = sim->now_ms + duration_ms;
}
void tacmag_sim_corrupt_next(tacmag_sim_t *sim, int bytes)
{
    sim->corrupt_next_bytes += bytes;
}
void tacmag_sim_drop_next(tacmag_sim_t *sim, int bytes)
{
    sim->drop_next_bytes += bytes;
}

void tacmag_sim_touch(tacmag_sim_t *sim, uint32_t id, bool pressed)
{
    tacmag_sim_node_t *n = tacmag_sim_find(sim, id);
    if (n && !n->is_master && n->present)
        tacmag_node_touch(&n->node, pressed, 0);
}

/* --- Maestro virtual mínimo --- */

static void master_send(tacmag_sim_node_t *m, uint8_t type, uint32_t dst,
                        uint8_t ttl, uint8_t flags,
                        const uint8_t *payload, uint8_t plen)
{
    tacmag_frame_t fr;
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t len = 0;
    int side;
    memset(&fr, 0, sizeof(fr));
    fr.type = type; fr.src = m->id; fr.dst = dst;
    fr.seq = m->m_next_seq++; fr.ttl = ttl; fr.flags = flags;
    fr.payload_len = plen;
    if (plen)
        memcpy(fr.payload, payload, plen);
    if (tacmag_encode(&fr, wire, sizeof(wire), &len) != TACMAG_OK)
        return;
    for (side = 0; side < 4; side++)
        link_tx(m, (tacmag_side_t)side, wire, len);
}

static void master_hello(tacmag_sim_node_t *m)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_hello(payload, TACMAG_ROLE_MASTER, 0, 1, 0);
    /* Anuncio de coordinador reenviado, como el maestro real: con
     * TTL 1 los esclavos a más de un salto nunca aprendían quién
     * era el coordinador y sus toques salían en broadcast. */
    master_send(m, TACMAG_MSG_HELLO, TACMAG_ID_BROADCAST,
                TACMAG_TTL_DEFAULT, 0, payload, (uint8_t)len);
    m->m_last_hello_ms = m->sim->now_ms;
}

void tacmag_sim_master_light(tacmag_sim_t *sim, uint32_t dst,
                             uint8_t r, uint8_t g, uint8_t b, uint8_t brightness)
{
    int i;
    uint8_t payload[8];
    size_t len = tacmag_payload_light(payload, r, g, b, brightness);
    for (i = 0; i < sim->node_count; i++)
        if (sim->nodes[i].is_master && sim->nodes[i].present)
            master_send(&sim->nodes[i], TACMAG_MSG_LIGHT, dst,
                        TACMAG_TTL_DEFAULT, TACMAG_FLAG_ACK_REQUESTED,
                        payload, (uint8_t)len);
}

void tacmag_sim_master_off(tacmag_sim_t *sim, uint32_t dst)
{
    int i;
    for (i = 0; i < sim->node_count; i++)
        if (sim->nodes[i].is_master && sim->nodes[i].present)
            master_send(&sim->nodes[i], TACMAG_MSG_OFF, dst,
                        TACMAG_TTL_DEFAULT, 0, NULL, 0);
}

static void master_rx(tacmag_sim_node_t *m, tacmag_side_t side, uint8_t byte)
{
    tacmag_frame_t fr;
    bool duplicate;
    if (!tacmag_parser_feed(&m->m_parsers[side], byte, &fr))
        return;
    duplicate = fr.type != TACMAG_MSG_HELLO &&
                fr.type != TACMAG_MSG_HEARTBEAT &&
                fr.type != TACMAG_MSG_ACK &&
                tacmag_dedup_seen_at(&m->m_dedup, fr.src, fr.seq,
                                     m->sim->now_ms);
    /* La repetición de señal de vida (pulsado con duración >0)
     * no cuenta como toque, igual que en el maestro real. */
    if (!duplicate && fr.type == TACMAG_MSG_TOUCH &&
        !(fr.payload_len >= 3 && fr.payload[0] &&
          ((fr.payload[1] | (fr.payload[2] << 8)) & 0x0FFFu) > 0)) {
        m->m_touches++;
        m->m_last_touch_src = fr.src;
        m->m_last_touch_pressed = fr.payload_len >= 1 && fr.payload[0];
    } else if (!duplicate && fr.type == TACMAG_MSG_NEIGHBOR) {
        m->m_neighbor_events++;
    }
    /* ACK de enlace al vecino directo si lo pidió. */
    if (fr.flags & TACMAG_FLAG_ACK_REQUESTED) {
        uint8_t payload[8];
        size_t len = tacmag_payload_ack(payload, fr.seq, fr.src);
        tacmag_frame_t ack;
        uint8_t wire[TACMAG_MAX_WIRE];
        size_t wlen = 0;
        memset(&ack, 0, sizeof(ack));
        ack.type = TACMAG_MSG_ACK; ack.src = m->id; ack.dst = fr.src;
        ack.seq = m->m_next_seq++; ack.ttl = TACMAG_TTL_LINK_LOCAL;
        ack.flags = TACMAG_FLAG_IS_ACK; ack.payload_len = (uint8_t)len;
        memcpy(ack.payload, payload, len);
        if (tacmag_encode(&ack, wire, sizeof(wire), &wlen) == TACMAG_OK)
            link_tx(m, side, wire, wlen);
    }
}

void tacmag_sim_step(tacmag_sim_t *sim, uint32_t ms)
{
    uint32_t step;
    int i;
    for (step = 0; step < ms; step++) {
        sim->now_ms++;
        while (sim->q_head != sim->q_tail &&
               sim->queue[sim->q_head].deliver_ms <= sim->now_ms) {
            tacmag_sim_event_t ev = sim->queue[sim->q_head];
            tacmag_sim_node_t *to = &sim->nodes[ev.target];
            sim->q_head = (sim->q_head + 1) % TACMAG_SIM_QUEUE;
            if (!to->present)
                continue;
            if (to->is_master && to->ext_rx)
                to->ext_rx(to->ext_ctx, ev.side, ev.byte);
            else if (to->is_master)
                master_rx(to, ev.side, ev.byte);
            else
                tacmag_node_rx_byte(&to->node, ev.side, ev.byte);
        }
        for (i = 0; i < sim->node_count; i++) {
            tacmag_sim_node_t *n = &sim->nodes[i];
            if (!n->used || !n->present)
                continue;
            if (n->is_master && n->ext_tick) {
                n->ext_tick(n->ext_ctx);
            } else if (n->is_master) {
                if (sim->now_ms - n->m_last_hello_ms >= 1000)
                    master_hello(n);
            } else {
                tacmag_node_tick(&n->node);
            }
        }
    }
}

void tacmag_sim_led(tacmag_sim_t *sim, uint32_t id,
                    uint8_t *r, uint8_t *g, uint8_t *b)
{
    tacmag_sim_node_t *n = tacmag_sim_find(sim, id);
    *r = *g = *b = 0;
    if (n && !n->is_master) {
        *r = n->node.light.out_r;
        *g = n->node.light.out_g;
        *b = n->node.light.out_b;
    }
}

void tacmag_sim_set_external_master(tacmag_sim_t *sim, uint32_t id,
                                    void *ctx,
                                    void (*rx)(void *, tacmag_side_t, uint8_t),
                                    void (*tick)(void *))
{
    tacmag_sim_node_t *n = tacmag_sim_find(sim, id);
    if (!n || !n->is_master)
        return;
    n->ext_ctx = ctx;
    n->ext_rx = rx;
    n->ext_tick = tick;
}

void tacmag_sim_master_tx(tacmag_sim_t *sim, uint32_t id,
                          tacmag_side_t side,
                          const uint8_t *bytes, size_t len)
{
    tacmag_sim_node_t *n = tacmag_sim_find(sim, id);
    if (n && n->is_master)
        link_tx(n, side, bytes, len);
}
