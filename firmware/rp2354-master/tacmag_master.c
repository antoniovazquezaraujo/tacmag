#include "tacmag_master.h"

#include <string.h>

static const int8_t DX[4] = {0, 1, 0, -1}; /* N E S O */
static const int8_t DY[4] = {-1, 0, 1, 0};

static uint32_t now_of(tacmag_master_t *master)
{
    return master->hal.now_ms(master->hal.ctx);
}

static bool is_screen_role(uint8_t role)
{
    return role == TACMAG_NODE_ROLE_SLAVE ||
           role == TACMAG_NODE_ROLE_MASTER;
}

static uint16_t default_capabilities(uint8_t role)
{
    switch (role) {
    case TACMAG_NODE_ROLE_SLAVE:
        return TACMAG_CAP_LIGHT | TACMAG_CAP_TOUCH;
    case TACMAG_NODE_ROLE_MASTER:
        return TACMAG_CAP_LIGHT | TACMAG_CAP_TOUCH | TACMAG_CAP_COORDINATOR;
    case TACMAG_NODE_ROLE_USB:
        return TACMAG_CAP_POWER_SOURCE;
    case TACMAG_NODE_ROLE_BATTERY:
        return TACMAG_CAP_POWER_SOURCE;
    case TACMAG_NODE_ROLE_SOUND:
        return TACMAG_CAP_SOUND;
    case TACMAG_NODE_ROLE_RADIO:
        return TACMAG_CAP_RADIO;
    default:
        return 0;
    }
}

static tacmag_master_node_t *find_mut(tacmag_master_t *master, uint32_t id)
{
    unsigned i;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        if (master->nodes[i].used && master->nodes[i].id == id)
            return &master->nodes[i];
    }
    return NULL;
}

const tacmag_master_node_t *tacmag_master_find(const tacmag_master_t *master,
                                               uint32_t id)
{
    unsigned i;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        if (master->nodes[i].used && master->nodes[i].id == id)
            return &master->nodes[i];
    }
    return NULL;
}

static tacmag_master_node_t *ensure_node(tacmag_master_t *master, uint32_t id,
                                         bool *created)
{
    tacmag_master_node_t *node = find_mut(master, id);
    unsigned i;
    *created = false;
    if (node || id == 0)
        return node;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        if (!master->nodes[i].used) {
            node = &master->nodes[i];
            memset(node, 0, sizeof(*node));
            node->used = true;
            node->id = id;
            node->role = TACMAG_NODE_ROLE_SLAVE;
            node->capabilities = default_capabilities(node->role);
            node->battery_pct = 255u;
            node->last_seen_ms = now_of(master);
            *created = true;
            master->shape_dirty = true;
            return node;
        }
    }
    master->stat_unknown_nodes++;
    return NULL;
}

static void set_edge(tacmag_master_t *master, uint32_t from_id,
                     tacmag_side_t side, uint32_t to_id, bool connected)
{
    bool created;
    tacmag_master_node_t *from = ensure_node(master, from_id, &created);
    tacmag_master_node_t *to;
    tacmag_side_t opposite;
    if (!from || (unsigned)side >= TACMAG_MASTER_SIDE_COUNT)
        return;
    opposite = (tacmag_side_t)(((unsigned)side + 2u) % 4u);
    if (connected) {
        if (from->neighbor_id[side] != to_id)
            master->shape_dirty = true;
        from->neighbor_id[side] = to_id;
        to = ensure_node(master, to_id, &created);
        if (to && to->neighbor_id[opposite] != from_id) {
            to->neighbor_id[opposite] = from_id;
            master->shape_dirty = true;
        }
    } else {
        if (from->neighbor_id[side] == to_id || to_id == 0) {
            from->neighbor_id[side] = 0;
            master->shape_dirty = true;
        }
        to = to_id ? find_mut(master, to_id) : NULL;
        if (to && to->neighbor_id[opposite] == from_id) {
            to->neighbor_id[opposite] = 0;
            master->shape_dirty = true;
        }
    }
}

/* Coordenadas de pantalla por BFS desde el maestro, cruzando solo
 * aristas entre píxeles. Un módulo batería/sonido/radio pegado al
 * borde no desplaza la pantalla; un píxel solo alcanzable a través
 * de un módulo queda conocido pero sin celda (a decidir si eso debe
 * contar como posición física separada). */
static void recompute_coords(tacmag_master_t *master)
{
    unsigned queue[TACMAG_MASTER_MAX_NODES];
    unsigned head = 0, tail = 0, i;
    tacmag_master_node_t *self = find_mut(master, master->id);
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++)
        master->nodes[i].has_coord = false;
    if (!self)
        return;
    self->has_coord = true;
    self->x = 0;
    self->y = 0;
    queue[tail++] = (unsigned)(self - master->nodes);
    while (head < tail) {
        tacmag_master_node_t *node = &master->nodes[queue[head++]];
        unsigned side;
        for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++) {
            tacmag_master_node_t *next;
            if (!node->neighbor_id[side])
                continue;
            next = find_mut(master, node->neighbor_id[side]);
            if (!next || next->has_coord || !is_screen_role(next->role))
                continue;
            next->has_coord = true;
            next->x = (int16_t)(node->x + DX[side]);
            next->y = (int16_t)(node->y + DY[side]);
            queue[tail++] = (unsigned)(next - master->nodes);
        }
    }
}

void tacmag_master_shape(const tacmag_master_t *master, tacmag_shape_t *out)
{
    /* La tabla es mutable en la práctica (coordenadas derivadas);
     * el const de la API protege al llamante, no al cálculo. */
    tacmag_master_t *m = (tacmag_master_t *)master;
    unsigned i;
    int16_t min_x = 0, min_y = 0, max_x = 0, max_y = 0;
    bool first = true;
    recompute_coords(m);
    memset(out, 0, sizeof(*out));
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        const tacmag_master_node_t *node = &master->nodes[i];
        if (!node->used)
            continue;
        if (node->role == TACMAG_NODE_ROLE_BATTERY)
            out->batteries++;
        else if (node->role == TACMAG_NODE_ROLE_SOUND)
            out->sound_modules++;
        else if (node->role == TACMAG_NODE_ROLE_RADIO)
            out->radio_modules++;
        if (!is_screen_role(node->role))
            continue;
        out->known_pixels++;
        if (!node->has_coord)
            continue;
        out->count++;
        if (first || node->x < min_x) min_x = node->x;
        if (first || node->y < min_y) min_y = node->y;
        if (first || node->x > max_x) max_x = node->x;
        if (first || node->y > max_y) max_y = node->y;
        first = false;
    }
    if (out->count) {
        out->min_x = min_x;
        out->min_y = min_y;
        out->width = (uint16_t)(max_x - min_x + 1);
        out->height = (uint16_t)(max_y - min_y + 1);
        out->is_rectangle =
            out->count == (uint16_t)(out->width * out->height);
    }
}

int tacmag_master_region_index(const tacmag_master_t *master,
                               const tacmag_master_node_t *pixel,
                               int region_x, int region_y,
                               int region_w, int region_h)
{
    tacmag_shape_t shape;
    int local_x, local_y;
    if (!pixel || !pixel->has_coord)
        return -1;
    tacmag_master_shape(master, &shape);
    if (shape.width < region_w || shape.height < region_h)
        return -1;
    local_x = pixel->x - shape.min_x - region_x;
    local_y = pixel->y - shape.min_y - region_y;
    if (local_x < 0 || local_x >= region_w ||
        local_y < 0 || local_y >= region_h)
        return -1;
    return local_y * region_w + local_x;
}

int tacmag_master_power_level(const tacmag_master_t *master)
{
    unsigned i, count = 0;
    unsigned sum = 0;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        const tacmag_master_node_t *node = &master->nodes[i];
        if (node->used && node->role == TACMAG_NODE_ROLE_BATTERY &&
            node->battery_pct <= 100u) {
            sum += node->battery_pct;
            count++;
        }
    }
    return count ? (int)(sum / count) : -1;
}

bool tacmag_master_has_capability(const tacmag_master_t *master,
                                  uint16_t capability)
{
    unsigned i;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        if (master->nodes[i].used &&
            (master->nodes[i].capabilities & capability))
            return true;
    }
    return false;
}

bool tacmag_master_is_coordinator(const tacmag_master_t *master)
{
    return master->coordinator_id == master->id;
}

/* Cada nuevo HELLO puede cambiar el camino de subida aunque gane el
 * mismo maestro. Al expirar el ganador se elige entre los aún vivos. */
static void elect(tacmag_master_t *master, uint32_t now)
{
    uint32_t winner = master->id;
    uint8_t uplink = 0;
    unsigned i;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        const tacmag_master_node_t *n = &master->nodes[i];
        if (n->used && n->role == TACMAG_NODE_ROLE_MASTER && n->id < winner &&
            now - n->last_announcement_ms < 4500u) {
            winner = n->id;
            uplink = (uint8_t)(1u << n->announcement_side);
        }
    }
    master->uplink_mask = uplink;
    if (winner == master->coordinator_id)
        return;

    master->coordinator_id = winner;
    master->display_enabled = false; master->display_phase = 0;
    memset(&master->display_receiver,0,sizeof(master->display_receiver));
    master->ack_pending = false;
    master->order_count = master->order_head = master->order_tail = 0;
    master->report_mask = TACMAG_MASTER_ALL_SIDES_MASK;
    master->last_refresh_ms = now;
    master->shape_dirty = true;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        master->nodes[i].last_order_valid = false;
        master->nodes[i].touch_pressed = false;
    }
    /* Apagar la escena anterior aquí, antes de la primera orden del
     * ganador. Destruir Lua al final del ciclo no debe borrar esa orden. */
    if (master->hal.local_light)
        master->hal.local_light(master->hal.ctx, TACMAG_MSG_OFF, NULL, 0);
}

/* Distancia mínima a cada píxel por enlaces recíprocos. Solo los
 * píxeles sirven de tránsito. Una isla sin el maestro no aporta energía. */
static unsigned usb_route_ma(const tacmag_master_t *master, unsigned source)
{
    uint8_t distance[TACMAG_MASTER_MAX_NODES], queue[TACMAG_MASTER_MAX_NODES];
    unsigned head = 0, tail = 0, hops = 0, limit;
    bool reachable = false;
    _Static_assert(TACMAG_MASTER_MAX_NODES <= UINT8_MAX, "USB BFS index");
    memset(distance, UINT8_MAX, sizeof(distance));
    distance[source] = 0;
    queue[tail++] = (uint8_t)source;
    while (head < tail) {
        unsigned i = queue[head++];
        const tacmag_master_node_t *node = &master->nodes[i];
        if (node->id == master->id)
            reachable = true;
        hops = distance[i]; /* BFS en orden de distancia creciente */
        for (unsigned side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++) {
            if (!node->neighbor_id[side])
                continue;
            const tacmag_master_node_t *next =
                tacmag_master_find(master, node->neighbor_id[side]);
            if (!next || !is_screen_role(next->role) ||
                next->neighbor_id[(side + 2u) % 4u] != node->id)
                continue;
            unsigned j = (unsigned)(next - master->nodes);
            if (distance[j] == UINT8_MAX) {
                distance[j] = (uint8_t)(hops + 1u);
                queue[tail++] = (uint8_t)j;
            }
        }
    }
    if (!reachable)
        return 0;
    /* Hipótesis de docs/actual/usb.md. Toda la carga al extremo,
     * 800 mV de margen, 200 mΩ de entrada y 225 mΩ por salto. */
    limit = 800000u / (200u + 225u * hops);
    if (limit > 500u)
        limit = 500u;
    return limit < master->nodes[source].usb_budget_ma ?
           limit : master->nodes[source].usb_budget_ma;
}

/* Presupuesto neto estimado de una sola fuente.
 * Supuesto del simulador: 2 mA en reposo y 38 mA a blanco. */
static uint8_t compute_brightness_limit(tacmag_master_t *master)
{
    tacmag_shape_t shape;
    unsigned batteries, pixels, limit;
    int level;
    unsigned i, budget = 0;
    uint32_t now = now_of(master);
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        tacmag_master_node_t *n = &master->nodes[i];
        if (n->used && n->role == TACMAG_NODE_ROLE_USB &&
            now - n->last_announcement_ms < TACMAG_POWER_WINDOW_MS && n->usb_budget_ma > budget) {
            unsigned available = usb_route_ma(master, i);
            if (available > budget)
                budget = available;
        }
    }
    master->usb_available_ma = (uint16_t)budget;
    master->usb_powered = master->local_supply || budget > 0;
    if (master->local_supply)
        return 255u;
    tacmag_master_shape(master, &shape);
    batteries = shape.batteries;
    pixels = shape.known_pixels ? shape.known_pixels : 1u;
    if (budget) {
        if (budget <= pixels * 2u) return 0;
        limit = (budget - pixels * 2u) * 255u / (36u * pixels);
        return (uint8_t)(limit > 255u ? 255u : limit);
    }
    if (!batteries)
        return 0;
    limit = 255u;
    if (pixels > batteries * 12u)
        limit = 255u * batteries * 12u / pixels;
    level = tacmag_master_power_level(master);
    if (level >= 0 && level < 25)
        limit = limit * 2u / 3u;
    if (limit < 24u)
        limit = 24u;
    if (limit > 255u)
        limit = 255u;
    return (uint8_t)limit;
}

static void refresh_brightness(tacmag_master_t *master, bool broadcast)
{
    uint8_t limit = compute_brightness_limit(master);
    if (tacmag_master_is_coordinator(master) && limit != master->brightness_limit) {
        master->brightness_limit = limit;
        if (master->hal.on_power)
            master->hal.on_power(master->hal.ctx, limit);
        if (broadcast)
            tacmag_master_broadcast_brightness_limit(master);
    }
}

static void transmit(tacmag_master_t *master, const tacmag_frame_t *frame,
                     uint8_t side_mask)
{
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t len = 0;
    unsigned side;
    if (tacmag_encode(frame, wire, sizeof(wire), &len) != TACMAG_OK)
        return;
    for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++) {
        if (side_mask & (uint8_t)(1u << side))
            master->hal.tx(master->hal.ctx, (tacmag_side_t)side, wire, len);
    }
    /* Igual que en el esclavo, el tráfico de paso no sustituye un
     * reintento pendiente, en particular el de un toque propio. */
    if ((frame->flags & TACMAG_FLAG_ACK_REQUESTED) &&
        (!master->ack_pending || frame->src == master->id)) {
        memcpy(master->ack_wire, wire, len);
        master->ack_wire_len = len;
        master->ack_seq = frame->seq;
        master->ack_origin = frame->src;
        master->ack_side_mask = side_mask;
        master->ack_retries_left = TACMAG_MASTER_ACK_MAX_RETRIES;
        master->ack_deadline_ms = now_of(master) +
                                  TACMAG_MASTER_ACK_TIMEOUT_MS;
        master->ack_pending = true;
    }
}

static void send_frame(tacmag_master_t *master, uint8_t type, uint32_t dst,
                       uint8_t ttl, uint8_t flags,
                       const uint8_t *payload, uint8_t payload_len,
                       uint8_t side_mask)
{
    tacmag_frame_t frame;
    memset(&frame, 0, sizeof(frame));
    frame.flags = flags;
    frame.type = type;
    frame.src = master->id;
    frame.dst = dst;
    frame.seq = master->next_seq++;
    frame.ttl = ttl;
    frame.payload_len = payload_len;
    if (payload_len)
        memcpy(frame.payload, payload, payload_len);
    transmit(master, &frame, side_mask);
}

static void send_link_ack(tacmag_master_t *master, tacmag_side_t side,
                          const tacmag_frame_t *acked)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_ack(payload, acked->seq, acked->src);
    send_frame(master, TACMAG_MSG_ACK, acked->src,
               TACMAG_TTL_LINK_LOCAL, TACMAG_FLAG_IS_ACK,
               payload, (uint8_t)len, (uint8_t)(1u << side));
}

/* Ruta BFS en el grafo físico (incluye módulos, que reenvían).
 * Devuelve el número de saltos y rellena sides[] con el lado de
 * salida de cada salto, o -1 si no hay ruta conocida. */
static int route_path(tacmag_master_t *master, uint32_t dst,
                      uint8_t *sides, int max_sides)
{
    unsigned queue[TACMAG_MASTER_MAX_NODES];
    int prev[TACMAG_MASTER_MAX_NODES];
    int8_t prev_side[TACMAG_MASTER_MAX_NODES];
    bool visited[TACMAG_MASTER_MAX_NODES];
    unsigned head = 0, tail = 0, i;
    tacmag_master_node_t *self = find_mut(master, master->id);
    if (!self)
        return -1;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        visited[i] = false;
        prev[i] = -1;
        prev_side[i] = -1;
    }
    i = (unsigned)(self - master->nodes);
    visited[i] = true;
    queue[tail++] = i;
    while (head < tail) {
        unsigned cur = queue[head++];
        tacmag_master_node_t *node = &master->nodes[cur];
        unsigned side;
        if (node->id == dst && cur != i) {
            /* Reconstruir el camino maestro -> dst. */
            uint8_t rev[TACMAG_MASTER_MAX_NODES];
            int hops = 0, at = (int)cur, k;
            while (at >= 0 && master->nodes[at].id != master->id) {
                if (hops >= (int)sizeof(rev))
                    return -1;
                rev[hops++] = (uint8_t)prev_side[at];
                at = prev[at];
            }
            if (hops > max_sides)
                return -1;
            for (k = 0; k < hops; k++)
                sides[k] = rev[hops - 1 - k];
            return hops;
        }
        for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++) {
            tacmag_master_node_t *next;
            unsigned next_i;
            if (!node->neighbor_id[side])
                continue;
            next = find_mut(master, node->neighbor_id[side]);
            if (!next)
                continue;
            next_i = (unsigned)(next - master->nodes);
            if (visited[next_i])
                continue;
            visited[next_i] = true;
            prev[next_i] = (int)cur;
            prev_side[next_i] = (int8_t)side;
            queue[tail++] = next_i;
        }
    }
    return -1;
}

static uint8_t clamp_brightness(tacmag_master_t *master, uint8_t brightness)
{
    return brightness > master->brightness_limit
               ? master->brightness_limit
               : brightness;
}

/* Despacha una orden ya encolada: ruta por origen BFS adjunta. */
static void dispatch_order(tacmag_master_t *master,
                           const tacmag_master_order_t *order)
{
    /* Encaminamiento por origen: la orden lleva tras su payload el
     * camino BFS [saltos][lados empaquetados a 2 bits] y cada
     * esclavo consume su salto. Sin esto, cada orden inundaba la
     * malla entera (medido: ~45 transmisiones por orden en 5x5) y
     * un panel de letras era inviable a 19200. Sin ruta conocida se
     * inunda como antes (dedup/TTL acotan). El primer salto lo
     * hacemos nosotros: la ruta adjunta empieza en el segundo. */
    uint8_t sides[TACMAG_TTL_DEFAULT];
    uint8_t routed[TACMAG_MAX_PAYLOAD];
    int hops = route_path(master, order->dst, sides, TACMAG_TTL_DEFAULT);
    uint32_t now = now_of(master);
    if (hops > 0 &&
        order->payload_len + 1 + (hops + 3) / 4 <= (int)TACMAG_MAX_PAYLOAD) {
        int k;
        memcpy(routed, order->payload, order->payload_len);
        routed[order->payload_len] = (uint8_t)(hops - 1);
        memset(routed + order->payload_len + 1, 0,
               (size_t)((hops + 3) / 4));
        for (k = 1; k < hops; k++)
            routed[order->payload_len + 1 + (k - 1) / 4] |=
                (uint8_t)(sides[k] << (2 * ((k - 1) % 4)));
        send_frame(master, order->type, order->dst, TACMAG_TTL_DEFAULT,
                   TACMAG_FLAG_ACK_REQUESTED, routed,
                   (uint8_t)(order->payload_len + 1 + (hops + 3) / 4),
                   (uint8_t)(1u << sides[0]));
        master->order_last_dispatch_ms[sides[0]] = now;
    } else {
        unsigned side;
        send_frame(master, order->type, order->dst, TACMAG_TTL_DEFAULT,
                   TACMAG_FLAG_ACK_REQUESTED, order->payload,
                   order->payload_len, TACMAG_MASTER_ALL_SIDES_MASK);
        for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++)
            master->order_last_dispatch_ms[side] = now;
    }
    master->stat_orders++;
}

/* Lado de salida de una orden encolada, o -1 si inundaría. */
static int order_first_side(tacmag_master_t *master, uint32_t dst)
{
    uint8_t sides[TACMAG_TTL_DEFAULT];
    int hops = route_path(master, dst, sides, TACMAG_TTL_DEFAULT);
    return hops > 0 ? sides[0] : -1;
}

/* Despacha las órdenes cuyo lado de salida ya cumplió el ritmo.
 * Escanea en orden FIFO y salta las que esperan a otro lado: dos
 * órdenes al mismo píxel salen por el mismo lado y conservan orden. */
static void pump_order_queue(tacmag_master_t *master)
{
    uint32_t now = now_of(master);
    unsigned scanned = 0;
    while (master->order_count > 0 &&
           scanned < master->order_count + TACMAG_MASTER_ORDER_QUEUE) {
        tacmag_master_order_t *order =
            &master->order_queue[master->order_head];
        int side = order_first_side(master, order->dst);
        bool ready;
        scanned++;
        if (side >= 0) {
            ready = now - master->order_last_dispatch_ms[side] >=
                    TACMAG_MASTER_ORDER_PACE_MS;
        } else {
            unsigned k;
            ready = true;
            for (k = 0; k < TACMAG_MASTER_SIDE_COUNT; k++)
                if (now - master->order_last_dispatch_ms[k] <
                    TACMAG_MASTER_ORDER_PACE_MS)
                    ready = false;
        }
        if (!ready) {
            /* Rotar al final para probar la siguiente. */
            tacmag_master_order_t tmp = *order;
            master->order_head =
                (master->order_head + 1) % TACMAG_MASTER_ORDER_QUEUE;
            master->order_queue[master->order_tail] = tmp;
            master->order_tail =
                (master->order_tail + 1) % TACMAG_MASTER_ORDER_QUEUE;
            if (scanned >= master->order_count)
                break;
            continue;
        }
        {
            tacmag_master_order_t tmp = *order;
            master->order_head =
                (master->order_head + 1) % TACMAG_MASTER_ORDER_QUEUE;
            master->order_count--;
            dispatch_order(master, &tmp);
        }
    }
}

static bool send_order(tacmag_master_t *master, uint8_t type, uint32_t dst,
                       const uint8_t *payload, uint8_t payload_len)
{
    const tacmag_master_node_t *node;
    tacmag_master_order_t *order;
    if (!tacmag_master_is_coordinator(master)) return false;
    if (master->display_enabled) {
        unsigned i;
        master->display_enabled=false; master->display_phase=0;
        for(i=0;i<TACMAG_MASTER_MAX_NODES;i++) master->nodes[i].last_order_valid=false;
    }
    if (dst == master->id) {
        if (master->hal.local_light)
            master->hal.local_light(master->hal.ctx, type, payload,
                                    payload_len);
        master->stat_orders++;
        return true;
    }
    node = tacmag_master_find(master, dst);
    if (!node || !is_screen_role(node->role))
        return false;
    {
        tacmag_master_node_t *mut = find_mut(master, dst);
        uint32_t now = now_of(master);
        if (mut && mut->last_order_valid &&
            mut->last_order_type == type &&
            mut->last_order_len == payload_len &&
            (payload_len == 0 ||
             memcmp(mut->last_order_payload, payload, payload_len) == 0) &&
            now - mut->last_order_ms < 2000u) {
            master->stat_orders_skipped++;
            return true;
        }
        if (mut) {
            mut->last_order_valid = true;
            mut->last_order_type = type;
            mut->last_order_len = payload_len;
            if (payload_len)
                memcpy(mut->last_order_payload, payload, payload_len);
            mut->last_order_ms = now;
        }
    }
    {
        /* Fusión por destino: si ya hay una orden encolada para este
         * píxel, la nueva la sustituye en su sitio. Sin esto, un
         * re-render periódico de animación acumula órdenes viejas
         * que se aplican tarde y la imagen va con retraso. */
        unsigned k;
        for (k = 0; k < master->order_count; k++) {
            tacmag_master_order_t *queued =
                &master->order_queue[(master->order_head + k) %
                                     TACMAG_MASTER_ORDER_QUEUE];
            if (queued->dst == dst) {
                queued->type = type;
                queued->payload_len = payload_len;
                if (payload_len)
                    memcpy(queued->payload, payload, payload_len);
                master->stat_orders_coalesced++;
                pump_order_queue(master);
                return true;
            }
        }
    }
    if (master->order_count >= TACMAG_MASTER_ORDER_QUEUE) {
        master->stat_orders_dropped++;
        return false;
    }
    order = &master->order_queue[master->order_tail];
    order->type = type;
    order->dst = dst;
    order->payload_len = payload_len;
    if (payload_len)
        memcpy(order->payload, payload, payload_len);
    master->order_tail =
        (master->order_tail + 1) % TACMAG_MASTER_ORDER_QUEUE;
    master->order_count++;
    pump_order_queue(master);
    return true;
}

/* Las órdenes de fotograma se difunden sin ACK por salto; la
 * siguiente imagen completa recupera pérdidas. No se toca el límite
 * de corriente. Configurar el mapa cuesta tráfico solo al cambiar IDs. */
enum { DISPLAY_IDLE, DISPLAY_MAP, DISPLAY_MAP_WAIT, DISPLAY_DATA,
       DISPLAY_PRESENT_WAIT, DISPLAY_PRESENT_GAP };
static void display_broadcast(tacmag_master_t *m,uint8_t type,
                              const uint8_t *p,uint8_t len)
{
    send_frame(m,type,TACMAG_ID_BROADCAST,TACMAG_TTL_DEFAULT,0,p,len,
               TACMAG_MASTER_ALL_SIDES_MASK);
}
static uint8_t display_send_map(tacmag_master_t *m,uint8_t first)
{
    uint8_t p[TACMAG_MAX_PAYLOAD],n=0;
    unsigned i;
    p[0]=(uint8_t)m->display_epoch;p[1]=(uint8_t)(m->display_epoch>>8);p[2]=first;
    while ((unsigned)first+n<m->display_count && n<11) {
        uint32_t id=m->display_ids[first+n];
        for(i=0;i<4;i++) p[3+4*n+i]=(uint8_t)(id>>(8*i));
        n++;
    }
    display_broadcast(m,TACMAG_MSG_FRAME_MAP,p,(uint8_t)(3+4*n));
    return (uint8_t)(first+n);
}
static void display_tick(tacmag_master_t *m,uint32_t now)
{
    uint8_t p[TACMAG_MAX_PAYLOAD],len,n;
    unsigned i;
    if (!m->display_enabled || (int32_t)(now-m->display_next_ms)<0) return;
    switch(m->display_phase) {
    case DISPLAY_IDLE:
        /* Un cartel fijo también se recupera de una trama perdida.
         * No reusar el buffer si han cambiado los IDs del panel. */
        if(m->display_have_frame && now-m->display_last_present_ms>=2000u) {
            unsigned k=0;
            for(i=0;i<TACMAG_MASTER_MAX_NODES;i++)
                if(m->nodes[i].used && m->nodes[i].has_coord && is_screen_role(m->nodes[i].role)) {
                    if(k>=m->display_count || m->display_ids[k++]!=m->nodes[i].id) {
                        m->display_enabled=false;return;
                    }
                }
            if(k!=m->display_count){m->display_enabled=false;return;}
            m->display_refresh_index=display_send_map(m,m->display_refresh_index);
            if(m->display_refresh_index>=m->display_count) m->display_refresh_index=0;
            m->display_refresh_ms=now;
            m->display_frame++;m->display_index=0;m->display_phase=DISPLAY_DATA;
            m->display_next_ms=now+90u;
        }
        return;
    case DISPLAY_MAP:
        m->display_index=display_send_map(m,m->display_index);
        if(m->display_index>=m->display_count) {
            m->display_index=0;
            if(++m->display_round>=2) {
                m->display_phase=DISPLAY_MAP_WAIT;
                m->display_next_ms=now+300u;return;
            }
        }
        m->display_next_ms=now+140u;return;
    case DISPLAY_MAP_WAIT:
        m->display_phase=DISPLAY_IDLE;
        m->display_refresh_ms=now;return;
    case DISPLAY_DATA:
        n=tacmag_display_encode(p,m->display_epoch,m->display_frame,m->display_index,
              (uint8_t)(m->display_count-m->display_index),clamp_brightness(m,m->display_brightness),
              (const uint8_t (*)[3])m->display_rgb,&len);
        if(!n){m->display_phase=DISPLAY_IDLE;return;}
        display_broadcast(m,TACMAG_MSG_FRAME_DATA,p,len);
        m->display_index=(uint8_t)(m->display_index+n);
        if(m->display_index>=m->display_count) {
            m->display_phase=DISPLAY_PRESENT_WAIT;
            m->display_next_ms=now+120u;
        } else m->display_next_ms=now+90u;
        return;
    case DISPLAY_PRESENT_WAIT:
        p[0]=(uint8_t)m->display_epoch;p[1]=(uint8_t)(m->display_epoch>>8);
        p[2]=(uint8_t)m->display_frame;p[3]=(uint8_t)(m->display_frame>>8);
        display_broadcast(m,TACMAG_MSG_FRAME_PRESENT,p,4);
        for(i=0;i<m->display_count;i++) if(m->display_ids[i]==m->id) {
            memcpy(p,m->display_rgb[i],3);
            p[3]=clamp_brightness(m,m->display_brightness);
            if(m->hal.local_light) m->hal.local_light(m->hal.ctx,TACMAG_MSG_LIGHT,p,4);
            break;
        }
        m->display_last_present_ms=now;m->display_have_frame=true;
        m->display_phase=DISPLAY_PRESENT_GAP;m->display_next_ms=now+80u;return;
    case DISPLAY_PRESENT_GAP:
        m->display_phase=DISPLAY_IDLE;
        /* Reanunciar un trozo del mapa cada dos segundos, sin detener
         * la animación varios segundos al reconectar el mismo ID. */
        if(now-m->display_refresh_ms>=2000u) {
            m->display_refresh_index=display_send_map(m,m->display_refresh_index);
            if(m->display_refresh_index>=m->display_count) m->display_refresh_index=0;
            m->display_refresh_ms=now;m->display_next_ms=now+90u;
        }
        return;
    default:return;
    }
}
bool tacmag_master_present(tacmag_master_t *m,
                           const uint8_t rgb[][3],uint8_t brightness)
{
    uint32_t ids[TACMAG_DISPLAY_SLOTS];unsigned indexes[TACMAG_DISPLAY_SLOTS];
    unsigned i,n=0;uint32_t now=now_of(m);
    if(!tacmag_master_is_coordinator(m)) return false;
    for(i=0;i<TACMAG_MASTER_MAX_NODES;i++)
        if(m->nodes[i].used && m->nodes[i].has_coord && is_screen_role(m->nodes[i].role)) {
            if(n>=TACMAG_DISPLAY_SLOTS) return false;
            ids[n]=m->nodes[i].id;indexes[n++]=i;
        }
    if(!n) return false;
    if(!m->display_enabled || n!=m->display_count ||
       memcmp(ids,m->display_ids,n*sizeof(ids[0]))) {
        m->display_enabled=true;m->display_have_frame=false;m->display_count=(uint8_t)n;
        memcpy(m->display_ids,ids,n*sizeof(ids[0]));
        m->display_epoch=m->next_seq;
        m->display_index=m->display_round=m->display_refresh_index=0;
        m->display_phase=DISPLAY_MAP;m->display_next_ms=now;
        /* Evitar que órdenes anteriores reaparezcan tras el fotograma. */
        m->order_count=m->order_head=m->order_tail=0;
        m->ack_pending=false;
        for(i=0;i<TACMAG_MASTER_MAX_NODES;i++) m->nodes[i].last_order_valid=false;
        display_tick(m,now);
        return false;
    }
    if(m->display_phase!=DISPLAY_IDLE || (int32_t)(now-m->display_next_ms)<0)
        return false;
    for(i=0;i<n;i++) memcpy(m->display_rgb[i],rgb[indexes[i]],3);
    m->display_frame++;
    m->display_brightness=clamp_brightness(m,brightness);
    m->display_phase=DISPLAY_DATA;m->display_index=0;m->display_next_ms=now;
    display_tick(m,now);
    return true;
}

bool tacmag_master_light(tacmag_master_t *master, uint32_t dst,
                         uint8_t r, uint8_t g, uint8_t b, uint8_t brightness)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_light(payload, r, g, b,
                                      clamp_brightness(master, brightness));
    return send_order(master, TACMAG_MSG_LIGHT, dst, payload, (uint8_t)len);
}

bool tacmag_master_blink(tacmag_master_t *master, uint32_t dst,
                         uint8_t r, uint8_t g, uint8_t b, uint8_t brightness,
                         uint16_t period_ms, uint16_t phase_ms, bool breathe)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_timed(payload, r, g, b,
                                      clamp_brightness(master, brightness),
                                      period_ms, phase_ms);
    return send_order(master, breathe ? TACMAG_MSG_BREATHE : TACMAG_MSG_BLINK,
                      dst, payload, (uint8_t)len);
}

bool tacmag_master_pattern(tacmag_master_t *master, uint32_t dst,
                           uint8_t pattern, uint8_t brightness)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_pattern(payload, pattern,
                                        clamp_brightness(master, brightness));
    return send_order(master, TACMAG_MSG_PATTERN, dst, payload, (uint8_t)len);
}

bool tacmag_master_off(tacmag_master_t *master, uint32_t dst)
{
    return send_order(master, TACMAG_MSG_OFF, dst, NULL, 0);
}

void tacmag_master_all_off(tacmag_master_t *master)
{
    unsigned i;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        if (master->nodes[i].used && is_screen_role(master->nodes[i].role))
            tacmag_master_off(master, master->nodes[i].id);
    }
}

void tacmag_master_broadcast_brightness_limit(tacmag_master_t *master)
{
    if (!tacmag_master_is_coordinator(master)) return;
    send_frame(master, TACMAG_MSG_BRIGHTNESS_LIMIT, TACMAG_ID_BROADCAST,
               TACMAG_TTL_DEFAULT, 0, &master->brightness_limit, 1u,
               TACMAG_MASTER_ALL_SIDES_MASK);
}

static void send_hello(tacmag_master_t *master)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_hello(payload, TACMAG_ROLE_MASTER, 0, 2, 0);
    /* Anuncio del coordinador reenviado: cada esclavo aprende el
     * maestro y su lado padre (mayor TTL = más cerca) aunque esté
     * a varios saltos; el flag FORWARDED evita confundirlo con un
     * vecino físico. */
    send_frame(master, TACMAG_MSG_HELLO, TACMAG_ID_BROADCAST,
               TACMAG_TTL_DEFAULT, 0, payload, (uint8_t)len,
               TACMAG_MASTER_ALL_SIDES_MASK);
    master->last_hello_ms = now_of(master);
}

static void notify_capability(tacmag_master_t *master,
                              const tacmag_master_node_t *node, bool present)
{
    const char *name = NULL;
    if (!master->hal.on_capability || !tacmag_master_is_coordinator(master))
        return;
    if (node->capabilities & TACMAG_CAP_SOUND)
        name = "sound";
    else if (node->capabilities & TACMAG_CAP_RADIO)
        name = "radio";
    else if (node->role == TACMAG_NODE_ROLE_BATTERY)
        name = "battery";
    if (name)
        master->hal.on_capability(master->hal.ctx, name, present, node->id);
}

static uint32_t payload_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void report_edge(tacmag_master_t *m, tacmag_side_t side,
                        uint32_t neighbor, bool connected)
{
    uint8_t payload[6];
    size_t len;
    if (tacmag_master_is_coordinator(m) || !neighbor ||
        neighbor == m->coordinator_id)
        return;
    len = tacmag_payload_neighbor(payload, (uint8_t)side, connected, neighbor);
    send_frame(m, TACMAG_MSG_NEIGHBOR, m->coordinator_id, TACMAG_TTL_DEFAULT,
               TACMAG_FLAG_ACK_REQUESTED, payload, (uint8_t)len, m->uplink_mask);
}

static void direct_neighbor(tacmag_master_t *m, tacmag_side_t side, uint32_t id)
{
    uint32_t old = m->direct_id[side];
    if (old && old != id) {
        set_edge(m, m->id, side, old, false);
        report_edge(m, side, old, false);
    }
    if (id) {
        set_edge(m, m->id, side, id, true);
        m->direct_last_seen_ms[side] = now_of(m);
        if (old != id)
            m->report_mask |= (uint8_t)(1u << side);
    }
    m->direct_id[side] = id;
}

static void send_local_touch(tacmag_master_t *m, bool pressed, uint16_t held,
                             bool repeat)
{
    uint8_t payload[3];
    size_t len = tacmag_payload_touch(payload, pressed, held, m->touch_boot_epoch);
    send_frame(m, TACMAG_MSG_TOUCH, m->coordinator_id, TACMAG_TTL_DEFAULT,
               repeat ? 0 : TACMAG_FLAG_ACK_REQUESTED, payload, (uint8_t)len,
               m->uplink_mask);
}

static void secondary_tick(tacmag_master_t *m, uint32_t now)
{
    const tacmag_master_node_t *self = tacmag_master_find(m, m->id);
    unsigned side;
    if (self && self->touch_pressed &&
        now - m->touch_since_ms <= TACMAG_TOUCH_REPEAT_WINDOW_MS &&
        now - m->last_touch_repeat_ms >= TACMAG_TOUCH_REPEAT_MS) {
        m->last_touch_repeat_ms = now;
        send_local_touch(m, true, (uint16_t)(now - m->touch_since_ms), true);
    }
    /* Una arista al este/sur puede depender exclusivamente de este
     * extremo. Anunciar también las demás permite reconstruir la forma
     * al cambiar el ganador. Dosificar para no pisar el ACK de un toque. */
    if (now - m->last_refresh_ms >= 5000u) {
        m->last_refresh_ms = now;
        m->report_mask = TACMAG_MASTER_ALL_SIDES_MASK;
    }
    if (!m->report_mask || m->ack_pending || now - m->last_report_ms < 100u)
        return;
    for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++) {
        if (!(m->report_mask & (1u << side)))
            continue;
        m->report_mask &= (uint8_t)~(1u << side);
        if (m->direct_id[side] && m->direct_id[side] != m->coordinator_id) {
            report_edge(m, (tacmag_side_t)side, m->direct_id[side], true);
            m->last_report_ms = now;
            break;
        }
    }
}

/* Solo órdenes del ganador. La ruta empaquetada no forma parte del
 * payload del LED. Al reenviar hay que consumir exactamente un salto. */
static void relay_frame(tacmag_master_t *m, tacmag_side_t in, tacmag_frame_t *f)
{
    bool secondary = !tacmag_master_is_coordinator(m);
    bool broadcast = f->dst == TACMAG_ID_BROADCAST;
    uint8_t mask = (uint8_t)(TACMAG_MASTER_ALL_SIDES_MASK & ~(1u << in));
    int base = tacmag_light_payload_base(f->type);
    if (f->type >= TACMAG_MSG_FRAME_MAP && f->type <= TACMAG_MSG_FRAME_PRESENT) {
        uint8_t rgba[4];
        if (!secondary || f->src != m->coordinator_id || !broadcast) return;
        if(tacmag_display_receive(&m->display_receiver,m->id,f,now_of(m),rgba) &&
           m->hal.local_light)
            m->hal.local_light(m->hal.ctx,TACMAG_MSG_LIGHT,rgba,4);
    } else if (base >= 0) {
        int next;
        if (!secondary || f->src != m->coordinator_id || f->payload_len < base)
            return;
        if (broadcast || f->dst == m->id) {
            if (f->type == TACMAG_MSG_BRIGHTNESS_LIMIT) {
                if (!tacmag_accept_power(&m->brightness_order, f, now_of(m)))
                    return;
                m->brightness_limit = f->payload[0];
            } else if (m->hal.local_light) {
                tacmag_display_ordinary(&m->display_receiver,f,now_of(m));
                m->hal.local_light(m->hal.ctx, f->type, f->payload, (uint8_t)base);
            }
        }
        next = tacmag_consume_source_route(f);
        if (next >= 0 && next != (int)in && m->direct_id[next])
            mask = (uint8_t)(1u << next);
    } else if (f->type == TACMAG_MSG_TOUCH || f->type == TACMAG_MSG_NEIGHBOR ||
               f->type == TACMAG_MSG_POWER) {
        if (!secondary || (!broadcast && f->dst != m->coordinator_id))
            return;
        if (mask & m->uplink_mask)
            mask = m->uplink_mask;
    } else if (f->type != TACMAG_MSG_HELLO &&
               !(f->type >= TACMAG_MSG_FILE_BEGIN && f->type <= TACMAG_MSG_FILE_RESULT)) {
        return;
    }
    if (f->dst == m->id || f->ttl <= 1)
        return;
    f->ttl--;
    f->flags |= TACMAG_FLAG_FORWARDED;
    transmit(m, f, mask);
}

/* true permite pasar la trama al reenvío. */
static bool handle_frame(tacmag_master_t *master, tacmag_side_t side,
                         tacmag_frame_t *frame)
{
    bool created;
    tacmag_master_node_t *src;
    if (frame->src == 0 || frame->src == master->id || frame->ttl == 0)
        return false;
    if (frame->type == TACMAG_MSG_ACK &&
        !find_mut(master, frame->src)) {
        /* ACK de un vecino aún no descubierto: confirma el pendiente
         * sin inventar un píxel en el grafo. */
        if (master->ack_pending && frame->payload_len >= 6 &&
            (uint16_t)(frame->payload[0] | (frame->payload[1] << 8)) ==
                master->ack_seq &&
            payload_u32(frame->payload + 2) == master->ack_origin)
            master->ack_pending = false;
        return false;
    }
    src = ensure_node(master, frame->src, &created);
    if (!src)
        return true;
    /* ACK salto a salto al vecino físico que nos la entregó, vaya
     * dirigida a nosotros o reenviada: sin esto, el primer salto de
     * un toque lejano reintentaba en vano y el resto no reintentaba
     * nunca. El payload identifica (secuencia, origen) confirmado. */
    if (frame->flags & TACMAG_FLAG_ACK_REQUESTED)
        send_link_ack(master, side, frame);

    /* Antes de renovar el presupuesto o la arista. Incluso un anuncio
     * de 0 mA debe impedir que una copia anterior reactive la fuente. */
    if (frame->type == TACMAG_MSG_HELLO && frame->payload_len >= 4 &&
        frame->payload[0] == TACMAG_NODE_ROLE_USB &&
        !tacmag_accept_power(&src->usb_order, frame, now_of(master)))
        return false;
    src->last_seen_ms = now_of(master);

    if (frame->type == TACMAG_MSG_ACK) {
        /* El esclavo suprime el HEARTBEAT de este lado al emitir un ACK.
         * Un ACK local válido de un vecino ya identificado también prueba
         * que el enlace sigue vivo. Nunca inventa ni sustituye aristas. */
        if (frame->ttl == TACMAG_TTL_LINK_LOCAL &&
            (frame->flags & TACMAG_FLAG_IS_ACK) &&
            !(frame->flags & TACMAG_FLAG_FORWARDED) &&
            frame->payload_len >= 6 && master->direct_id[side] == frame->src)
            master->direct_last_seen_ms[side] = now_of(master);
        if (master->ack_pending && frame->payload_len >= 6 &&
            (uint16_t)(frame->payload[0] | (frame->payload[1] << 8)) ==
                master->ack_seq &&
            payload_u32(frame->payload + 2) == master->ack_origin)
            master->ack_pending = false;
        return false;
    }

    if (frame->type >= TACMAG_MSG_FILE_BEGIN && frame->type < TACMAG_MSG_FILE_RESULT) {
        if (master->file_request && frame->dst == master->id &&
            src->role == TACMAG_NODE_ROLE_USB && tacmag_master_is_coordinator(master)) {
            uint8_t payload[TACMAG_MAX_PAYLOAD];
            uint8_t len = master->file_request(master->file_ctx, frame, now_of(master), payload);
            if (len && len <= TACMAG_MAX_PAYLOAD)
                send_frame(master, TACMAG_MSG_FILE_RESULT, frame->src, TACMAG_TTL_DEFAULT,
                           TACMAG_FLAG_ACK_REQUESTED, payload, len, (uint8_t)(1u << side));
        }
        return true;
    }
    switch (frame->type) {
    case TACMAG_MSG_HELLO:
        /* Sin flag FORWARDED, el src es el vecino físico por este
         * lado; reenviado, solo aporta el rol del nodo lejano. */
        if (frame->payload_len >= 4) {
            uint8_t role = frame->payload[0];
            bool role_changed = src->role != role;
            uint16_t previous_ma = src->usb_budget_ma;
            src->role = role;
            src->last_announcement_ms = now_of(master);
            src->announcement_side = side;
            if (role == TACMAG_NODE_ROLE_MASTER || frame->src == master->coordinator_id)
                elect(master, src->last_announcement_ms);
            src->usb_budget_ma = role == TACMAG_NODE_ROLE_USB && frame->payload_len >= 9
                ? (uint16_t)(frame->payload[7] | (frame->payload[8] << 8)) : 0;
            src->fw_major = frame->payload[1];
            src->fw_minor = frame->payload[2];
            src->capabilities = default_capabilities(role);
            if (frame->payload_len >= 7) {
                src->capabilities = (uint16_t)(frame->payload[4] |
                                               (frame->payload[5] << 8));
                src->battery_pct = frame->payload[6];
            }
            if (role_changed || created) {
                master->shape_dirty = true;
                notify_capability(master, src, true);
            }
            if (!(frame->flags & TACMAG_FLAG_FORWARDED))
                direct_neighbor(master, side, frame->src);
            if (role_changed || created || previous_ma != src->usb_budget_ma)
                refresh_brightness(master, true);
            break;
        }
        /* fall through */
    case TACMAG_MSG_HEARTBEAT:
        if (!(frame->flags & TACMAG_FLAG_FORWARDED)) {
            direct_neighbor(master, side, frame->src);
        }
        break;
    case TACMAG_MSG_NEIGHBOR:
        if (frame->payload_len >= 6) {
            tacmag_side_t nside = (tacmag_side_t)frame->payload[0];
            bool connected = frame->payload[1] != 0;
            uint32_t neighbor_id = payload_u32(frame->payload + 2);
            if (neighbor_id) {
                tacmag_master_node_t *nb;
                set_edge(master, frame->src, nside, neighbor_id, connected);
                nb = find_mut(master, neighbor_id);
                if (nb && connected)
                    nb->last_seen_ms = now_of(master);
            }
        }
        break;
    case TACMAG_MSG_TOUCH:
        if (!tacmag_master_is_coordinator(master) ||
            (frame->dst && frame->dst != master->id))
            break;
        if (frame->payload_len >= 3) {
            bool pressed = frame->payload[0] != 0;
            uint16_t held_raw = (uint16_t)(frame->payload[1] |
                                           (frame->payload[2] << 8));
            uint16_t held = (uint16_t)(held_raw & 0x0FFFu);
            recompute_coords(master);
            /* Época de arranque: si cambia, el esclavo reinició y
             * su secuencia se resembró; el dedo anterior ya no
             * existe. Tramas de la época anterior que lleguen
             * reordenadas se ignoran por secuencia (abajo). */
            {
                uint8_t epoch = (uint8_t)(held_raw >> 12);
                if (!src->touch_boot_epoch_valid ||
                    epoch != src->touch_boot_epoch) {
                    /* ¿Época nueva o trama vieja de la anterior?
                     * Solo un pulsar nuevo (duración 0) o el primer
                     * contacto estrenan época; una repetición o un
                     * soltar de otra época son restos en vuelo. */
                    if (src->touch_boot_epoch_valid &&
                        !(pressed && held == 0))
                        break;
                    src->touch_boot_epoch = epoch;
                    src->touch_boot_epoch_valid = true;
                    src->last_touch_seq_valid = false;
                    src->touch_pressed = false;
                    src->last_touch_held_ms = 0;
                }
            }
            /* Trama TOUCH vieja reordenada (p. ej. una repetición
             * en vuelo que llega tras el soltar): ignorarla, o
             * resucitaría el dedo ya soltado. */
            if (src->last_touch_seq_valid &&
                (int16_t)(frame->seq - src->last_touch_seq) < 0)
                break;
            src->last_touch_seq = frame->seq;
            src->last_touch_seq_valid = true;
            /* Repetición de señal de vida (pulsado con duración
             * >0): refresca, no es un toque nuevo ni cuenta como
             * tal. Un pulsar nuevo lleva duración 0, así que se
             * distingue aunque el soltar anterior se perdiera
             * (corte, reinicio del esclavo). */
            if (pressed && held > 0 && src->touch_pressed) {
                src->last_touch_refresh_ms = now_of(master);
                src->last_touch_held_ms = held;
                break;
            }
            if (pressed) {
                src->last_touch_refresh_ms = now_of(master);
                src->last_touch_held_ms = held;
            }
            src->touch_pressed = pressed;
            master->stat_touches++;
            if (master->hal.on_touch)
                master->hal.on_touch(master->hal.ctx, src, pressed, held);
        }
        break;
    case TACMAG_MSG_POWER:
        if (frame->payload_len >= 3) {
            src->rail_mv = (uint16_t)(frame->payload[0] |
                                      (frame->payload[1] << 8));
            src->battery_pct = frame->payload[2];
            refresh_brightness(master, true);
        }
        break;
    default:
        break;
    }
    return true;
}

void tacmag_master_init(tacmag_master_t *master,
                        const tacmag_master_hal_t *hal, uint32_t id)
{
    bool created;
    tacmag_master_node_t *self;
    unsigned side;
    memset(master, 0, sizeof(*master));
    master->hal = *hal;
    master->id = id;
    master->coordinator_id = id;
    {
        /* Semilla de secuencia: un maestro reiniciado no debe
         * reutilizar (src,seq) que los esclavos aun deduplican. */
        static uint32_t boot_counter;
        uint32_t h = id * 2654435761u ^ now_of(master) * 40503u ^
                     (++boot_counter) * 0x9E3779B9u;
        master->next_seq = (uint16_t)(h ^ (h >> 16));
    }
    master->touch_boot_epoch = (uint8_t)((master->next_seq >> 8) & 15u);
    /* La alimentación de laboratorio se habilita explícitamente en el arnés. */
    master->local_supply = master->usb_powered = hal->bench_power;
    master->brightness_limit = hal->bench_power ? 255u : 0;
    for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++)
        tacmag_parser_init(&master->parsers[side]);
    tacmag_dedup_init(&master->dedup);
    self = ensure_node(master, id, &created);
    if (self) {
        self->role = TACMAG_NODE_ROLE_MASTER;
        self->capabilities = default_capabilities(TACMAG_NODE_ROLE_MASTER);
        self->last_seen_ms = now_of(master);
    }
    master->shape_dirty = true;
    send_hello(master);
}

void tacmag_master_set_usb_powered(tacmag_master_t *master, bool powered)
{
    master->local_supply = powered;
    refresh_brightness(master, true);
}

void tacmag_master_rx_byte(tacmag_master_t *master, tacmag_side_t side,
                           uint8_t byte)
{
    tacmag_frame_t frame;
    if ((unsigned)side >= TACMAG_MASTER_SIDE_COUNT)
        return;
    if (tacmag_parser_feed(&master->parsers[side], byte, &frame)) {
        bool announce = frame.type == TACMAG_MSG_HELLO && frame.ttl > 1;
        if (!frame.src || frame.src == master->id || !frame.ttl) return;
        /* Deduplicar también los HELLO de alcance global. Los latidos
         * y HELLO de enlace se procesan siempre. Un duplicado se
         * re-ACKa (el ACK anterior pudo perderse) pero no se
         * reprocesa: el toque no cuenta dos veces. */
        if ((announce || frame.type != TACMAG_MSG_HELLO) &&
            frame.type != TACMAG_MSG_HEARTBEAT &&
            frame.type != TACMAG_MSG_ACK &&
            tacmag_dedup_seen_at(&master->dedup, frame.src, frame.seq,
                                 now_of(master))) {
            master->stat_duplicates++;
            if (frame.flags & TACMAG_FLAG_ACK_REQUESTED)
                send_link_ack(master, side, &frame);
            return;
        }
        if (handle_frame(master, side, &frame))
            relay_frame(master, side, &frame);
    }
}

void tacmag_master_local_touch(tacmag_master_t *master, bool pressed,
                               uint16_t held_ms)
{
    tacmag_master_node_t *self = find_mut(master, master->id);
    recompute_coords(master);
    if (self) {
        self->touch_pressed = pressed;
        if (pressed) {
            self->last_touch_refresh_ms = now_of(master);
            self->last_touch_held_ms = held_ms;
        }
    }
    if (!tacmag_master_is_coordinator(master)) {
        master->touch_since_ms = master->last_touch_repeat_ms = now_of(master);
        send_local_touch(master, pressed, held_ms, false);
        return;
    }
    master->stat_touches++;
    if (self && master->hal.on_touch)
        master->hal.on_touch(master->hal.ctx, self, pressed, held_ms);
}

void tacmag_master_tick(tacmag_master_t *master)
{
    uint32_t now = now_of(master);
    unsigned i, side;
    if (!tacmag_master_is_coordinator(master)) {
        elect(master, now);
        if (tacmag_master_is_coordinator(master))
            refresh_brightness(master, true);
    }
    if (now - master->last_hello_ms >= TACMAG_MASTER_HELLO_PERIOD_MS) {
        refresh_brightness(master, false);
        send_hello(master);
        if (!master->local_supply && tacmag_master_is_coordinator(master))
            tacmag_master_broadcast_brightness_limit(master);
    }
    if (tacmag_master_is_coordinator(master)) {
        pump_order_queue(master);
        display_tick(master,now);
    } else
        secondary_tick(master, now);

    if (master->ack_pending &&
        (int32_t)(now - master->ack_deadline_ms) >= 0) {
        if (master->ack_retries_left > 0) {
            master->ack_retries_left--;
            master->stat_ack_retries++;
            for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++)
                if (master->ack_side_mask & (uint8_t)(1u << side))
                    master->hal.tx(master->hal.ctx, (tacmag_side_t)side,
                                   master->ack_wire,
                                   master->ack_wire_len);
            master->ack_deadline_ms = now + TACMAG_MASTER_ACK_TIMEOUT_MS;
        } else {
            master->ack_pending = false;
            master->stat_ack_timeouts++;
        }
    }

    /* Aristas directas: sin HELLO/HEARTBEAT del vecino físico, la
     * arista caduca (pixel retirado pegado al maestro). */
    for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++) {
        if (master->direct_id[side] &&
            now - master->direct_last_seen_ms[side] >
                TACMAG_MASTER_DIRECT_TIMEOUT_MS) {
            direct_neighbor(master, (tacmag_side_t)side, 0);
        }
    }

    /* Expiración de nodos: solo salen los que ya no tienen aristas
     * en el grafo. Un nodo lejano silencioso sigue puesto aunque su
     * heartbeat TTL 1 nunca llegue hasta aquí; si se retira, el
     * NEIGHBOR de desconexión de sus vecinos borra sus aristas y
     * entonces expira. Un fragmento cortado queda conocido pero sin
     * coordenadas (inalcanzable por BFS), que es la verdad útil. */
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        tacmag_master_node_t *node = &master->nodes[i];
        bool has_edges = false;
        if (!node->used || node->id == master->id)
            continue;
        if (node->usb_budget_ma &&
            now - node->last_announcement_ms >= TACMAG_POWER_WINDOW_MS) {
            node->usb_budget_ma = 0;
            refresh_brightness(master, true);
        }
        if (now - node->last_seen_ms < TACMAG_MASTER_NODE_TIMEOUT_MS)
            continue;
        for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++)
            if (node->neighbor_id[side])
                has_edges = true;
        if (has_edges)
            continue;
        notify_capability(master, node, false);
        memset(node, 0, sizeof(*node));
        master->shape_dirty = true;
        refresh_brightness(master, true);
    }
    if (master->shape_dirty) {
        tacmag_shape_t shape;
        refresh_brightness(master, true);
        master->shape_dirty = false;
        tacmag_master_shape(master, &shape);
        if (master->hal.on_shape && tacmag_master_is_coordinator(master))
            master->hal.on_shape(master->hal.ctx, &shape);
    }
}
