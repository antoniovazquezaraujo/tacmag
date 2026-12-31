#include "tacmag_rsim.h"

#include <stdlib.h>
#include <string.h>

static const int DX[4] = {0, 1, 0, -1};
static const int DY[4] = {-1, 0, 1, 0};

/* ---------- estructuras internas ---------- */

typedef struct {
    uint8_t wire[TACMAG_MAX_WIRE];
    uint8_t len;
    uint64_t enqueue_tick;
    uint64_t not_before_tick;
    bool deferred;
} tx_frame_t;

typedef struct {
    tx_frame_t frames[RSIM_TX_QUEUE_FRAMES];
    int head, tail, count;
} tx_queue_t;

enum { EV_BYTE, EV_WAKE, EV_TICK, EV_ENQUEUE };

typedef struct {
    uint64_t tick;
    uint64_t seq;
    int kind;
    int from; /* índice emisor, -1 = inyección */
    int to;
    tacmag_side_t side; /* lado de entrada en el receptor */
    uint8_t byte;
    bool inject;
    uint8_t wire[TACMAG_MAX_WIRE]; /* solo EV_ENQUEUE (duplicado) */
    uint8_t wire_len;
} event_t;

typedef struct {
    int a, b; /* índices de nodo, a < b; b = -1: lado al vacío */
    int from;
    uint64_t start, end;
    uint8_t wire[TACMAG_MAX_WIRE];
    uint8_t len;
} tx_record_t;

typedef struct {
    int a, b;
    uint64_t busy_ticks;
    uint64_t busy_until;
    tx_record_t recent[2]; /* ultimas transmisiones por sentido */
    int recent_next;
} link_stat_t;

#define MAX_TX_RECORDS 1024
#define MAX_LINK_STATS 1024

typedef struct {
    tx_queue_t queues[RSIM_MAX_NODES][4];
    event_t *heap;
    size_t heap_len, heap_cap;
    uint64_t event_seq;
    bool wake_pending;
    uint64_t wake_tick;
    tx_record_t records[MAX_TX_RECORDS];
    int record_next;
    link_stat_t links[MAX_LINK_STATS];
    int link_count;
    int link_index[RSIM_MAX_NODES][RSIM_MAX_NODES];
    uint64_t void_busy_until[RSIM_MAX_NODES][4];
} impl_t;

static uint32_t rng_next(rsim_t *sim)
{
    uint32_t x = sim->rng ? sim->rng : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    sim->rng = x;
    return x;
}

static double rng_double(rsim_t *sim)
{
    return (double)(rng_next(sim) >> 8) / 16777216.0;
}

static void heap_push(rsim_t *sim, event_t ev)
{
    impl_t *im = sim->impl;
    size_t i;
    if (im->heap_len == im->heap_cap) {
        im->heap_cap = im->heap_cap ? im->heap_cap * 2 : 4096;
        im->heap = realloc(im->heap, im->heap_cap * sizeof(event_t));
    }
    ev.seq = im->event_seq++;
    i = im->heap_len++;
    im->heap[i] = ev;
    while (i > 0) {
        size_t parent = (i - 1) / 2;
        event_t tmp;
        if (im->heap[parent].tick < im->heap[i].tick ||
            (im->heap[parent].tick == im->heap[i].tick &&
             im->heap[parent].seq < im->heap[i].seq))
            break;
        tmp = im->heap[parent];
        im->heap[parent] = im->heap[i];
        im->heap[i] = tmp;
        i = parent;
    }
}

static event_t heap_pop(rsim_t *sim)
{
    impl_t *im = sim->impl;
    event_t top = im->heap[0];
    size_t i = 0;
    im->heap[0] = im->heap[--im->heap_len];
    for (;;) {
        size_t l = i * 2 + 1, r = l + 1, smallest = i;
        event_t tmp;
        if (l < im->heap_len &&
            (im->heap[l].tick < im->heap[smallest].tick ||
             (im->heap[l].tick == im->heap[smallest].tick &&
              im->heap[l].seq < im->heap[smallest].seq)))
            smallest = l;
        if (r < im->heap_len &&
            (im->heap[r].tick < im->heap[smallest].tick ||
             (im->heap[r].tick == im->heap[smallest].tick &&
              im->heap[r].seq < im->heap[smallest].seq)))
            smallest = r;
        if (smallest == i)
            break;
        tmp = im->heap[smallest];
        im->heap[smallest] = im->heap[i];
        im->heap[i] = tmp;
        i = smallest;
    }
    return top;
}

static void schedule_wake(rsim_t *sim, uint64_t tick)
{
    impl_t *im = sim->impl;
    event_t ev;
    if (tick < sim->now_ticks)
        tick = sim->now_ticks;
    /* Coalescer: sin esto, cada intento diferido programa otro wake
     * y el numero de eventos crece exponencialmente. */
    if (im->wake_pending && tick >= im->wake_tick)
        return;
    memset(&ev, 0, sizeof(ev));
    ev.tick = tick;
    ev.kind = EV_WAKE;
    ev.from = ev.to = -1;
    heap_push(sim, ev);
    im->wake_pending = true;
    im->wake_tick = tick;
}

static rsim_node_t *node_at(rsim_t *sim, int x, int y)
{
    int i;
    for (i = 0; i < sim->node_count; i++) {
        rsim_node_t *n = &sim->nodes[i];
        if (n->used && n->present && n->x == x && n->y == y)
            return n;
    }
    return NULL;
}

static void link_key(int from, int to, int *a, int *b)
{
    if (to < 0) {
        *a = from;
        *b = -1;
    } else if (from < to) {
        *a = from;
        *b = to;
    } else {
        *a = to;
        *b = from;
    }
}

static link_stat_t *find_link(rsim_t *sim, int a, int b, bool create)
{
    impl_t *im = sim->impl;
    int idx;
    if (b < 0)
        return NULL;
    idx = im->link_index[a][b];
    if (idx >= 0)
        return &im->links[idx];
    if (!create || im->link_count >= MAX_LINK_STATS)
        return NULL;
    idx = im->link_count++;
    memset(&im->links[idx], 0, sizeof(link_stat_t));
    im->links[idx].a = a;
    im->links[idx].b = b;
    im->link_index[a][b] = idx;
    im->link_index[b][a] = idx;
    return &im->links[idx];
}

static void add_link_busy(rsim_t *sim, int a, int b, uint64_t ticks,
                          uint64_t end)
{
    link_stat_t *l = find_link(sim, a, b, true);
    if (!l)
        return;
    l->busy_ticks += ticks;
    if (end > l->busy_until)
        l->busy_until = end;
    if (l->busy_ticks > sim->stats.busy_ticks_max_link)
        sim->stats.busy_ticks_max_link = l->busy_ticks;
}

/* ¿Medio ocupado en el enlace (a,b)? Devuelve tick de liberación. */
static uint64_t medium_busy_until(rsim_t *sim, int a, int b)
{
    link_stat_t *l = find_link(sim, a, b, false);
    if (!l)
        return 0;
    return l->busy_until > sim->now_ticks ? l->busy_until : 0;
}

static void start_tx(rsim_t *sim, rsim_node_t *from, tacmag_side_t side,
                     tx_frame_t *frame)
{
    impl_t *im = sim->impl;
    rsim_node_t *to = node_at(sim, from->x + DX[side], from->y + DY[side]);
    int a, b, i;
    uint64_t start = sim->now_ticks;
    uint64_t end = start + (uint64_t)frame->len * RSIM_BYTE_TICKS;
    tx_record_t *rec;
    uint8_t wire[TACMAG_MAX_WIRE];
    bool drop = false;
    tacmag_frame_t decoded;

    link_key(from->index, to ? to->index : -1, &a, &b);
    if (medium_busy_until(sim, a, b) > start)
        sim->stats.collisions++;

    memcpy(wire, frame->wire, frame->len);
    sim->stats.frames_tx++;
    sim->stats.bytes_tx += frame->len;
    if (tacmag_decode(wire, frame->len, &decoded) == TACMAG_OK)
        sim->stats.frames_by_type[decoded.type]++;
    if (start - frame->enqueue_tick > sim->stats.max_queue_wait_ticks)
        sim->stats.max_queue_wait_ticks = start - frame->enqueue_tick;
    add_link_busy(sim, a, b, end - start, end);

    rec = &im->records[im->record_next];
    im->record_next = (im->record_next + 1) % MAX_TX_RECORDS;
    rec->a = a;
    rec->b = b;
    rec->from = from->index;
    rec->start = start;
    rec->end = end;
    rec->len = frame->len;
    memcpy(rec->wire, wire, frame->len);
    if (to) {
        link_stat_t *l = find_link(sim, a, b, true);
        if (l) {
            l->recent[l->recent_next] = *rec;
            l->recent_next = (l->recent_next + 1) % 2;
        }
    } else {
        im->void_busy_until[from->index][side] = end;
    }

    if (to && sim->drop_p > 0 && rng_double(sim) < sim->drop_p) {
        drop = true;
        sim->stats.dropped_fault++;
    }
    if (to && !drop && sim->corrupt_p > 0 &&
        rng_double(sim) < sim->corrupt_p) {
        int pos = (int)(rng_next(sim) % frame->len);
        wire[pos] ^= (uint8_t)(1u << (rng_next(sim) % 8u));
        sim->stats.corrupted_fault++;
        memcpy(rec->wire, wire, frame->len);
        {
            link_stat_t *l = find_link(sim, a, b, false);
            if (l) {
                int k;
                for (k = 0; k < 2; k++)
                    if (l->recent[k].from == from->index &&
                        l->recent[k].start == start)
                        memcpy(l->recent[k].wire, wire, frame->len);
            }
        }
    }

    if (to && !drop) {
        for (i = 0; i < frame->len; i++) {
            event_t ev;
            memset(&ev, 0, sizeof(ev));
            ev.tick = start + (uint64_t)(i + 1) * RSIM_BYTE_TICKS;
            ev.kind = EV_BYTE;
            ev.from = from->index;
            ev.to = to->index;
            ev.side = (tacmag_side_t)((side + 2) % 4);
            ev.byte = wire[i];
            heap_push(sim, ev);
        }
        if (sim->dup_p > 0 && rng_double(sim) < sim->dup_p) {
            /* Copia retardada reencolada en el emisor: pasa por su
             * cola TX y el CSMA, como una retransmisión real, en vez
             * de intercalar bytes en el parser receptor. */
            event_t ev;
            sim->stats.duplicated_fault++;
            memset(&ev, 0, sizeof(ev));
            ev.tick = sim->now_ticks +
                      (uint64_t)sim->dup_delay_ms * RSIM_TICKS_PER_MS;
            ev.kind = EV_ENQUEUE;
            ev.from = from->index;
            ev.to = to->index;
            ev.side = side;
            memcpy(ev.wire, wire, frame->len);
            ev.wire_len = frame->len;
            heap_push(sim, ev);
        }
    }
    schedule_wake(sim, end);
}

/* Intenta arrancar la cabeza de cada cola TX. */
static void try_start_all(rsim_t *sim)
{
    impl_t *im = sim->impl;
    int i, side;
    for (i = 0; i < sim->node_count; i++) {
        rsim_node_t *n = &sim->nodes[i];
        if (!n->used || !n->present || !n->powered)
            continue;
        for (side = 0; side < 4; side++) {
            tx_queue_t *q = &im->queues[i][side];
            tx_frame_t *head;
            rsim_node_t *to;
            int a, b;
            uint64_t busy_until;
            if (q->count == 0)
                continue;
            head = &q->frames[q->head];
            if (head->not_before_tick > sim->now_ticks) {
                schedule_wake(sim, head->not_before_tick);
                continue;
            }
            to = node_at(sim, n->x + DX[side], n->y + DY[side]);
            link_key(i, to ? to->index : -1, &a, &b);
            busy_until = to ? medium_busy_until(sim, a, b)
                            : im->void_busy_until[i][side];
            if (sim->csma && busy_until > sim->now_ticks) {
                /* Escuchar antes de hablar + backoff 0-1,5 ms. */
                uint64_t backoff = rng_next(sim) % (288u + 1u);
                head->not_before_tick = busy_until + backoff;
                head->deferred = true;
                schedule_wake(sim, head->not_before_tick);
                continue;
            }
            {
                tx_frame_t frame = *head;
                q->head = (q->head + 1) % RSIM_TX_QUEUE_FRAMES;
                q->count--;
                start_tx(sim, n, (tacmag_side_t)side, &frame);
            }
        }
    }
}

static void enqueue_tx(rsim_node_t *n, tacmag_side_t side,
                       const uint8_t *bytes, size_t len)
{
    rsim_t *sim = n->sim;
    impl_t *im = sim->impl;
    tx_queue_t *q;
    tx_frame_t *f;
    if (!n->present || !n->powered || len > TACMAG_MAX_WIRE)
        return;
    q = &im->queues[n->index][side];
    if (q->count >= sim->tx_queue_frames) {
        sim->stats.queue_drops++;
        return;
    }
    f = &q->frames[q->tail];
    memcpy(f->wire, bytes, len);
    f->len = (uint8_t)len;
    f->enqueue_tick = sim->now_ticks;
    f->not_before_tick = 0;
    f->deferred = false;
    q->tail = (q->tail + 1) % RSIM_TX_QUEUE_FRAMES;
    q->count++;
    if (q->count > sim->stats.max_queue_depth)
        sim->stats.max_queue_depth = q->count;
    schedule_wake(sim, sim->now_ticks);
}

/* ---------- HAL de esclavo y maestro ---------- */

static void slave_tx(void *ctx, tacmag_side_t side,
                     const uint8_t *bytes, size_t len)
{
    enqueue_tx((rsim_node_t *)ctx, side, bytes, len);
}
static void slave_led(void *ctx, uint8_t r, uint8_t g, uint8_t b)
{
    (void)ctx; (void)r; (void)g; (void)b;
}
static uint32_t node_now_ms(void *ctx)
{
    return (uint32_t)(((rsim_node_t *)ctx)->sim->now_ticks /
                      RSIM_TICKS_PER_MS);
}
static void master_tx(void *ctx, tacmag_side_t side,
                      const uint8_t *bytes, size_t len)
{
    enqueue_tx((rsim_node_t *)ctx, side, bytes, len);
}
static void master_local_light(void *ctx, uint8_t type,
                               const uint8_t *payload, uint8_t len)
{
    rsim_node_t *n = ctx;
    n->light_type = type;
    n->light_len = len;
    if (len && len <= sizeof(n->light_payload))
        memcpy(n->light_payload, payload, len);
}
static void master_on_touch(void *ctx, const tacmag_master_node_t *pixel,
                            bool pressed, uint16_t held_ms)
{
    rsim_node_t *n = ctx;
    n->last_touch_held_ms = held_ms;
    n->touches++;
    n->last_touch_src = pixel->id;
    n->last_touch_pressed = pressed;
    n->last_touch_tick = n->sim->now_ticks;
}
static void master_on_shape(void *ctx, const tacmag_shape_t *shape)
{
    rsim_node_t *n = ctx;
    n->shape_events++;
    n->last_shape = *shape;
}

/* ---------- API pública ---------- */

void rsim_init(rsim_t *sim, uint32_t seed)
{
    event_t ev;
    memset(sim, 0, sizeof(*sim));
    sim->impl = calloc(1, sizeof(impl_t));
    memset(((impl_t *)sim->impl)->link_index, -1,
           sizeof(((impl_t *)sim->impl)->link_index));
    sim->rng = seed ? seed : 0x1234567u;
    sim->csma = true;
    sim->tx_queue_frames = 32;
    sim->dup_delay_ms = 30;
    memset(&ev, 0, sizeof(ev));
    ev.tick = RSIM_TICKS_PER_MS;
    ev.kind = EV_TICK;
    ev.from = ev.to = -1;
    heap_push(sim, ev);
}

void rsim_free(rsim_t *sim)
{
    impl_t *im = sim->impl;
    if (im) {
        free(im->heap);
        free(im);
        sim->impl = NULL;
    }
}

static void boot_slave(rsim_node_t *n)
{
    n->hal.ctx = n;
    n->hal.tx = slave_tx;
    n->hal.led_set = slave_led;
    n->hal.now_ms = node_now_ms;
    tacmag_node_init(&n->node, &n->hal, n->id);
    tacmag_node_set_power(&n->node, true);
}

static void boot_master(rsim_node_t *n)
{
    memset(&n->mhal, 0, sizeof(n->mhal));
    n->mhal.ctx = n;
    n->mhal.tx = master_tx;
    n->mhal.now_ms = node_now_ms;
    n->mhal.local_light = master_local_light;
    n->mhal.on_touch = master_on_touch;
    n->mhal.on_shape = master_on_shape;
    n->mhal.bench_power = true;
    tacmag_master_init(&n->master, &n->mhal, n->id);
}

static int add_node(rsim_t *sim, int x, int y, uint32_t id, bool master)
{
    rsim_node_t *n;
    if (sim->node_count >= RSIM_MAX_NODES || node_at(sim, x, y))
        return -1;
    n = &sim->nodes[sim->node_count];
    memset(n, 0, sizeof(*n));
    n->used = true;
    n->is_master = master;
    n->present = true;
    n->powered = true;
    n->x = x;
    n->y = y;
    n->id = id;
    n->sim = sim;
    n->index = sim->node_count;
    if (master)
        boot_master(n);
    else
        boot_slave(n);
    return sim->node_count++;
}

int rsim_add_slave(rsim_t *sim, int x, int y, uint32_t id)
{
    return add_node(sim, x, y, id, false);
}
int rsim_add_master(rsim_t *sim, int x, int y, uint32_t id)
{
    return add_node(sim, x, y, id, true);
}

rsim_node_t *rsim_find(rsim_t *sim, uint32_t id)
{
    int i;
    for (i = 0; i < sim->node_count; i++)
        if (sim->nodes[i].used && sim->nodes[i].id == id)
            return &sim->nodes[i];
    return NULL;
}

static void clear_queues(rsim_t *sim, rsim_node_t *n)
{
    impl_t *im = sim->impl;
    int side;
    for (side = 0; side < 4; side++)
        memset(&im->queues[n->index][side], 0, sizeof(tx_queue_t));
}

void rsim_remove(rsim_t *sim, uint32_t id)
{
    rsim_node_t *n = rsim_find(sim, id);
    if (!n)
        return;
    n->present = false;
    n->powered = false;
    clear_queues(sim, n);
    if (!n->is_master)
        tacmag_node_set_power(&n->node, false);
}

void rsim_place(rsim_t *sim, uint32_t id)
{
    rsim_node_t *n = rsim_find(sim, id);
    if (!n)
        return;
    n->present = true;
    n->powered = true;
    clear_queues(sim, n);
    if (n->is_master)
        boot_master(n);
    else
        boot_slave(n); /* boot frío: RAM limpia, como en la placa */
}

void rsim_set_power(rsim_t *sim, uint32_t id, bool powered)
{
    rsim_node_t *n = rsim_find(sim, id);
    if (!n)
        return;
    if (!powered) {
        n->powered = false;
        clear_queues(sim, n);
        if (!n->is_master)
            tacmag_node_set_power(&n->node, false);
    } else {
        n->powered = true;
        clear_queues(sim, n);
        if (n->is_master)
            boot_master(n);
        else
            boot_slave(n);
    }
}

void rsim_touch(rsim_t *sim, uint32_t id, bool pressed)
{
    rsim_node_t *n = rsim_find(sim, id);
    if (n && !n->is_master && n->present && n->powered)
        tacmag_node_touch(&n->node, pressed, 0);
}

bool rsim_master_light(rsim_t *sim, uint32_t master_id, uint32_t dst,
                       uint8_t r, uint8_t g, uint8_t b, uint8_t brightness)
{
    rsim_node_t *n = rsim_find(sim, master_id);
    if (!n || !n->is_master || !n->present || !n->powered)
        return false;
    return tacmag_master_light(&n->master, dst, r, g, b, brightness);
}

bool rsim_master_off(rsim_t *sim, uint32_t master_id, uint32_t dst)
{
    rsim_node_t *n = rsim_find(sim, master_id);
    if (!n || !n->is_master || !n->present || !n->powered)
        return false;
    return tacmag_master_off(&n->master, dst);
}

void rsim_microcut(rsim_t *sim, uint32_t duration_ms)
{
    sim->cut_until_tick =
        sim->now_ticks + (uint64_t)duration_ms * RSIM_TICKS_PER_MS;
}

void rsim_link_cut(rsim_t *sim, uint32_t a, uint32_t b, uint32_t duration_ms)
{
    sim->cut_a = a;
    sim->cut_b = b;
    sim->link_cut_until_tick =
        sim->now_ticks + (uint64_t)duration_ms * RSIM_TICKS_PER_MS;
}

void rsim_inject_wire(rsim_t *sim, uint32_t id, tacmag_side_t side,
                      const uint8_t *wire, size_t len, uint32_t delay_ms)
{
    rsim_node_t *n = rsim_find(sim, id);
    size_t i;
    if (!n)
        return;
    for (i = 0; i < len; i++) {
        event_t ev;
        memset(&ev, 0, sizeof(ev));
        ev.tick = sim->now_ticks +
                  (uint64_t)delay_ms * RSIM_TICKS_PER_MS +
                  (uint64_t)(i + 1) * RSIM_BYTE_TICKS;
        ev.kind = EV_BYTE;
        ev.from = -1;
        ev.to = n->index;
        ev.side = side;
        ev.byte = wire[i];
        ev.inject = true;
        heap_push(sim, ev);
    }
}

void rsim_inject_noise(rsim_t *sim, uint32_t id, tacmag_side_t side,
                       const uint8_t *bytes, size_t len, uint32_t delay_ms)
{
    sim->stats.noise_bytes += len;
    rsim_inject_wire(sim, id, side, bytes, len, delay_ms);
}

static bool cut_active(rsim_t *sim, int from, int to, uint64_t tick)
{
    if (tick < sim->cut_until_tick)
        return true;
    if (tick < sim->link_cut_until_tick && from >= 0) {
        uint32_t fa = sim->nodes[from].id;
        uint32_t fb = sim->nodes[to].id;
        if ((fa == sim->cut_a && fb == sim->cut_b) ||
            (fa == sim->cut_b && fb == sim->cut_a))
            return true;
    }
    return false;
}

/* Byte solapado por otra transmisión en sentido contrario: wired-AND. */
static uint8_t garble_if_overlap(rsim_t *sim, const event_t *ev)
{
    int a, b, i;
    link_stat_t *l;
    uint64_t byte_start = ev->tick - RSIM_BYTE_TICKS;
    link_key(ev->from, ev->to, &a, &b);
    l = find_link(sim, a, b, false);
    if (!l)
        return ev->byte;
    for (i = 0; i < 2; i++) {
        tx_record_t *r = &l->recent[i];
        if (r->a == a && r->b == b && r->from != ev->from &&
            r->start < ev->tick && r->end > byte_start) {
            uint64_t idx = (byte_start - r->start) / RSIM_BYTE_TICKS;
            uint8_t other = idx < r->len ? r->wire[idx] : 0xFFu;
            sim->stats.garbled_bytes++;
            return (uint8_t)(ev->byte & other);
        }
    }
    return ev->byte;
}

static void deliver_byte(rsim_t *sim, const event_t *ev)
{
    rsim_node_t *to = &sim->nodes[ev->to];
    uint8_t byte = ev->byte;
    if (!to->present)
        return;
    if (!ev->inject) {
        rsim_node_t *from = &sim->nodes[ev->from];
        if (!from->present || !from->powered) {
            sim->stats.cut_bytes++;
            return;
        }
        if (cut_active(sim, ev->from, ev->to, ev->tick)) {
            sim->stats.cut_bytes++;
            return;
        }
        byte = garble_if_overlap(sim, ev);
    }
    if (to->is_master) {
        if (to->powered)
            tacmag_master_rx_byte(&to->master, ev->side, byte);
    } else {
        tacmag_node_rx_byte(&to->node, ev->side, byte);
    }
}

void rsim_step_ms(rsim_t *sim, uint32_t ms)
{
    impl_t *im = sim->impl;
    uint64_t target = sim->now_ticks + (uint64_t)ms * RSIM_TICKS_PER_MS;
    while (im->heap_len > 0 && im->heap[0].tick <= target) {
        event_t ev = heap_pop(sim);
        sim->now_ticks = ev.tick;
        if (ev.kind == EV_BYTE) {
            deliver_byte(sim, &ev);
        } else if (ev.kind == EV_ENQUEUE) {
            enqueue_tx(&sim->nodes[ev.from], ev.side, ev.wire,
                       ev.wire_len);
        } else if (ev.kind == EV_WAKE) {
            if (ev.tick == im->wake_tick)
                im->wake_pending = false;
            try_start_all(sim);
        } else if (ev.kind == EV_TICK) {
            int i;
            event_t next;
            for (i = 0; i < sim->node_count; i++) {
                rsim_node_t *n = &sim->nodes[i];
                if (!n->used || !n->present || !n->powered)
                    continue;
                if (n->is_master)
                    tacmag_master_tick(&n->master);
                else
                    tacmag_node_tick(&n->node);
            }
            memset(&next, 0, sizeof(next));
            next.tick = ev.tick + RSIM_TICKS_PER_MS;
            next.kind = EV_TICK;
            next.from = next.to = -1;
            heap_push(sim, next);
            schedule_wake(sim, sim->now_ticks);
        }
    }
    sim->now_ticks = target;
}

void rsim_jump_ms(rsim_t *sim, uint32_t ms)
{
    impl_t *im = sim->impl;
    uint64_t delta = (uint64_t)ms * RSIM_TICKS_PER_MS;
    size_t i;
    sim->now_ticks += delta;
    for (i = 0; i < im->heap_len; i++)
        im->heap[i].tick += delta;
    if (sim->cut_until_tick)
        sim->cut_until_tick += delta;
    if (sim->link_cut_until_tick)
        sim->link_cut_until_tick += delta;
    if (im->wake_pending)
        im->wake_tick += delta;
}

uint32_t rsim_now_ms(const rsim_t *sim)
{
    return (uint32_t)(sim->now_ticks / RSIM_TICKS_PER_MS);
}

void rsim_led(rsim_t *sim, uint32_t id, uint8_t *r, uint8_t *g, uint8_t *b)
{
    rsim_node_t *n = rsim_find(sim, id);
    *r = *g = *b = 0;
    if (n && !n->is_master) {
        *r = n->node.light.out_r;
        *g = n->node.light.out_g;
        *b = n->node.light.out_b;
    }
}

uint64_t rsim_link_busy_ticks(const rsim_t *sim, uint32_t a, uint32_t b)
{
    rsim_node_t *na = rsim_find((rsim_t *)sim, a);
    rsim_node_t *nb = rsim_find((rsim_t *)sim, b);
    int ka, kb;
    link_stat_t *l;
    if (!na || !nb)
        return 0;
    link_key(na->index, nb->index, &ka, &kb);
    l = find_link((rsim_t *)sim, ka, kb, false);
    return l ? l->busy_ticks : 0;
}

uint64_t rsim_max_link_busy_ticks(const rsim_t *sim)
{
    return sim->stats.busy_ticks_max_link;
}
