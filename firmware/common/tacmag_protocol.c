/* TacMag protocolo binario v0 — implementación portable C99. */
#include "tacmag_protocol.h"

#include <string.h>

bool tacmag_accept_power(tacmag_power_order_t *order, const tacmag_frame_t *frame,
                         uint32_t now)
{
    /* Comparación circular de 16 bits. Un salto de media vuelta es
     * ambiguo. Solo un mensaje aceptado prolonga la ventana, para que
     * un reinicio con otra semilla no bloquee el flujo indefinidamente. */
    uint16_t delta = (uint16_t)(frame->seq - order->seq);
    if (frame->src == order->src && now - order->accepted_ms < TACMAG_POWER_WINDOW_MS &&
        (!delta || delta >= 0x8000u))
        return false;
    order->src = frame->src;
    order->seq = frame->seq;
    order->accepted_ms = now;
    return true;
}

uint16_t tacmag_crc16(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFFu;
    size_t i;
    int bit;

    if (data == NULL) {
        return crc;
    }
    for (i = 0; i < len; i++) {
        crc = (uint16_t)(crc ^ ((uint16_t)data[i] << 8));
        for (bit = 0; bit < 8; bit++) {
            if (crc & 0x8000u) {
                crc = (uint16_t)((crc << 1) ^ 0x1021u);
            } else {
                crc = (uint16_t)(crc << 1);
            }
        }
    }
    return crc;
}

static void put_u16le(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void put_u32le(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint16_t get_u16le(const uint8_t *p)
{
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t get_u32le(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Generaciones y fotogramas de 16 bits, comparación circular. */
static bool display_newer(uint16_t a, uint16_t b) {
    uint16_t d = (uint16_t)(a - b);
    return d && d < 0x8000u;
}

void tacmag_display_ordinary(tacmag_display_receiver_t *d,
                             const tacmag_frame_t *f, uint32_t now)
{
    if (tacmag_accept_power(&d->ordinary_order, f, now))
        d->pending = false;
}

bool tacmag_display_receive(tacmag_display_receiver_t *d, uint32_t id,
                            const tacmag_frame_t *f, uint32_t now, uint8_t rgba[4])
{
    const uint8_t *p = f->payload;
    uint16_t generation, picture;
    if (f->payload_len < 2) return false;
    generation = get_u16le(p);
    if (f->type == TACMAG_MSG_FRAME_MAP) {
        unsigned i;
        /* Mapa: gen(2), primero(1), IDs(4*n). */
        if (f->payload_len < 7 || (f->payload_len - 3u) % 4u != 0u)
            return false;
        if ((unsigned)p[2] + (f->payload_len - 3u) / 4u > TACMAG_DISPLAY_SLOTS)
            return false;
        for (i = 3; i + 3u < f->payload_len; i += 4) {
            uint8_t slot = (uint8_t)(p[2] + (i - 3u) / 4u);
            if (get_u32le(p + i) != id) continue;
            uint32_t old_src = d->mapping_order.src;
            if (!tacmag_accept_power(&d->mapping_order, f, now)) return false;
            if (!d->mapped || old_src != f->src || d->generation != generation ||
                d->slot != slot) {
                d->mapped = true; d->generation = generation; d->slot = slot;
                d->pending = false; d->presented_valid = false;
            }
            return false;
        }
        return false;
    }
    if (f->payload_len < 4 || !d->mapped || d->mapping_order.src != f->src ||
        generation != d->generation) return false;
    if (d->ordinary_order.src == f->src &&
        now - d->ordinary_order.accepted_ms < TACMAG_POWER_WINDOW_MS &&
        !display_newer(f->seq, d->ordinary_order.seq)) return false;
    picture = get_u16le(p + 2);
    if (d->presented_valid && !display_newer(picture, d->presented_frame))
        return false;
    if (f->type == TACMAG_MSG_FRAME_DATA) {
        unsigned first, count, encoding, index, bits, palette, expected, code;
        const uint8_t *c;
        if (f->payload_len < 8) return false;
        first=p[4]; count=p[5]; encoding=p[6];
        if (!count || first+count > TACMAG_DISPLAY_SLOTS ||
            d->slot < first || d->slot >= first+count) return false;
        index=d->slot-first;
        if (encoding == 0) {
            expected=8+3*count;
            if (f->payload_len != expected) return false;
            c=p+8+3*index;
        } else {
            if (encoding != 1 && encoding != 2 && encoding != 4) return false;
            palette=encoding*3; bits=encoding==1?0:encoding==2?1:2;
            expected=8+palette+(count*bits+7)/8;
            if (f->payload_len != expected) return false;
            code=bits ? (p[8+palette+(index*bits)/8] >> ((index*bits)%8)) &
                        (encoding-1u) : 0u;
            c=p+8+3*code;
        }
        if (d->pending && d->pending_frame != picture &&
            !display_newer(picture, d->pending_frame)) return false;
        memcpy(d->pending_rgba,c,3); d->pending_rgba[3]=p[7];
        d->pending_frame=picture; d->pending=true;
        return false;
    }
    if (f->type != TACMAG_MSG_FRAME_PRESENT || f->payload_len != 4)
        return false;
    if (d->pending && display_newer(d->pending_frame, picture)) return false;
    d->presented_valid=true; d->presented_frame=picture;
    if (!d->pending || d->pending_frame!=picture) {
        d->pending=false; return false;
    }
    memcpy(rgba,d->pending_rgba,4); d->pending=false;
    return true;
}

uint8_t tacmag_display_encode(uint8_t out[TACMAG_MAX_PAYLOAD],
                              uint16_t generation, uint16_t picture,
                              uint8_t first, uint8_t count, uint8_t brightness,
                              const uint8_t rgb[][3], uint8_t *len)
{
    uint8_t palette[4][3]={{0}}, indexes[TACMAG_DISPLAY_SLOTS], n=0, enc=0;
    unsigned i,j,bits,size;
    if (!count || (unsigned)first+count > TACMAG_DISPLAY_SLOTS) { *len=0; return 0; }
    for (i=0;i<count;i++) {
        for(j=0;j<n;j++) if(!memcmp(palette[j],rgb[first+i],3)) break;
        if(j==n) {
            if(n==4) break;
            memcpy(palette[n++],rgb[first+i],3);
        }
        indexes[i]=(uint8_t)j;
    }
    if (i==count) enc=n<=1?1:n<=2?2:4;
    put_u16le(out,generation);put_u16le(out+2,picture);
    out[4]=first;out[6]=enc;out[7]=brightness;
    if(enc) {
        bits=enc==1?0:enc==2?1:2;
        while(8+enc*3+(count*bits+7)/8 > TACMAG_MAX_PAYLOAD) count--;
        memcpy(out+8,palette,enc*3);size=(count*bits+7)/8;
        memset(out+8+enc*3,0,size);
        if(bits) for(i=0;i<count;i++)
            out[8+enc*3+(i*bits)/8]|=(uint8_t)(indexes[i]<<((i*bits)%8));
        *len=(uint8_t)(8+enc*3+size);
    } else {
        if(count>13) count=13;
        memcpy(out+8,rgb[first],3*count);*len=(uint8_t)(8+3*count);
    }
    out[5]=count;return count;
}

/* COBS: elimina los 0x00 para poder usarlo como delimitador de trama. */
static size_t cobs_encode(const uint8_t *in, size_t len, uint8_t *out)
{
    size_t read = 0;
    size_t write = 1;
    size_t code_pos = 0;
    uint8_t code = 1;

    while (read < len) {
        if (in[read] == 0) {
            out[code_pos] = code;
            code_pos = write++;
            code = 1;
            read++;
        } else {
            out[write++] = in[read++];
            code++;
            if (code == 0xFFu) {
                out[code_pos] = code;
                code_pos = write++;
                code = 1;
            }
        }
    }
    out[code_pos] = code;
    return write;
}

static tacmag_status_t cobs_decode(const uint8_t *in, size_t len,
                                   uint8_t *out, size_t out_cap,
                                   size_t *out_len)
{
    size_t read = 0;
    size_t write = 0;

    while (read < len) {
        uint8_t code = in[read++];
        size_t i;

        if (code == 0) {
            return TACMAG_ERR_COBS;
        }
        for (i = 1; i < code; i++) {
            if (read >= len) {
                return TACMAG_ERR_COBS;
            }
            if (write >= out_cap) {
                return TACMAG_ERR_TOO_BIG;
            }
            out[write++] = in[read++];
        }
        if (code != 0xFFu && read < len) {
            if (write >= out_cap) {
                return TACMAG_ERR_TOO_BIG;
            }
            out[write++] = 0;
        }
    }
    *out_len = write;
    return TACMAG_OK;
}

tacmag_status_t tacmag_encode(const tacmag_frame_t *frame,
                              uint8_t *out, size_t out_cap, size_t *out_len)
{
    uint8_t raw[TACMAG_MAX_FRAME];
    size_t raw_len;
    size_t wire_len;
    uint16_t crc;

    if (frame == NULL || out == NULL || out_len == NULL) {
        return TACMAG_ERR_NULL;
    }
    if (frame->payload_len > TACMAG_MAX_PAYLOAD) {
        return TACMAG_ERR_TOO_BIG;
    }

    raw[0] = (uint8_t)((TACMAG_PROTOCOL_VERSION << 4) | (frame->flags & 0x0Fu));
    raw[1] = frame->type;
    put_u32le(&raw[2], frame->src);
    put_u32le(&raw[6], frame->dst);
    put_u16le(&raw[10], frame->seq);
    raw[12] = frame->ttl;
    raw[13] = frame->payload_len;
    if (frame->payload_len > 0) {
        memcpy(&raw[TACMAG_HEADER_SIZE], frame->payload, frame->payload_len);
    }
    raw_len = TACMAG_HEADER_SIZE + frame->payload_len;

    crc = tacmag_crc16(raw, raw_len);
    raw[raw_len++] = (uint8_t)((crc >> 8) & 0xFFu);
    raw[raw_len++] = (uint8_t)(crc & 0xFFu);

    if (out_cap < raw_len + 2u) {
        return TACMAG_ERR_TOO_BIG;
    }
    wire_len = cobs_encode(raw, raw_len, out);
    out[wire_len++] = 0x00u; /* delimitador */
    *out_len = wire_len;
    return TACMAG_OK;
}

tacmag_status_t tacmag_decode(const uint8_t *wire, size_t wire_len,
                              tacmag_frame_t *out_frame)
{
    uint8_t raw[TACMAG_MAX_FRAME];
    size_t raw_len = 0;
    tacmag_status_t st;
    uint16_t expected_crc;
    uint16_t actual_crc;
    uint8_t payload_len;

    if (wire == NULL || out_frame == NULL) {
        return TACMAG_ERR_NULL;
    }
    /* Aceptar con o sin terminador 0x00. */
    if (wire_len > 0 && wire[wire_len - 1] == 0) {
        wire_len--;
    }
    if (wire_len == 0) {
        return TACMAG_ERR_TOO_SMALL;
    }

    st = cobs_decode(wire, wire_len, raw, sizeof(raw), &raw_len);
    if (st != TACMAG_OK) {
        return st;
    }
    if (raw_len < TACMAG_HEADER_SIZE + TACMAG_CRC_SIZE) {
        return TACMAG_ERR_TOO_SMALL;
    }
    if ((raw[0] >> 4) != TACMAG_PROTOCOL_VERSION) {
        return TACMAG_ERR_VERSION;
    }
    payload_len = raw[13];
    if (payload_len > TACMAG_MAX_PAYLOAD ||
        raw_len != TACMAG_HEADER_SIZE + (size_t)payload_len + TACMAG_CRC_SIZE) {
        return TACMAG_ERR_LENGTH;
    }

    expected_crc = (uint16_t)(((uint16_t)raw[raw_len - 2] << 8) | raw[raw_len - 1]);
    actual_crc = tacmag_crc16(raw, raw_len - TACMAG_CRC_SIZE);
    if (expected_crc != actual_crc) {
        return TACMAG_ERR_CRC;
    }

    memset(out_frame, 0, sizeof(*out_frame));
    out_frame->flags = (uint8_t)(raw[0] & 0x0Fu);
    out_frame->type = raw[1];
    out_frame->src = get_u32le(&raw[2]);
    out_frame->dst = get_u32le(&raw[6]);
    out_frame->seq = get_u16le(&raw[10]);
    out_frame->ttl = raw[12];
    out_frame->payload_len = payload_len;
    if (payload_len > 0) {
        memcpy(out_frame->payload, &raw[TACMAG_HEADER_SIZE], payload_len);
    }
    return TACMAG_OK;
}

void tacmag_parser_init(tacmag_parser_t *parser)
{
    if (parser != NULL) {
        memset(parser, 0, sizeof(*parser));
    }
}

bool tacmag_parser_feed(tacmag_parser_t *parser, uint8_t byte,
                        tacmag_frame_t *out_frame)
{
    if (parser == NULL || out_frame == NULL) {
        return false;
    }
    if (byte != 0) {
        if (parser->len < sizeof(parser->buf)) {
            parser->buf[parser->len++] = byte;
        } else {
            parser->overflow = true;
        }
        return false;
    }

    /* Delimitador: fin de trama (o ruido entre tramas). */
    if (parser->len == 0 && !parser->overflow) {
        return false;
    }
    {
        bool ok = false;
        if (!parser->overflow &&
            tacmag_decode(parser->buf, parser->len, out_frame) == TACMAG_OK) {
            parser->frames_ok++;
            ok = true;
        } else {
            parser->frames_bad++;
        }
        parser->len = 0;
        parser->overflow = false;
        return ok;
    }
}

void tacmag_dedup_init(tacmag_dedup_t *dedup)
{
    if (dedup != NULL) {
        memset(dedup, 0, sizeof(*dedup));
    }
}

bool tacmag_dedup_seen_at(tacmag_dedup_t *dedup, uint32_t src, uint16_t seq,
                          uint32_t now_ms)
{
    uint8_t i;

    if (dedup == NULL) {
        return false;
    }
    for (i = 0; i < dedup->used; i++) {
        if (dedup->src[i] == src && dedup->seq[i] == seq) {
            if ((uint32_t)(now_ms - dedup->seen_ms[i]) <=
                TACMAG_DEDUP_EXPIRY_MS) {
                return true;
            }
            /* Caducada: misma (src,seq) de un nodo reiniciado o de un
             * wrap de secuencia; se renueva en su sitio. */
            dedup->seen_ms[i] = now_ms;
            return false;
        }
    }
    dedup->src[dedup->next] = src;
    dedup->seq[dedup->next] = seq;
    dedup->seen_ms[dedup->next] = now_ms;
    dedup->next = (uint8_t)((dedup->next + 1u) % TACMAG_DEDUP_ENTRIES);
    if (dedup->used < TACMAG_DEDUP_ENTRIES) {
        dedup->used++;
    }
    return false;
}

bool tacmag_dedup_seen(tacmag_dedup_t *dedup, uint32_t src, uint16_t seq)
{
    /* Sin reloj no hay caducidad: seen_ms queda a 0 y now a 0. */
    return tacmag_dedup_seen_at(dedup, src, seq, 0);
}

/* --- Payloads --- */

size_t tacmag_payload_hello(uint8_t *out, uint8_t role,
                            uint8_t fw_major, uint8_t fw_minor,
                            uint8_t neighbor_mask)
{
    out[0] = role;
    out[1] = fw_major;
    out[2] = fw_minor;
    out[3] = neighbor_mask;
    return 4;
}

size_t tacmag_payload_heartbeat(uint8_t *out, uint32_t uptime_s,
                                uint8_t neighbor_mask)
{
    put_u32le(out, uptime_s);
    out[4] = neighbor_mask;
    return 5;
}

size_t tacmag_payload_ack(uint8_t *out, uint16_t acked_seq, uint32_t acked_src)
{
    put_u16le(out, acked_seq);
    put_u32le(&out[2], acked_src);
    return 6;
}

/* Longitud base del payload de una orden de luz; tras ella puede ir
 * la ruta por origen [saltos][lados a 2 bits] que adjunta el maestro. */
int tacmag_light_payload_base(uint8_t type)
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
int tacmag_consume_source_route(tacmag_frame_t *fwd)
{
    int base = tacmag_light_payload_base(fwd->type);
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

size_t tacmag_payload_neighbor(uint8_t *out, uint8_t side, bool connected,
                               uint32_t neighbor_id)
{
    out[0] = side;
    out[1] = connected ? 1u : 0u;
    put_u32le(&out[2], neighbor_id);
    return 6;
}

size_t tacmag_payload_touch(uint8_t *out, bool pressed, uint16_t held_ms,
                            uint8_t boot_epoch)
{
    out[0] = pressed ? 1u : 0u;
    if (held_ms > 4095u)
        held_ms = 4095u;
    put_u16le(&out[1],
              (uint16_t)(held_ms | ((uint16_t)(boot_epoch & 0xFu) << 12)));
    return 3;
}

size_t tacmag_payload_light(uint8_t *out, uint8_t r, uint8_t g, uint8_t b,
                            uint8_t brightness)
{
    out[0] = r;
    out[1] = g;
    out[2] = b;
    out[3] = brightness;
    return 4;
}

size_t tacmag_payload_timed(uint8_t *out, uint8_t r, uint8_t g, uint8_t b,
                            uint8_t brightness, uint16_t period_ms,
                            uint16_t phase_ms)
{
    out[0] = r;
    out[1] = g;
    out[2] = b;
    out[3] = brightness;
    put_u16le(&out[4], period_ms);
    put_u16le(&out[6], phase_ms);
    return 8;
}

size_t tacmag_payload_pattern(uint8_t *out, uint8_t pattern, uint8_t brightness)
{
    out[0] = pattern;
    out[1] = brightness;
    return 2;
}

size_t tacmag_payload_error(uint8_t *out, uint8_t code, uint16_t detail)
{
    out[0] = code;
    put_u16le(&out[1], detail);
    return 3;
}

size_t tacmag_payload_power(uint8_t *out, uint16_t rail_mv, uint8_t battery_pct)
{
    put_u16le(out, rail_mv);
    out[2] = battery_pct;
    return 3;
}
