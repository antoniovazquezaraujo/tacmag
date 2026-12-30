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
           role == TACMAG_NODE_ROLE_MASTER ||
           role == TACMAG_NODE_ROLE_USB;
}

static uint16_t default_capabilities(uint8_t role)
{
    switch (role) {
    case TACMAG_NODE_ROLE_SLAVE:
        return TACMAG_CAP_LIGHT | TACMAG_CAP_TOUCH;
    case TACMAG_NODE_ROLE_MASTER:
        return TACMAG_CAP_LIGHT | TACMAG_CAP_TOUCH | TACMAG_CAP_COORDINATOR;
    case TACMAG_NODE_ROLE_USB:
        return TACMAG_CAP_LIGHT | TACMAG_CAP_TOUCH | TACMAG_CAP_POWER_SOURCE;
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

/* Límite global: con USB, 255. Solo con baterías, una batería por
 * cada 9-16 píxeles (docs/modulos.md): por debajo de eso se recorta
 * en proporción, y con nivel medio bajo se recorta más. Sin fuente
 * conocida el fragmento debería estar apagado; el límite prudente
 * es el local por defecto del esclavo (96). */
static uint8_t compute_brightness_limit(tacmag_master_t *master)
{
    tacmag_shape_t shape;
    unsigned batteries, pixels, limit;
    int level;
    if (master->usb_powered)
        return 255u;
    tacmag_master_shape(master, &shape);
    batteries = shape.batteries;
    pixels = shape.known_pixels ? shape.known_pixels : 1u;
    if (!batteries)
        return 96u;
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
    if (limit != master->brightness_limit) {
        master->brightness_limit = limit;
        if (master->hal.on_power)
            master->hal.on_power(master->hal.ctx, limit);
        if (broadcast)
            tacmag_master_broadcast_brightness_limit(master);
    }
}

static void send_frame(tacmag_master_t *master, uint8_t type, uint32_t dst,
                       uint8_t ttl, uint8_t flags,
                       const uint8_t *payload, uint8_t payload_len,
                       uint8_t side_mask)
{
    tacmag_frame_t frame;
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t len = 0;
    unsigned side;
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
    if (tacmag_encode(&frame, wire, sizeof(wire), &len) != TACMAG_OK)
        return;
    for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++) {
        if (side_mask & (uint8_t)(1u << side))
            master->hal.tx(master->hal.ctx, (tacmag_side_t)side, wire, len);
    }
}

/* Siguiente salto BFS en el grafo físico (incluye módulos, que
 * reenvían). Devuelve máscara de un lado, o todos si no hay ruta:
 * el reenvío con dedup del protocolo hace el resto. */
static uint8_t route_mask(tacmag_master_t *master, uint32_t dst)
{
    unsigned queue[TACMAG_MASTER_MAX_NODES];
    int8_t first_side[TACMAG_MASTER_MAX_NODES];
    bool visited[TACMAG_MASTER_MAX_NODES];
    unsigned head = 0, tail = 0, i;
    tacmag_master_node_t *self = find_mut(master, master->id);
    if (!self)
        return TACMAG_MASTER_ALL_SIDES_MASK;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        visited[i] = false;
        first_side[i] = -1;
    }
    i = (unsigned)(self - master->nodes);
    visited[i] = true;
    queue[tail++] = i;
    while (head < tail) {
        tacmag_master_node_t *node = &master->nodes[queue[head++]];
        unsigned side;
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
            first_side[next_i] = node == self ? (int8_t)side
                                              : first_side[node - master->nodes];
            if (next->id == dst)
                return (uint8_t)(1u << (unsigned)first_side[next_i]);
            queue[tail++] = next_i;
        }
    }
    return TACMAG_MASTER_ALL_SIDES_MASK;
}

static uint8_t clamp_brightness(tacmag_master_t *master, uint8_t brightness)
{
    return brightness > master->brightness_limit
               ? master->brightness_limit
               : brightness;
}

static bool send_order(tacmag_master_t *master, uint8_t type, uint32_t dst,
                       const uint8_t *payload, uint8_t payload_len)
{
    const tacmag_master_node_t *node;
    if (dst == master->id) {
        if (master->hal.local_light)
            master->hal.local_light(master->hal.ctx, type, payload, payload_len);
        master->stat_orders++;
        return true;
    }
    node = tacmag_master_find(master, dst);
    if (!node || !is_screen_role(node->role))
        return false;
    send_frame(master, type, dst, TACMAG_TTL_DEFAULT,
               TACMAG_FLAG_ACK_REQUESTED, payload, payload_len,
               route_mask(master, dst));
    master->stat_orders++;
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
    send_frame(master, TACMAG_MSG_BRIGHTNESS_LIMIT, TACMAG_ID_BROADCAST,
               TACMAG_TTL_DEFAULT, 0, &master->brightness_limit, 1u,
               TACMAG_MASTER_ALL_SIDES_MASK);
}

static void send_hello(tacmag_master_t *master)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_hello(payload, TACMAG_ROLE_MASTER, 0, 1, 0);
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
    if (!master->hal.on_capability)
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

static void handle_frame(tacmag_master_t *master, tacmag_side_t side,
                         tacmag_frame_t *frame)
{
    bool created;
    tacmag_master_node_t *src;
    if (frame->src == 0 || frame->src == master->id)
        return;
    src = ensure_node(master, frame->src, &created);
    if (!src)
        return;
    src->last_seen_ms = now_of(master);

    /* ACK de enlace si el vecino directo lo pidió y nos concierne.
     * Ojo: una trama reenviada conserva el src original, así que
     * solo se confirma lo que va dirigido a nosotros o broadcast. */
    if ((frame->flags & TACMAG_FLAG_ACK_REQUESTED) &&
        (frame->dst == master->id || frame->dst == TACMAG_ID_BROADCAST)) {
        uint8_t payload[8];
        size_t len = tacmag_payload_ack(payload, frame->seq, frame->src);
        send_frame(master, TACMAG_MSG_ACK, frame->src,
                   TACMAG_TTL_LINK_LOCAL, TACMAG_FLAG_IS_ACK,
                   payload, (uint8_t)len, (uint8_t)(1u << side));
    }

    switch (frame->type) {
    case TACMAG_MSG_HELLO:
        /* Sin flag FORWARDED, el src es el vecino físico por este
         * lado; reenviado, solo aporta el rol del nodo lejano. */
        if (frame->payload_len >= 4) {
            uint8_t role = frame->payload[0];
            bool role_changed = src->role != role;
            src->role = role;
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
                refresh_brightness(master, false);
            }
        }
        if (!(frame->flags & TACMAG_FLAG_FORWARDED))
            set_edge(master, master->id, side, frame->src, true);
        break;
    case TACMAG_MSG_HEARTBEAT:
        if (!(frame->flags & TACMAG_FLAG_FORWARDED))
            set_edge(master, master->id, side, frame->src, true);
        break;
    case TACMAG_MSG_NEIGHBOR:
        if (frame->payload_len >= 6) {
            tacmag_side_t nside = (tacmag_side_t)frame->payload[0];
            bool connected = frame->payload[1] != 0;
            uint32_t neighbor_id = payload_u32(frame->payload + 2);
            if (neighbor_id)
                set_edge(master, frame->src, nside, neighbor_id, connected);
        }
        break;
    case TACMAG_MSG_TOUCH:
        if (frame->payload_len >= 3) {
            bool pressed = frame->payload[0] != 0;
            uint16_t held = (uint16_t)(frame->payload[1] |
                                       (frame->payload[2] << 8));
            recompute_coords(master);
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
    master->next_seq = 1;
    master->usb_powered = true;
    master->brightness_limit = 255u;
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
    master->usb_powered = powered;
    refresh_brightness(master, true);
}

void tacmag_master_rx_byte(tacmag_master_t *master, tacmag_side_t side,
                           uint8_t byte)
{
    tacmag_frame_t frame;
    if ((unsigned)side >= TACMAG_MASTER_SIDE_COUNT)
        return;
    if (tacmag_parser_feed(&master->parsers[side], byte, &frame)) {
        /* Deduplicación de reenvíos: el mismo TOUCH puede llegar
         * por dos caminos de la malla. HELLO/HEARTBEAT son de
         * enlace local y se procesan siempre. */
        if (frame.type != TACMAG_MSG_HELLO &&
            frame.type != TACMAG_MSG_HEARTBEAT &&
            tacmag_dedup_seen(&master->dedup, frame.src, frame.seq))
            return;
        handle_frame(master, side, &frame);
    }
}

void tacmag_master_local_touch(tacmag_master_t *master, bool pressed,
                               uint16_t held_ms)
{
    tacmag_master_node_t *self = find_mut(master, master->id);
    recompute_coords(master);
    master->stat_touches++;
    if (self && master->hal.on_touch)
        master->hal.on_touch(master->hal.ctx, self, pressed, held_ms);
}

void tacmag_master_tick(tacmag_master_t *master)
{
    uint32_t now = now_of(master);
    unsigned i;
    if (now - master->last_hello_ms >= TACMAG_MASTER_HELLO_PERIOD_MS)
        send_hello(master);
    /* Expiración: sin noticias de un nodo, sale del grafo. El
     * maestro nunca expira. Ojo: un nodo lejano silencioso puede
     * expirar aunque siga puesto; su próximo TOUCH lo reincorpora
     * (sin celda hasta que un NEIGHBOR reconstruya la arista). */
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        tacmag_master_node_t *node = &master->nodes[i];
        unsigned side;
        if (!node->used || node->id == master->id)
            continue;
        if (now - node->last_seen_ms < TACMAG_MASTER_NODE_TIMEOUT_MS)
            continue;
        notify_capability(master, node, false);
        for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++) {
            if (node->neighbor_id[side])
                set_edge(master, node->id, (tacmag_side_t)side,
                         node->neighbor_id[side], false);
        }
        memset(node, 0, sizeof(*node));
        master->shape_dirty = true;
        refresh_brightness(master, true);
    }
    if (master->shape_dirty) {
        tacmag_shape_t shape;
        master->shape_dirty = false;
        tacmag_master_shape(master, &shape);
        if (master->hal.on_shape)
            master->hal.on_shape(master->hal.ctx, &shape);
    }
}
