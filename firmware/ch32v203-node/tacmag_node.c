#include "tacmag_node.h"

#include <string.h>

static uint32_t now_of(tacmag_node_t *node)
{
    return node->hal.now_ms(node->hal.ctx);
}

static void send_wire(tacmag_node_t *node, uint8_t side_mask,
                      const uint8_t *wire, size_t len)
{
    int side;
    for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++) {
        if (side_mask & (uint8_t)(1u << side))
            node->hal.tx(node->hal.ctx, (tacmag_side_t)side, wire, len);
    }
}

/* Codifica y transmite una trama; si pide ACK, la deja pendiente de
 * reintento. Hay un solo hueco: un pendiente propio (toque, informe)
 * no lo pisa un reenvío, y entre reenvíos se conserva el primero
 * (pisarlo perdería el anterior sin darle opción a reintentar). */
static void send_frame(tacmag_node_t *node, tacmag_frame_t *frame,
                       uint8_t side_mask)
{
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t len = 0;
    bool own;
    if (tacmag_encode(frame, wire, sizeof(wire), &len) != TACMAG_OK)
        return;
    send_wire(node, side_mask, wire, len);
    if (!(frame->flags & TACMAG_FLAG_ACK_REQUESTED))
        return;
    own = frame->src == node->id;
    /* Un reenvío nunca pisa un pendiente (propio o reenviado); un
     * mensaje propio sí sustituye al anterior, como en v0. */
    if (node->ack_pending && !own)
        return;
    memcpy(node->ack_wire, wire, len);
    node->ack_wire_len = len;
    node->ack_seq = frame->seq;
    node->ack_expected_src = frame->src;
    node->ack_is_own = own;
    node->ack_side_mask = side_mask;
    node->ack_retries_left = TACMAG_ACK_MAX_RETRIES;
    node->ack_deadline_ms = now_of(node) + TACMAG_ACK_TIMEOUT_MS;
    node->ack_pending = true;
}

static void send_own(tacmag_node_t *node, uint8_t type, uint32_t dst,
                     uint8_t ttl, uint8_t flags, const uint8_t *payload,
                     uint8_t payload_len, uint8_t side_mask)
{
    tacmag_frame_t frame;
    memset(&frame, 0, sizeof(frame));
    frame.flags = flags;
    frame.type = type;
    frame.src = node->id;
    frame.dst = dst;
    frame.seq = node->next_seq++;
    frame.ttl = ttl;
    frame.payload_len = payload_len;
    if (payload_len)
        memcpy(frame.payload, payload, payload_len);
    send_frame(node, &frame, side_mask);
}

static void send_hello(tacmag_node_t *node)
{
    uint8_t payload[9];
    size_t len = tacmag_payload_hello(payload,
                                      node->usb_gateway ? TACMAG_ROLE_USB : TACMAG_ROLE_SLAVE,
                                      TACMAG_FW_MAJOR, TACMAG_FW_MINOR,
                                      tacmag_node_neighbor_mask(node));
    if (node->usb_gateway) {
        payload[len++] = 8; /* TACMAG_CAP_POWER_SOURCE */
        payload[len++] = 0;
        payload[len++] = 255;
        payload[len++] = (uint8_t)node->usb_budget_ma;
        payload[len++] = (uint8_t)(node->usb_budget_ma >> 8);
    }
    send_own(node, TACMAG_MSG_HELLO, TACMAG_ID_BROADCAST,
             node->usb_gateway ? TACMAG_TTL_DEFAULT : TACMAG_TTL_LINK_LOCAL, 0, payload, (uint8_t)len,
             TACMAG_ALL_SIDES_MASK);
    node->last_hello_ms = now_of(node);
    { int side;
      for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++)
          node->last_link_tx_ms[side] = node->last_hello_ms; }
}

static void send_heartbeat(tacmag_node_t *node, uint8_t side_mask)
{
    uint8_t payload[8];
    uint32_t uptime_s = (now_of(node) - node->boot_ms) / 1000u;
    size_t len = tacmag_payload_heartbeat(payload, uptime_s,
                                          tacmag_node_neighbor_mask(node));
    send_own(node, TACMAG_MSG_HEARTBEAT, TACMAG_ID_BROADCAST,
             TACMAG_TTL_LINK_LOCAL, 0, payload, (uint8_t)len,
             side_mask);
    node->last_heartbeat_ms = now_of(node);
    { int side;
      for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++)
          if (side_mask & (uint8_t)(1u << side))
              node->last_link_tx_ms[side] = node->last_heartbeat_ms; }
}

static bool parent_present(const tacmag_node_t *node)
{
    return node->coordinator_side >= 0 &&
           node->neighbors[node->coordinator_side].present;
}

/* Máscara para subir al coordinador: por el padre si vive; si el
 * padre cayó, inundación acotada por dedup/TTL hasta reparentar. */
static uint8_t uplink_mask(const tacmag_node_t *node)
{
    if (parent_present(node))
        return (uint8_t)(1u << node->coordinator_side);
    return TACMAG_ALL_SIDES_MASK;
}

/* Informe de arista conectada. Solo informan los lados este/sur: cada
 * arista la cuenta un solo extremo (el maestro completa la recíproca)
 * y el descubrimiento genera la mitad de tráfico. Los informes se
 * acompasan en tick; sin coordinador se esperan a aprenderlo, porque
 * en broadcast inundarían la malla. */
static void queue_neighbor_report(tacmag_node_t *node, tacmag_side_t side)
{
    if (side == TACMAG_SIDE_EAST || side == TACMAG_SIDE_SOUTH) {
        node->report_mask |= (uint8_t)(1u << side);
        if (!node->report_repeat_mask)
            node->report_repeat_ms = now_of(node) + 3000u;
        node->report_repeat_mask |= (uint8_t)(1u << side);
    }
}

static void send_neighbor_report(tacmag_node_t *node, tacmag_side_t side)
{
    uint8_t payload[8];
    size_t len;
    if (!node->coordinator_id || !node->neighbors[side].present)
        return;
    len = tacmag_payload_neighbor(payload, (uint8_t)side, true,
                                  node->neighbors[side].id);
    send_own(node, TACMAG_MSG_NEIGHBOR, node->coordinator_id,
             TACMAG_TTL_DEFAULT, TACMAG_FLAG_ACK_REQUESTED, payload,
             (uint8_t)len, uplink_mask(node));
}

/* Desconexión: inmediata y con ACK. Sin coordinador no se anuncia
 * (antes salía en broadcast inundando; el maestro expira la arista
 * por su lado). */
static void send_neighbor_lost(tacmag_node_t *node, tacmag_side_t side,
                               uint32_t neighbor_id)
{
    uint8_t payload[8];
    size_t len;
    {
        uint32_t dst = node->coordinator_id ? node->coordinator_id
                                            : node->last_coordinator_id;
        if (!dst)
            return;
        len = tacmag_payload_neighbor(payload, (uint8_t)side, false,
                                      neighbor_id);
        send_own(node, TACMAG_MSG_NEIGHBOR, dst, TACMAG_TTL_DEFAULT,
                 TACMAG_FLAG_ACK_REQUESTED, payload, (uint8_t)len,
                 node->coordinator_id ? uplink_mask(node)
                                      : (uint8_t)TACMAG_ALL_SIDES_MASK);
    }
}

static void send_ack(tacmag_node_t *node, tacmag_side_t side,
                     const tacmag_frame_t *acked)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_ack(payload, acked->seq, acked->src);
    /* ACK de enlace: TTL 1, solo para el vecino físico que nos la
     * entregó. El dst es el origen de la trama confirmada; quien la
     * reenvió lo intercepta porque el payload casa con su pendiente. */
    send_own(node, TACMAG_MSG_ACK, acked->src, TACMAG_TTL_LINK_LOCAL,
             TACMAG_FLAG_IS_ACK, payload, (uint8_t)len,
             (uint8_t)(1u << side));
    node->last_link_tx_ms[side] = now_of(node);
}

static uint16_t payload_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t payload_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* --- Caché de rutas aprendidas --- */

/* Aprende que dst está hacia `side`. Solo actualiza el lado con una
 * secuencia más nueva del propio dst (la primera copia que llega es
 * la del camino más corto; las copias tardías por caminos largos no
 * deben desviar la ruta) o si la entrada caducó. */
static void learn_route(tacmag_node_t *node, uint32_t dst,
                        tacmag_side_t side, uint16_t seq, bool seq_valid,
                        uint32_t now)
{
    int i, slot = -1;
    uint32_t oldest_age = 0;
    if (dst == 0 || dst == node->id)
        return;
    for (i = 0; i < (int)TACMAG_ROUTE_ENTRIES; i++) {
        tacmag_route_t *r = &node->routes[i];
        if (r->used && r->dst == dst) {
            bool expired = now - r->last_seen_ms > TACMAG_ROUTE_EXPIRY_MS;
            if (expired || !r->seq_valid ||
                (seq_valid && (int16_t)(seq - r->last_seq) > 0)) {
                r->side = (int8_t)side;
                if (seq_valid) {
                    r->last_seq = seq;
                    r->seq_valid = true;
                }
                r->last_seen_ms = now;
            } else if (r->side == (int8_t)side) {
                r->last_seen_ms = now;
            }
            return;
        }
        if (!r->used && slot < 0)
            slot = i; /* primer hueco libre */
    }
    if (slot < 0) {
        /* Caché llena: expulsar la ruta más vieja. */
        slot = 0;
        for (i = 0; i < (int)TACMAG_ROUTE_ENTRIES; i++) {
            uint32_t age = now - node->routes[i].last_seen_ms;
            if (age >= oldest_age) {
                oldest_age = age;
                slot = i;
            }
        }
    }
    node->routes[slot].used = true;
    node->routes[slot].seq_valid = seq_valid;
    node->routes[slot].dst = dst;
    node->routes[slot].last_seq = seq;
    node->routes[slot].last_seen_ms = now;
    node->routes[slot].side = (int8_t)side;
}

static int route_side(tacmag_node_t *node, uint32_t dst, uint32_t now)
{
    int i;
    for (i = 0; i < (int)TACMAG_ROUTE_ENTRIES; i++) {
        tacmag_route_t *r = &node->routes[i];
        if (r->used && r->dst == dst &&
            now - r->last_seen_ms <= TACMAG_ROUTE_EXPIRY_MS &&
            r->side >= 0 && node->neighbors[r->side].present)
            return r->side;
    }
    return -1;
}

static void invalidate_routes_via(tacmag_node_t *node, tacmag_side_t side)
{
    int i;
    for (i = 0; i < (int)TACMAG_ROUTE_ENTRIES; i++)
        if (node->routes[i].used && node->routes[i].side == (int8_t)side)
            node->routes[i].used = false;
}

/* Órdenes de luz dirigidas a este píxel (o broadcast). */
static void apply_light_order(tacmag_node_t *node,
                              const tacmag_frame_t *frame)
{
    const uint8_t *p = frame->payload;
    uint32_t now = now_of(node);
    switch (frame->type) {
    case TACMAG_MSG_LIGHT:
        if (frame->payload_len >= 4)
            tacmag_light_fixed(&node->light, p[0], p[1], p[2], p[3]);
        break;
    case TACMAG_MSG_BLINK:
    case TACMAG_MSG_BREATHE:
        if (frame->payload_len >= 8)
            tacmag_light_timed(&node->light,
                               frame->type == TACMAG_MSG_BREATHE,
                               p[0], p[1], p[2], p[3],
                               payload_u16(p + 4), payload_u16(p + 6), now);
        break;
    case TACMAG_MSG_PATTERN:
        if (frame->payload_len >= 2)
            tacmag_light_pattern(&node->light, p[0], p[1], now);
        break;
    case TACMAG_MSG_OFF:
        tacmag_light_off(&node->light);
        break;
    case TACMAG_MSG_BRIGHTNESS_LIMIT:
        if (frame->payload_len >= 1)
            tacmag_light_set_limit(&node->light, p[0]);
        break;
    default:
        break;
    }
}

static bool is_light_order(uint8_t type)
{
    return type >= TACMAG_MSG_LIGHT && type <= TACMAG_MSG_BRIGHTNESS_LIMIT;
}

/* Solo los maestros participan en la elección. */
static void learn_coordinator(tacmag_node_t *node, tacmag_side_t side,
                              const tacmag_frame_t *frame, uint32_t now)
{
    uint8_t role = frame->payload[0];
    bool alive = node->coordinator_id != 0 &&
                 now - node->coordinator_last_seen_ms <=
                     TACMAG_COORDINATOR_TIMEOUT_MS;
    bool accept;
    bool is_new, new_epoch;
    int16_t seq_diff;

    if (!node->coordinator_id || frame->src == node->coordinator_id ||
        !alive)
        accept = true;
    else
        accept = frame->src < node->coordinator_id;
    if (!accept)
        return;

    is_new = frame->src != node->coordinator_id || !alive;
    seq_diff = node->coordinator_seq_valid
                   ? (int16_t)(frame->seq - node->coordinator_seq)
                   : 1;
    /* Nueva época de anuncio (o maestro reiniciado, secuencia que
     * retrocede mucho): la primera copia en llegar marca el padre,
     * así el camino se reelige cada segundo y sigue a la topología.
     * Copias de la misma época solo mejoran si traen mayor TTL. */
    new_epoch = is_new || !node->coordinator_seq_valid || seq_diff > 0 ||
                seq_diff < -1024 ||
                now - node->coordinator_last_seen_ms > 2500u;
    if (new_epoch ||
        (seq_diff == 0 && frame->ttl > node->coordinator_ttl) ||
        !parent_present(node)) {
        node->coordinator_side = (int8_t)side;
        node->coordinator_ttl = frame->ttl;
    }
    if (new_epoch) {
        node->coordinator_seq = frame->seq;
        node->coordinator_seq_valid = true;
    }
    node->coordinator_id = frame->src;
    node->last_coordinator_id = frame->src;
    node->coordinator_role = role;
    node->coordinator_last_seen_ms = now;
    if (is_new || seq_diff < -1024) {
        /* Coordinador nuevo (o reiniciado): recontar las aristas,
         * que su grafo parte de cero. */
        int i;
        for (i = 0; i < (int)TACMAG_SIDE_COUNT; i++)
            if (node->neighbors[i].present)
                queue_neighbor_report(node, (tacmag_side_t)i);
    }
}

/* Longitud base del payload de una orden de luz; tras ella puede ir
 * la ruta por origen [saltos][lados a 2 bits] que adjunta el maestro. */
static int light_payload_base(uint8_t type)
{
    switch (type) {
    case TACMAG_MSG_LIGHT: return 4;
    case TACMAG_MSG_BLINK:
    case TACMAG_MSG_BREATHE: return 8;
    case TACMAG_MSG_PATTERN: return 2;
    case TACMAG_MSG_OFF: return 0;
    case TACMAG_MSG_BRIGHTNESS_LIMIT: return 1;
    default: return -1;
    }
}

/* Si la trama lleva ruta por origen válida, devuelve el siguiente
 * lado y consume el salto en la copia a reenviar; si no, -1. */
static int consume_source_route(tacmag_frame_t *fwd)
{
    int base = light_payload_base(fwd->type);
    int hops, packed, i, side;
    if (base < 0 || fwd->payload_len <= base)
        return -1;
    hops = fwd->payload[base];
    packed = (hops + 3) / 4;
    if (hops <= 0 || hops > (int)TACMAG_TTL_DEFAULT ||
        fwd->payload_len < base + 1 + packed)
        return -1;
    side = fwd->payload[base + 1] & 0x03u;
    /* Desplazar los lados restantes 2 bits y decrementar saltos. */
    for (i = 0; i < packed; i++) {
        uint8_t next = i + 1 < packed ? fwd->payload[base + 2 + i] : 0;
        fwd->payload[base + 1 + i] =
            (uint8_t)((fwd->payload[base + 1 + i] >> 2) |
                      ((next & 0x03u) << 6));
    }
    fwd->payload[base] = (uint8_t)(hops - 1);
    return side;
}

static void handle_frame(tacmag_node_t *node, tacmag_side_t side,
                         tacmag_frame_t *frame)
{
    uint32_t now = now_of(node);
    bool for_me = frame->dst == node->id;
    bool broadcast = frame->dst == TACMAG_ID_BROADCAST;
    bool duplicate;

    if (frame->src == 0 || frame->src == node->id || frame->ttl == 0)
        return; /* eco propio en bucle, origen nulo o TTL agotado */
    if (frame->src == node->coordinator_id)
        node->coordinator_last_seen_ms = now; /* sigue vivo */
    /* Los nodos intermedios reenvían informes de vecinos incluso en
     * reposo. Ese mantenimiento tampoco reinicia el plazo de DEEP. */
    if (frame->type != TACMAG_MSG_HELLO &&
        frame->type != TACMAG_MSG_HEARTBEAT &&
        frame->type != TACMAG_MSG_ACK &&
        frame->type != TACMAG_MSG_NEIGHBOR)
        node->last_user_activity_ms = now;

    learn_route(node, frame->src, side, frame->seq, true, now);
    if (frame->type == TACMAG_MSG_NEIGHBOR && frame->payload_len >= 6 &&
        frame->payload[1]) {
        /* El vecino del informe está más allá del informante: la
         * ruta hacia él entra por el mismo lado. Sin esto, un píxel
         * esquina (solo vecinos N/O) nunca enseña ruta a sus
         * ancestros y sus órdenes siempre inundan. */
        learn_route(node, payload_u32(frame->payload + 2), side, 0,
                    false, now);
    }

    /* Solo las tramas de enlace local (HELLO/HEARTBEAT/ACK, nunca
     * reenviadas) marcan vecino físico en ese lado: una trama
     * reenviada conserva el src del origen lejano, y tomarlo por
     * vecino inventa aristas falsas en el grafo del maestro. */
    if (!(frame->flags & TACMAG_FLAG_FORWARDED) &&
        (frame->type == TACMAG_MSG_HELLO ||
         frame->type == TACMAG_MSG_HEARTBEAT ||
         frame->type == TACMAG_MSG_ACK)) {
        tacmag_neighbor_t *nb = &node->neighbors[side];
        bool is_new = !nb->present || nb->id != frame->src;
        nb->present = true;
        nb->id = frame->src;
        nb->last_seen_ms = now;
        if (is_new)
            queue_neighbor_report(node, side);
    }

    /* ACK de enlace: confirma nuestro pendiente (propio o reenviado)
     * si el payload casa en secuencia y origen confirmado. No se
     * reenvía nunca. */
    if (frame->type == TACMAG_MSG_ACK) {
        if (node->ack_pending && frame->payload_len >= 6 &&
            payload_u16(frame->payload) == node->ack_seq &&
            payload_u32(frame->payload + 2) == node->ack_expected_src)
            node->ack_pending = false;
        return;
    }

    if (frame->type == TACMAG_MSG_HELLO && frame->payload_len >= 1 &&
        frame->payload[0] == TACMAG_ROLE_MASTER)
        learn_coordinator(node, side, frame, now);

    /* Órdenes de un maestro que no es el coordinador elegido: se
     * ignoran sin ACK (dos maestros peleando por la luz). */
    if (is_light_order(frame->type) && node->coordinator_id &&
        node->coordinator_role == TACMAG_ROLE_MASTER &&
        frame->src != node->coordinator_id) {
        node->stat_foreign_orders++;
        return;
    }

    /* Deduplicación antes de aplicar/reenviar: una copia tardía no
     * reaplica una orden vieja ni recircula. Pero sí se re-ACKa: si
     * el ACK anterior se perdió, el emisor está reintentando. */
    duplicate = tacmag_dedup_seen_at(&node->dedup, frame->src, frame->seq,
                                     now);
    if (duplicate) {
        node->stat_duplicates++;
        if (frame->flags & TACMAG_FLAG_ACK_REQUESTED)
            send_ack(node, side, frame);
        return;
    }

    /* ACK salto a salto al vecino que nos la entregó, vaya dirigida
     * a nosotros, a otro o en broadcast: es lo que permite reintentar
     * cada salto y no solo el primero. */
    if (frame->flags & TACMAG_FLAG_ACK_REQUESTED)
        send_ack(node, side, frame);

    if (for_me && node->usb_gateway && node->usb_connected && node->usb_write &&
        frame->src == node->coordinator_id && frame->type == TACMAG_MSG_FILE_RESULT) {
        uint8_t wire[TACMAG_MAX_WIRE];
        size_t len;
        if (tacmag_encode(frame, wire, sizeof(wire), &len) == TACMAG_OK)
            node->usb_write(node->usb_ctx, wire, len);
    }
    if (!node->usb_gateway && (for_me || broadcast))
        apply_light_order(node, frame);

    /* Reenvío salto a salto: no si es solo para mí o sin TTL. */
    if (!for_me && frame->ttl > 1) {
        tacmag_frame_t fwd = *frame;
        uint8_t mask;
        int route = -1;
        {
            tacmag_frame_t routed = fwd;
            int next = consume_source_route(&routed);
            if (next >= 0 && node->neighbors[next].present) {
                fwd = routed;
                mask = (uint8_t)(1u << next);
                route = next;
            } else if (node->coordinator_id &&
                       frame->dst == node->coordinator_id &&
                       parent_present(node) &&
                       (int)side != node->coordinator_side) {
                mask = (uint8_t)(1u << node->coordinator_side);
                route = node->coordinator_side;
            } else if (!broadcast &&
                   (route = route_side(node, frame->dst, now)) >= 0 &&
                   route != (int)side) {
            mask = (uint8_t)(1u << route); /* unicast aprendido */
            } else {
                mask = (uint8_t)(TACMAG_ALL_SIDES_MASK & ~(1u << side));
                route = -1;
            }
        }
        fwd.ttl = (uint8_t)(frame->ttl - 1u);
        /* Se conserva ACK_REQUESTED: el siguiente vecino confirma
         * este salto y reintentamos si se pierde. */
        fwd.flags = (uint8_t)(fwd.flags | TACMAG_FLAG_FORWARDED);
        send_frame(node, &fwd, mask);
        node->stat_forwarded++;
        if (route >= 0)
            node->stat_forward_unicast++;
    }
}

void tacmag_node_init(tacmag_node_t *node, const tacmag_hal_t *hal,
                      uint32_t id)
{
    int side;
    memset(node, 0, sizeof(*node));
    node->hal = *hal;
    node->id = id;
    node->state = TACMAG_NODE_OFF;
    node->coordinator_side = -1;
    node->next_seq = 1;
    for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++)
        tacmag_parser_init(&node->parsers[side]);
    tacmag_dedup_init(&node->dedup);
    tacmag_light_init(&node->light);
}

/* Semilla de secuencia al boot: sin ella, un nodo reiniciado reutiliza
 * (src,seq) que los vecinos aún tienen en su dedup y queda mudo.
 * Mezcla id, reloj y un contador de boots; en placa el HAL puede
 * aportar entropía real vía now_ms (SysTick) y el id de eFuse. La
 * caducidad del dedup (10 s) acota el daño si aun así colisiona. */
static uint16_t seed_seq(tacmag_node_t *node, uint32_t now)
{
    static uint32_t boot_counter;
    uint32_t h = node->id * 2654435761u;
    h ^= now * 40503u;
    h ^= (++boot_counter) * 0x9E3779B9u;
    h ^= h >> 16;
    return (uint16_t)h;
}

/* Apagado seguro: LED off, sin pendientes ni vecinos, ignora RX y
 * toques (state OFF). No toca power_requested: lo usan tanto
 * set_power(false) como la guarda de raíl al caer el bus. */
static void node_safe_off(tacmag_node_t *node)
{
    node->state = TACMAG_NODE_OFF;
    node->ack_pending = false;
    node->coordinator_id = 0;
    node->coordinator_side = -1;
    node->coordinator_ttl = 0;
    node->coordinator_seq_valid = false;
    node->report_mask = 0;
    node->report_repeat_mask = 0;
    node->touch_pressed = false;
    memset(node->neighbors, 0, sizeof(node->neighbors));
    tacmag_light_off(&node->light);
    node->hal.led_set(node->hal.ctx, 0, 0, 0);
}

/* Boot frío: RAM limpia como en la placa (parsers, dedup, rutas,
 * límite de brillo por defecto) y secuencia sembrada. Solo se
 * llega aquí con energía pedida y raíl válido (o no reportado). */
static void node_boot(tacmag_node_t *node)
{
    int side;
    node->state = TACMAG_NODE_ACTIVE;
    node->boot_ms = now_of(node);
    node->next_seq = seed_seq(node, node->boot_ms);
    node->touch_boot_epoch = (uint8_t)((node->next_seq >> 8) & 0xFu);
    node->touch_pressed = false;
    node->ack_pending = false;
    node->coordinator_id = 0;
    node->coordinator_side = -1;
    node->coordinator_ttl = 0;
    node->coordinator_seq_valid = false;
    node->report_mask = 0;
    node->report_repeat_mask = 0;
    memset(node->neighbors, 0, sizeof(node->neighbors));
    memset(node->routes, 0, sizeof(node->routes));
    for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++)
        tacmag_parser_init(&node->parsers[side]);
    tacmag_dedup_init(&node->dedup);
    tacmag_light_init(&node->light);
    /* Refresco de aristas desfasado por id para no sincronizar la
     * malla entera en el mismo segundo. */
    node->last_refresh_ms =
        node->boot_ms - (node->id * 2654435761u >> 8) %
                            TACMAG_REPORT_REFRESH_MS;
    node->last_report_ms = node->boot_ms;
    node->last_user_activity_ms = node->boot_ms;
    send_hello(node);
    send_heartbeat(node, TACMAG_ALL_SIDES_MASK);
}

static bool rail_ok(const tacmag_node_t *node)
{
    return !node->rail_reported || node->rail_valid;
}

void tacmag_node_set_power(tacmag_node_t *node, bool powered)
{
    node->power_requested = powered;
    if (!powered) {
        node_safe_off(node);
        return;
    }
    if (node->state != TACMAG_NODE_ACTIVE && rail_ok(node))
        node_boot(node);
    /* Si el raíl aún no es válido (phantom/acople parcial): queda
     * OFF en silencio; set_rail_mv arrancará al validarse. */
}

void tacmag_node_set_rail_mv(tacmag_node_t *node, uint16_t rail_mv)
{
    uint32_t now = now_of(node);
    bool want_valid;

    node->rail_mv = rail_mv;
    if (!node->rail_reported) {
        /* Primer reporte: desconfiar hasta demostrar bus sano. Si
         * ya estaba ACTIVE sin reporte (simulador que empieza a
         * reportar), el veredicto inicial se decide abajo con la
         * misma histéresis, sin apagar por sorpresa a 5 V. */
        node->rail_reported = true;
        node->rail_valid = node->state == TACMAG_NODE_ACTIVE &&
                           rail_mv >= TACMAG_RAIL_OFF_MV;
        node->rail_candidate = false;
    }
    /* Histéresis: subir exige >= ON, bajar exige < OFF; entre
     * ambos se conserva el veredicto (sin oscilaciones al borde). */
    want_valid = node->rail_valid ? rail_mv >= TACMAG_RAIL_OFF_MV
                                  : rail_mv >= TACMAG_RAIL_ON_MV;
    if (want_valid == node->rail_valid) {
        node->rail_candidate = false;
    } else if (!node->rail_candidate) {
        node->rail_candidate = true;
        node->rail_candidate_since_ms = now;
    } else if (now - node->rail_candidate_since_ms >=
               (want_valid ? TACMAG_RAIL_ON_STABLE_MS
                           : TACMAG_RAIL_OFF_STABLE_MS)) {
        node->rail_valid = want_valid;
        node->rail_candidate = false;
        if (!want_valid && node->state == TACMAG_NODE_ACTIVE)
            node_safe_off(node); /* apagado seguro, petición viva */
        else if (want_valid && node->power_requested &&
                 node->state != TACMAG_NODE_ACTIVE)
            node_boot(node);
    }
}

void tacmag_node_rx_byte(tacmag_node_t *node, tacmag_side_t side,
                         uint8_t byte)
{
    tacmag_frame_t frame;
    if (node->state != TACMAG_NODE_ACTIVE)
        return; /* sin energía no se participa ni se reenvía */
    if ((unsigned)side >= TACMAG_SIDE_COUNT)
        return;
    if (tacmag_parser_feed(&node->parsers[side], byte, &frame))
        handle_frame(node, side, &frame);
}

static void send_touch(tacmag_node_t *node, bool pressed,
                       uint16_t held_ms, bool repeat);

void tacmag_node_touch(tacmag_node_t *node, bool pressed, uint16_t held_ms)
{
    if (node->usb_gateway || node->state != TACMAG_NODE_ACTIVE)
        return;
    /* Pulsar ya pulsado solo puede ser un toque nuevo sin soltar
     * registrado (el HAL avisa en transiciones; la repetición de
     * señal de vida va por send_touch directo): soltar antes para
     * que el maestro no lo confunda con un refresco. */
    if (pressed && node->touch_pressed)
        send_touch(node, false, 0, false);
    node->touch_pressed = pressed;
    if (pressed)
        node->touch_since_ms = now_of(node);
    node->last_touch_repeat_ms = now_of(node);
    send_touch(node, pressed, held_ms, false);
}

static void send_touch(tacmag_node_t *node, bool pressed,
                       uint16_t held_ms, bool repeat)
{
    uint8_t payload[8];
    size_t len;
    uint32_t dst;
    node->last_user_activity_ms = now_of(node);
    len = tacmag_payload_touch(payload, pressed, held_ms,
                               node->touch_boot_epoch);
    dst = node->coordinator_id ? node->coordinator_id
                               : TACMAG_ID_BROADCAST;
    /* La repetición de señal de vida va sin ACK: perder una se
     * cura con la siguiente en 200 ms, y pedir ACK cada vez
     * ocuparía el único pendiente del nodo y congestionaría
     * el enlace mientras el dedo sigue puesto. */
    send_own(node, TACMAG_MSG_TOUCH, dst, TACMAG_TTL_DEFAULT,
             repeat ? 0 : TACMAG_FLAG_ACK_REQUESTED,
             payload, (uint8_t)len,
             node->coordinator_id ? uplink_mask(node)
                                  : (uint8_t)TACMAG_ALL_SIDES_MASK);
    node->stat_touches_sent++;
}

void tacmag_node_tick(tacmag_node_t *node)
{
    uint32_t now;
    int side;
    uint8_t r, g, b;
    if (node->state != TACMAG_NODE_ACTIVE)
        return;
    now = now_of(node);

    if (now - node->last_hello_ms >= (node->usb_gateway ? 1500u : TACMAG_HELLO_PERIOD_MS))
        send_hello(node);
    /* Señal de vida del dedo: repetir el pulsado mientras siga
     * puesto (ver TACMAG_TOUCH_REPEAT_MS). El maestro lo trata
     * como refresco, no como un toque nuevo. */
    if (node->touch_pressed &&
        now - node->touch_since_ms <= TACMAG_TOUCH_REPEAT_WINDOW_MS &&
        now - node->last_touch_repeat_ms >= TACMAG_TOUCH_REPEAT_MS) {
        node->last_touch_repeat_ms = now;
        /* La repetición lleva la duración ya pulsada (>0): así el
         * maestro la distingue de un pulsar nuevo (duración 0)
         * aunque se pierdan refrescos o el soltar anterior. */
        send_touch(node, true,
                   (uint16_t)(now - node->touch_since_ms), true);
    }
    /* Heartbeat adaptativo POR LADO: si por un lado hubo tráfico
     * de enlace local hace <700 ms (HELLO/ACK/latido), ese vecino
     * ya nos marcó vivos y ese lado se salta; los demás lados
     * reciben su latido igual. La supresión global anterior
     * silenciaba todos los lados por el tráfico de uno y el
     * vecino de otro lado nos daba por desaparecidos a los 3,5 s
     * (falsa desconexión, 2026-12-30). Periodo de protocolo
     * intacto (1 s, timeout de vecino 3,5 s): en el peor caso un
     * lado espera <2 s desde su último tráfico de enlace. */
    if (now - node->last_heartbeat_ms >= TACMAG_HEARTBEAT_PERIOD_MS) {
        uint8_t due_mask = 0;
        for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++)
            if (now - node->last_link_tx_ms[side] >= 700u)
                due_mask |= (uint8_t)(1u << side);
        if (due_mask)
            send_heartbeat(node, due_mask);
    }

    for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++) {
        tacmag_neighbor_t *nb = &node->neighbors[side];
        if (nb->present &&
            now - nb->last_seen_ms >= TACMAG_NEIGHBOR_TIMEOUT_MS) {
            uint32_t lost = nb->id;
            nb->present = false;
            nb->id = 0;
            invalidate_routes_via(node, (tacmag_side_t)side);
            /* Avisar antes de olvidar al coordinador si era él: el
             * aviso sube por inundación si el padre es el caído. */
            send_neighbor_lost(node, (tacmag_side_t)side, lost);
            if (lost == node->coordinator_id) {
                node->coordinator_id = 0;
                node->coordinator_side = -1;
                node->coordinator_ttl = 0;
                node->coordinator_seq_valid = false;
            } else if (side == node->coordinator_side) {
                /* Padre caído, coordinador quizá alcanzable por otro
                 * camino: el próximo anuncio reparenta sin exigir
                 * mejor TTL que el camino muerto. */
                node->coordinator_side = -1;
                node->coordinator_ttl = 0;
            }
        }
    }

    /* Coordinador que deja de anunciarse: se olvida, también si era
     * remoto (antes solo se olvidaba si era vecino directo). */
    if (node->coordinator_id &&
        now - node->coordinator_last_seen_ms >
            TACMAG_COORDINATOR_TIMEOUT_MS) {
        node->coordinator_id = 0;
        node->coordinator_side = -1;
        node->coordinator_ttl = 0;
        node->coordinator_seq_valid = false;
    }

    /* Informes NEIGHBOR acompasados, uno por intervalo. */
    if (node->report_mask && node->coordinator_id &&
        now - node->last_report_ms >= TACMAG_REPORT_PACE_MS) {
        for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++) {
            if (node->report_mask & (uint8_t)(1u << side)) {
                node->report_mask &= (uint8_t)~(1u << side);
                send_neighbor_report(node, (tacmag_side_t)side);
                node->last_report_ms = now;
                break;
            }
        }
    }
    if (node->coordinator_id &&
        now - node->last_refresh_ms >= TACMAG_REPORT_REFRESH_MS) {
        node->last_refresh_ms = now;
        for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++)
            if (node->neighbors[side].present &&
                (side == TACMAG_SIDE_EAST || side == TACMAG_SIDE_SOUTH))
                node->report_mask |= (uint8_t)(1u << side);
    }
    if (node->report_repeat_mask &&
        (int32_t)(now - node->report_repeat_ms) >= 0) {
        node->report_mask |= node->report_repeat_mask;
        node->report_repeat_mask = 0;
    }

    if (node->ack_pending &&
        (int32_t)(now - node->ack_deadline_ms) >= 0) {
        if (node->ack_retries_left > 0) {
            node->ack_retries_left--;
            node->stat_ack_retries++;
            send_wire(node, node->ack_side_mask, node->ack_wire,
                      node->ack_wire_len);
            node->ack_deadline_ms = now + TACMAG_ACK_TIMEOUT_MS;
        } else {
            node->ack_pending = false;
            node->stat_ack_timeouts++;
        }
    }

    if (tacmag_light_render(&node->light, now, &r, &g, &b))
        node->hal.led_set(node->hal.ctx, r, g, b);
}

uint8_t tacmag_node_neighbor_mask(const tacmag_node_t *node)
{
    uint8_t mask = 0;
    int side;
    for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++) {
        if (node->neighbors[side].present)
            mask |= (uint8_t)(1u << side);
    }
    return mask;
}

void tacmag_node_usb(tacmag_node_t *node, uint16_t budget_ma, bool connected,
                     void *ctx, void (*write)(void *, const uint8_t *, size_t))
{
    node->usb_gateway = true;
    node->usb_budget_ma = budget_ma;
    node->usb_connected = connected;
    node->usb_ctx = ctx;
    node->usb_write = write;
    if (node->state == TACMAG_NODE_ACTIVE)
        send_hello(node);
}

bool tacmag_node_usb_request(tacmag_node_t *node, const tacmag_frame_t *request)
{
    if (!request || !node->usb_gateway || !node->usb_connected ||
        node->state != TACMAG_NODE_ACTIVE || !node->usb_write) return false;
    if (request->type == TACMAG_MSG_HELLO && !request->payload_len && !request->dst) {
        /* Descubrimiento local. La respuesta identifica pasarela y maestro. */
        tacmag_frame_t info = {.type=TACMAG_MSG_HELLO, .src=node->id, .ttl=1,
                               .seq=request->seq, .payload_len=4};
        uint8_t wire[TACMAG_MAX_WIRE];
        size_t len;
        for (unsigned i=0; i<4; i++)
            info.payload[i] = (uint8_t)(node->coordinator_id >> (8*i));
        if (tacmag_encode(&info,wire,sizeof(wire),&len) == TACMAG_OK)
            node->usb_write(node->usb_ctx,wire,len);
        return true;
    }
    if (!node->coordinator_id || request->dst != node->coordinator_id ||
        request->type < TACMAG_MSG_FILE_BEGIN || request->type >= TACMAG_MSG_FILE_RESULT ||
        request->payload_len < 4 || request->payload_len > TACMAG_MAX_PAYLOAD)
        return false;
    send_own(node, request->type, node->coordinator_id, TACMAG_TTL_DEFAULT,
             TACMAG_FLAG_ACK_REQUESTED, request->payload, request->payload_len,
             uplink_mask(node));
    return true;
}
