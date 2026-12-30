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
 * reintento (sustituye a la anterior, como manda v0). */
static void send_frame(tacmag_node_t *node, tacmag_frame_t *frame, uint8_t side_mask)
{
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t len = 0;
    if (tacmag_encode(frame, wire, sizeof(wire), &len) != TACMAG_OK)
        return;
    send_wire(node, side_mask, wire, len);
    if (frame->flags & TACMAG_FLAG_ACK_REQUESTED) {
        memcpy(node->ack_wire, wire, len);
        node->ack_wire_len = len;
        node->ack_seq = frame->seq;
        node->ack_side_mask = side_mask;
        node->ack_retries_left = TACMAG_ACK_MAX_RETRIES;
        node->ack_deadline_ms = now_of(node) + TACMAG_ACK_TIMEOUT_MS;
        node->ack_pending = true;
    }
}

static void send_own(tacmag_node_t *node, uint8_t type, uint32_t dst, uint8_t ttl,
                     uint8_t flags, const uint8_t *payload, uint8_t payload_len,
                     uint8_t side_mask)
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
    uint8_t payload[8];
    size_t len = tacmag_payload_hello(payload, TACMAG_ROLE_SLAVE,
                                      TACMAG_FW_MAJOR, TACMAG_FW_MINOR,
                                      tacmag_node_neighbor_mask(node));
    send_own(node, TACMAG_MSG_HELLO, TACMAG_ID_BROADCAST, TACMAG_TTL_LINK_LOCAL,
             0, payload, (uint8_t)len, TACMAG_ALL_SIDES_MASK);
    node->last_hello_ms = now_of(node);
}

static void send_heartbeat(tacmag_node_t *node)
{
    uint8_t payload[8];
    uint32_t uptime_s = (now_of(node) - node->boot_ms) / 1000u;
    size_t len = tacmag_payload_heartbeat(payload, uptime_s,
                                          tacmag_node_neighbor_mask(node));
    send_own(node, TACMAG_MSG_HEARTBEAT, TACMAG_ID_BROADCAST,
             TACMAG_TTL_LINK_LOCAL, 0, payload, (uint8_t)len,
             TACMAG_ALL_SIDES_MASK);
    node->last_heartbeat_ms = now_of(node);
}

static void send_neighbor_event(tacmag_node_t *node, tacmag_side_t side,
                                bool connected, uint32_t neighbor_id)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_neighbor(payload, (uint8_t)side, connected,
                                         neighbor_id);
    if (connected && !node->coordinator_id)
        return; /* se reporta al aprender el coordinador, sin inundar */
    if (connected && node->coordinator_side >= 0)
        send_own(node, TACMAG_MSG_NEIGHBOR, node->coordinator_id,
                 TACMAG_TTL_DEFAULT, 0, payload, (uint8_t)len,
                 (uint8_t)(1u << node->coordinator_side));
    else
        send_own(node, TACMAG_MSG_NEIGHBOR,
                 node->coordinator_id ? node->coordinator_id
                                      : TACMAG_ID_BROADCAST,
                 TACMAG_TTL_DEFAULT, 0, payload, (uint8_t)len,
                 TACMAG_ALL_SIDES_MASK);
}

static void send_ack(tacmag_node_t *node, tacmag_side_t side,
                     const tacmag_frame_t *acked)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_ack(payload, acked->seq, acked->src);
    send_own(node, TACMAG_MSG_ACK, acked->src, TACMAG_TTL_LINK_LOCAL,
             TACMAG_FLAG_IS_ACK, payload, (uint8_t)len,
             (uint8_t)(1u << side));
}

static uint16_t payload_u16(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

/* Órdenes de luz dirigidas a este píxel (o broadcast). */
static void apply_light_order(tacmag_node_t *node, const tacmag_frame_t *frame)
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

static void handle_frame(tacmag_node_t *node, tacmag_side_t side,
                         tacmag_frame_t *frame)
{
    uint32_t now = now_of(node);
    bool for_me = frame->dst == node->id;
    bool broadcast = frame->dst == TACMAG_ID_BROADCAST;

    /* Solo las tramas de enlace local (HELLO/HEARTBEAT/ACK, nunca
     * reenviadas) marcan vecino físico en ese lado: una trama
     * reenviada conserva el src del origen lejano, y tomarlo por
     * vecino inventa aristas falsas en el grafo del maestro. */
    if (frame->src != 0 && frame->src != node->id &&
        !(frame->flags & TACMAG_FLAG_FORWARDED) &&
        (frame->type == TACMAG_MSG_HELLO ||
         frame->type == TACMAG_MSG_HEARTBEAT ||
         frame->type == TACMAG_MSG_ACK)) {
        tacmag_neighbor_t *nb = &node->neighbors[side];
        bool is_new = !nb->present || nb->id != frame->src;
        nb->present = true;
        nb->id = frame->src;
        nb->last_seen_ms = now;
        /* Vecino físico nuevo: avisar también con el HELLO de
         * arranque; si no, la arista solo se reporta cuando el
         * otro lado manda su siguiente HEARTBEAT (~1 s tarde). */
        if (is_new)
            send_neighbor_event(node, side, true, frame->src);
    }

    /* ACK de enlace: confirma nuestro pendiente y no se reenvía. */
    if (frame->type == TACMAG_MSG_ACK) {
        if (node->ack_pending && frame->payload_len >= 2 &&
            payload_u16(frame->payload) == node->ack_seq)
            node->ack_pending = false;
        return;
    }

    /* Aprender coordinador del HELLO de maestro/USB (solo enlace local;
     * a más de un salto los toques van en broadcast, limitación v0). */
    if (frame->type == TACMAG_MSG_HELLO && frame->payload_len >= 1 &&
        (frame->payload[0] == TACMAG_ROLE_MASTER ||
         frame->payload[0] == TACMAG_ROLE_USB)) {
        bool is_new_coordinator = node->coordinator_id != frame->src;
        /* El anuncio llega reenviado (TTL decreciente): el lado de
         * llegada con mayor TTL es el camino más corto al maestro. */
        if (is_new_coordinator || frame->ttl >= node->coordinator_ttl) {
            node->coordinator_id = frame->src;
            node->coordinator_side = (int8_t)side;
            node->coordinator_ttl = frame->ttl;
        }
        if (is_new_coordinator) {
            int i;
            for (i = 0; i < (int)TACMAG_SIDE_COUNT; i++)
                if (node->neighbors[i].present)
                    send_neighbor_event(node, (tacmag_side_t)i, true,
                                        node->neighbors[i].id);
        }
    }

    /* Confirmar al vecino directo si lo pidió y nos concierne. */
    if ((frame->flags & TACMAG_FLAG_ACK_REQUESTED) && (for_me || broadcast))
        send_ack(node, side, frame);

    if (for_me || broadcast)
        apply_light_order(node, frame);

    /* Reenvío salto a salto: no si es solo para mí, sin TTL o ya visto. */
    if (!for_me && frame->ttl > 1 &&
        !tacmag_dedup_seen(&node->dedup, frame->src, frame->seq)) {
        tacmag_frame_t fwd = *frame;
        uint8_t mask = (uint8_t)(TACMAG_ALL_SIDES_MASK & ~(1u << side));
        fwd.ttl = (uint8_t)(frame->ttl - 1u);
        fwd.flags = (uint8_t)((fwd.flags & ~TACMAG_FLAG_ACK_REQUESTED) |
                              TACMAG_FLAG_FORWARDED);
        /* Hacia el coordinador se sube por el padre, sin inundar. */
        if (node->coordinator_id && frame->dst == node->coordinator_id &&
            node->coordinator_side >= 0 &&
            (int)side != node->coordinator_side)
            mask = (uint8_t)(1u << node->coordinator_side);
        send_frame(node, &fwd, mask);
        node->stat_forwarded++;
    }
}

void tacmag_node_init(tacmag_node_t *node, const tacmag_hal_t *hal, uint32_t id)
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

void tacmag_node_set_power(tacmag_node_t *node, bool powered)
{
    if (!powered) {
        node->state = TACMAG_NODE_OFF;
        node->ack_pending = false;
        node->coordinator_id = 0;
        node->coordinator_side = -1;
        node->coordinator_ttl = 0;
        memset(node->neighbors, 0, sizeof(node->neighbors));
        tacmag_light_off(&node->light);
        node->hal.led_set(node->hal.ctx, 0, 0, 0);
        return;
    }
    node->state = TACMAG_NODE_ACTIVE;
    node->boot_ms = now_of(node);
    send_hello(node);
    send_heartbeat(node);
}

void tacmag_node_rx_byte(tacmag_node_t *node, tacmag_side_t side, uint8_t byte)
{
    tacmag_frame_t frame;
    if (node->state != TACMAG_NODE_ACTIVE)
        return; /* sin energía no se participa ni se reenvía */
    if (tacmag_parser_feed(&node->parsers[side], byte, &frame))
        handle_frame(node, side, &frame);
}

void tacmag_node_touch(tacmag_node_t *node, bool pressed, uint16_t held_ms)
{
    uint8_t payload[8];
    size_t len;
    uint32_t dst;
    if (node->state != TACMAG_NODE_ACTIVE)
        return;
    len = tacmag_payload_touch(payload, pressed, held_ms);
    dst = node->coordinator_id ? node->coordinator_id : TACMAG_ID_BROADCAST;
    send_own(node, TACMAG_MSG_TOUCH, dst, TACMAG_TTL_DEFAULT,
             TACMAG_FLAG_ACK_REQUESTED, payload, (uint8_t)len,
             (node->coordinator_id && node->coordinator_side >= 0)
                 ? (uint8_t)(1u << node->coordinator_side)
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

    if (now - node->last_hello_ms >= TACMAG_HELLO_PERIOD_MS)
        send_hello(node);
    if (now - node->last_heartbeat_ms >= TACMAG_HEARTBEAT_PERIOD_MS)
        send_heartbeat(node);

    for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++) {
        tacmag_neighbor_t *nb = &node->neighbors[side];
        if (nb->present && now - nb->last_seen_ms >= TACMAG_NEIGHBOR_TIMEOUT_MS) {
            uint32_t lost = nb->id;
            nb->present = false;
            nb->id = 0;
            if (lost == node->coordinator_id) {
                node->coordinator_id = 0;
                node->coordinator_side = -1;
                node->coordinator_ttl = 0;
            }
            send_neighbor_event(node, (tacmag_side_t)side, false, lost);
        }
    }

    if (node->ack_pending && now >= node->ack_deadline_ms) {
        if (node->ack_retries_left > 0) {
            node->ack_retries_left--;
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
