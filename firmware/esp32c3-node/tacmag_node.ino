/*
 * TacMag — firmware de nodo para ESP32-C3 (prototipo, Arduino-ESP32).
 *
 * El mismo código sirve para maestro y esclavos; el rol se fija en
 * tacmag_config.h (TACMAG_IS_MASTER). El maestro de esta primera versión
 * no ejecuta Lua todavía: coordina una demo mínima (toque en un esclavo ->
 * cambia su color) para validar enlace, alimentación y tacto con hardware
 * real. El intérprete Lua y la API tacmag irán encima de este transporte.
 *
 * Requisitos de compilación (a verificar con la placa concreta):
 *  - Arduino-ESP32 core 3.x, placa "ESP32C3 Dev Module" o equivalente.
 *  - "USB CDC On Boot: Enabled" para ver Serial por el USB-C nativo.
 *  - Los archivos de ../common (tacmag_protocol.h/.c) deben estar junto al
 *    sketch o en la ruta de includes; ver firmware/README.md.
 *  - neopixelWrite() viene en el core (driver RMT), sin librerías extra.
 *
 * Enlace entre vecinos: serie semidúplex open-drain por bit-banging a
 * TACMAG_LINK_BAUD, un hilo de datos por lado, reposo en alto con pull-up
 * externo. Recepción por interrupción de flanco de bajada (bit de start) y
 * muestreo temporizado dentro de la ISR: a 19200 baudios una trama de un
 * byte bloquea ~0,5 ms, aceptable para el prototipo pero a revisar si el
 * LED o el tacto se resienten.
 */

#include <Arduino.h>
#include <string.h>

#include "tacmag_config.h"
#include "tacmag_protocol.h"

/* ------------------------------------------------------------------ */
/* Estado global del nodo                                              */
/* ------------------------------------------------------------------ */

static const uint8_t kNeighborPins[4] = {
    TACMAG_PIN_NEIGHBOR_NORTH, TACMAG_PIN_NEIGHBOR_EAST,
    TACMAG_PIN_NEIGHBOR_SOUTH, TACMAG_PIN_NEIGHBOR_WEST};

static uint32_t g_node_id = 0;
static uint16_t g_next_seq = 1;
static uint32_t g_coordinator_id = 0; /* 0 = aún no descubierto */
static tacmag_dedup_t g_dedup;

struct Neighbor {
    bool present;
    uint32_t id;
    uint32_t last_seen_ms;
    tacmag_parser_t parser;
    /* Cola de bytes recibidos por la ISR, consumida en loop(). */
    volatile uint8_t rx_buf[128];
    volatile uint8_t rx_head;
    volatile uint8_t rx_tail;
    volatile bool rx_overflow;
};
static Neighbor g_neighbors[4];

/* Orden de luz vigente (animación local no bloqueante). */
enum LightMode { LIGHT_OFF, LIGHT_FIXED, LIGHT_BLINK, LIGHT_BREATHE, LIGHT_PATTERN };
static LightMode g_light_mode = LIGHT_OFF;
static uint8_t g_r = 0, g_g = 0, g_b = 0;
static uint8_t g_brightness = 64;
static uint8_t g_brightness_limit = TACMAG_DEFAULT_BRIGHTNESS_LIMIT;
static uint16_t g_period_ms = 1000;
static uint16_t g_phase_ms = 0;
static uint8_t g_pattern = TACMAG_PATTERN_NONE;
static uint32_t g_light_since_ms = 0;

/* Mensaje pendiente de ACK de enlace (uno cada vez en v0). */
struct PendingAck {
    bool active;
    uint8_t side;
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t wire_len;
    uint16_t seq;
    uint32_t sent_ms;
    uint8_t retries_left;
};
static PendingAck g_pending_ack;

/* Toque con antirrebote. */
static bool g_touch_state = false;
static uint32_t g_touch_changed_ms = 0;
static uint32_t g_touch_pressed_ms = 0;

static uint32_t g_last_heartbeat_ms = 0;
static uint32_t g_last_hello_ms = 0;

/* Demo del maestro: color que toca asignar al siguiente esclavo tocado. */
static uint8_t g_demo_color_index = 0;

/* ------------------------------------------------------------------ */
/* Utilidades                                                          */
/* ------------------------------------------------------------------ */

static uint8_t neighbor_mask(void)
{
    uint8_t mask = 0;
    for (int side = 0; side < 4; side++) {
        if (g_neighbors[side].present) {
            mask |= (uint8_t)(1u << side);
        }
    }
    return mask;
}

static void log_frame(const char *what, const tacmag_frame_t *f, int side)
{
    Serial.printf("[tacmag] %s lado=%d tipo=0x%02x src=%08lx dst=%08lx seq=%u ttl=%u\n",
                  what, side, f->type, (unsigned long)f->src,
                  (unsigned long)f->dst, f->seq, f->ttl);
}

/* ------------------------------------------------------------------ */
/* Enlace físico: bit-banging semidúplex open-drain                    */
/* ------------------------------------------------------------------ */

static const uint32_t kBitUs = 1000000u / TACMAG_LINK_BAUD;

/* Open-drain emulado: para un 0 se tira a masa; para un 1 se suelta la
 * línea y el pull-up externo la sube. Nunca se fuerza un 1 en alto, así
 * dos vecinos hablando a la vez no se pelean eléctricamente. */
static void line_drive_low(uint8_t pin)
{
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
}

static void line_release(uint8_t pin)
{
    pinMode(pin, INPUT); /* pull-up externo de 4,7 k a 3,3 V */
}

static bool wait_until_us(uint32_t target_us)
{
    /* Espera activa corta (decenas de microsegundos). */
    while ((int32_t)(micros() - target_us) < 0) {
    }
    return true;
}

/* Transmite un byte 8N1. Devuelve false si detecta colisión (la línea
 * sigue baja cuando nosotros la hemos soltado: otro está hablando). */
static bool link_send_byte(uint8_t pin, uint8_t byte)
{
    uint32_t t = micros();
    /* Bit de start. */
    line_drive_low(pin);
    t += kBitUs;
    wait_until_us(t);
    for (int i = 0; i < 8; i++) {
        if (byte & (1u << i)) {
            line_release(pin);
            /* Comprobación de colisión a mitad de bit. */
            wait_until_us(t + kBitUs / 2);
            if (digitalRead(pin) == LOW) {
                return false;
            }
        } else {
            line_drive_low(pin);
        }
        t += kBitUs;
        wait_until_us(t);
    }
    /* Bit de stop: soltar y esperar. */
    line_release(pin);
    t += kBitUs;
    wait_until_us(t);
    return digitalRead(pin) == HIGH;
}

static bool link_send_wire(uint8_t side, const uint8_t *wire, size_t len)
{
    uint8_t pin = kNeighborPins[side];

    /* Escuchar antes de hablar: si la línea está baja, alguien transmite
     * o el contacto está haciendo cosas raras; esperar un poco al azar. */
    uint32_t deadline = millis() + 30;
    while (digitalRead(pin) == LOW && (int32_t)(millis() - deadline) < 0) {
        delayMicroseconds(200);
    }
    if (digitalRead(pin) == LOW) {
        return false;
    }
    delayMicroseconds((uint32_t)random(0, 1500)); /* backoff anti-colisión */

    noInterrupts();
    bool ok = true;
    for (size_t i = 0; i < len && ok; i++) {
        ok = link_send_byte(pin, wire[i]);
    }
    line_release(pin);
    interrupts();
    return ok;
}

/* ISR de recepción: flanco de bajada = bit de start. Se muestrean los 8
 * bits de datos y el stop con esperas activas; el byte va a la cola. */
static void IRAM_ATTR neighbor_isr(void *arg)
{
    int side = (int)(intptr_t)arg;
    uint8_t pin = kNeighborPins[side];
    Neighbor &n = g_neighbors[side];

    /* Mitad del bit de start: confirmar que sigue bajo. */
    delayMicroseconds(kBitUs / 2);
    if (digitalRead(pin) != LOW) {
        return; /* ruido / rebote de contacto */
    }
    uint8_t byte = 0;
    for (int i = 0; i < 8; i++) {
        delayMicroseconds(kBitUs);
        if (digitalRead(pin) == HIGH) {
            byte |= (uint8_t)(1u << i);
        }
    }
    delayMicroseconds(kBitUs); /* stop */
    if (digitalRead(pin) != HIGH) {
        return; /* framing error: descartar */
    }
    uint8_t next = (uint8_t)((n.rx_head + 1u) % sizeof(n.rx_buf));
    if (next == n.rx_tail) {
        n.rx_overflow = true;
        return;
    }
    n.rx_buf[n.rx_head] = byte;
    n.rx_head = next;
}

/* ------------------------------------------------------------------ */
/* Envío de tramas                                                     */
/* ------------------------------------------------------------------ */

static bool send_frame_on_side(uint8_t side, tacmag_frame_t *frame)
{
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t wire_len = 0;
    if (tacmag_encode(frame, wire, sizeof(wire), &wire_len) != TACMAG_OK) {
        return false;
    }
    bool ok = link_send_wire(side, wire, wire_len);
    if (ok && (frame->flags & TACMAG_FLAG_ACK_REQUESTED) &&
        frame->type != TACMAG_MSG_ACK) {
        g_pending_ack.active = true;
        g_pending_ack.side = side;
        memcpy(g_pending_ack.wire, wire, wire_len);
        g_pending_ack.wire_len = wire_len;
        g_pending_ack.seq = frame->seq;
        g_pending_ack.sent_ms = millis();
        g_pending_ack.retries_left = TACMAG_ACK_RETRIES;
    }
    return ok;
}

/* Envía por todos los lados con vecino (o todos si aún no sabemos),
 * excepto opcionalmente el lado de llegada al reenviar. */
static void broadcast_frame(tacmag_frame_t *frame, int except_side)
{
    for (int side = 0; side < 4; side++) {
        if (side == except_side) {
            continue;
        }
        send_frame_on_side((uint8_t)side, frame);
    }
}

static tacmag_frame_t make_frame(uint8_t type, uint32_t dst, uint8_t ttl,
                                 uint8_t flags)
{
    tacmag_frame_t f;
    memset(&f, 0, sizeof(f));
    f.flags = flags;
    f.type = type;
    f.src = g_node_id;
    f.dst = dst;
    f.seq = g_next_seq++;
    f.ttl = ttl;
    return f;
}

static void send_hello(int only_side)
{
    tacmag_frame_t f = make_frame(TACMAG_MSG_HELLO, TACMAG_ID_BROADCAST,
                                  TACMAG_TTL_LINK_LOCAL, 0);
    f.payload_len = (uint8_t)tacmag_payload_hello(
        f.payload,
        TACMAG_IS_MASTER ? TACMAG_ROLE_MASTER : TACMAG_ROLE_SLAVE, 0, 1,
        neighbor_mask());
    if (only_side >= 0) {
        send_frame_on_side((uint8_t)only_side, &f);
    } else {
        broadcast_frame(&f, -1);
    }
}

static void send_heartbeat(void)
{
    tacmag_frame_t f = make_frame(TACMAG_MSG_HEARTBEAT, TACMAG_ID_BROADCAST,
                                  TACMAG_TTL_LINK_LOCAL, 0);
    f.payload_len = (uint8_t)tacmag_payload_heartbeat(
        f.payload, millis() / 1000u, neighbor_mask());
    broadcast_frame(&f, -1);
}

static void send_ack(uint8_t side, const tacmag_frame_t *acked)
{
    tacmag_frame_t f = make_frame(TACMAG_MSG_ACK, acked->src,
                                  TACMAG_TTL_LINK_LOCAL, TACMAG_FLAG_IS_ACK);
    f.payload_len =
        (uint8_t)tacmag_payload_ack(f.payload, acked->seq, acked->src);
    send_frame_on_side(side, &f);
}

static void send_touch(bool pressed, uint16_t held_ms)
{
    uint32_t dst = g_coordinator_id != 0 ? g_coordinator_id
                                         : TACMAG_ID_BROADCAST;
    tacmag_frame_t f = make_frame(TACMAG_MSG_TOUCH, dst, TACMAG_TTL_DEFAULT,
                                  TACMAG_FLAG_ACK_REQUESTED);
    f.payload_len = (uint8_t)tacmag_payload_touch(f.payload, pressed, held_ms);
    broadcast_frame(&f, -1);
    /* El maestro también procesa su propio toque localmente. */
    if (TACMAG_IS_MASTER && pressed) {
        extern void master_on_touch(uint32_t pixel_id);
        master_on_touch(g_node_id);
    }
}

static void send_light_order(uint32_t dst, uint8_t r, uint8_t g, uint8_t b)
{
    tacmag_frame_t f = make_frame(TACMAG_MSG_LIGHT, dst, TACMAG_TTL_DEFAULT,
                                  TACMAG_FLAG_ACK_REQUESTED);
    f.payload_len = (uint8_t)tacmag_payload_light(f.payload, r, g, b, 160);
    broadcast_frame(&f, -1);
}

/* ------------------------------------------------------------------ */
/* LED y animaciones locales                                           */
/* ------------------------------------------------------------------ */

static void apply_light_order(const tacmag_frame_t *f)
{
    g_light_since_ms = millis();
    switch (f->type) {
    case TACMAG_MSG_LIGHT:
        if (f->payload_len >= 4) {
            g_r = f->payload[0];
            g_g = f->payload[1];
            g_b = f->payload[2];
            g_brightness = f->payload[3];
            g_light_mode = LIGHT_FIXED;
        }
        break;
    case TACMAG_MSG_BLINK:
    case TACMAG_MSG_BREATHE:
        if (f->payload_len >= 8) {
            g_r = f->payload[0];
            g_g = f->payload[1];
            g_b = f->payload[2];
            g_brightness = f->payload[3];
            g_period_ms = (uint16_t)(f->payload[4] | (f->payload[5] << 8));
            g_phase_ms = (uint16_t)(f->payload[6] | (f->payload[7] << 8));
            g_light_mode =
                (f->type == TACMAG_MSG_BLINK) ? LIGHT_BLINK : LIGHT_BREATHE;
        }
        break;
    case TACMAG_MSG_PATTERN:
        if (f->payload_len >= 2) {
            g_pattern = f->payload[0];
            g_brightness = f->payload[1];
            g_light_mode = LIGHT_PATTERN;
        }
        break;
    case TACMAG_MSG_OFF:
        g_light_mode = LIGHT_OFF;
        break;
    case TACMAG_MSG_BRIGHTNESS_LIMIT:
        if (f->payload_len >= 1) {
            g_brightness_limit = f->payload[0];
        }
        break;
    default:
        break;
    }
}

static void render_led(void)
{
    uint32_t now = millis();
    uint32_t elapsed = now - g_light_since_ms;
    uint8_t level = 0; /* 0-255 sobre el color vigente */
    uint8_t r = g_r, g = g_g, b = g_b;

    switch (g_light_mode) {
    case LIGHT_OFF:
        level = 0;
        break;
    case LIGHT_FIXED:
        level = 255;
        break;
    case LIGHT_BLINK: {
        uint32_t period = g_period_ms == 0 ? 1000 : g_period_ms;
        uint32_t t = (elapsed + g_phase_ms) % period;
        level = (t < period / 2) ? 255 : 0;
        break;
    }
    case LIGHT_BREATHE: {
        uint32_t period = g_period_ms == 0 ? 2000 : g_period_ms;
        uint32_t t = (elapsed + g_phase_ms) % period;
        uint32_t half = period / 2;
        uint32_t v = (t < half) ? (t * 255u / half)
                                : ((period - t) * 255u / half);
        level = (uint8_t)v;
        break;
    }
    case LIGHT_PATTERN:
        if (g_pattern == TACMAG_PATTERN_SOS) {
            /* SOS en Morse: unidad 180 ms, ciclo completo ~5,4 s. */
            static const uint8_t units[] = {1, 1, 1, 3, 3, 3, 1, 1, 1};
            uint32_t t = (elapsed / 180u) % 30u;
            uint32_t acc = 0;
            level = 0;
            r = 255; g = 180; b = 0;
            for (int i = 0; i < 9; i++) {
                if (t >= acc && t < acc + units[i]) {
                    level = 255;
                }
                acc += units[i] + 1u;
                if (i == 2 || i == 5) {
                    acc += 2u; /* pausa entre letras */
                }
            }
        } else if (g_pattern == TACMAG_PATTERN_TRAFFIC) {
            uint32_t t = (elapsed / 900u) % 3u;
            r = (t == 0) ? 255 : (t == 1 ? 255 : 0);
            g = (t == 0) ? 0 : (t == 1 ? 160 : 255);
            b = 0;
            level = 255;
        } else if (g_pattern == TACMAG_PATTERN_WARM) {
            r = 255; g = 170; b = 80;
            level = 255;
        }
        break;
    }

    uint8_t out_r = (uint8_t)(((uint32_t)r * level / 255u) * g_brightness / 255u *
                              g_brightness_limit / 255u);
    uint8_t out_g = (uint8_t)(((uint32_t)g * level / 255u) * g_brightness / 255u *
                              g_brightness_limit / 255u);
    uint8_t out_b = (uint8_t)(((uint32_t)b * level / 255u) * g_brightness / 255u *
                              g_brightness_limit / 255u);
    neopixelWrite(TACMAG_PIN_LED, out_r, out_g, out_b);
}

/* ------------------------------------------------------------------ */
/* Lógica del maestro (demo mínima, pre-Lua)                           */
/* ------------------------------------------------------------------ */

void master_on_touch(uint32_t pixel_id)
{
    static const uint8_t colors[][3] = {
        {0, 200, 255}, {255, 80, 160}, {120, 255, 120},
        {255, 180, 0}, {180, 120, 255}, {0, 0, 0}};
    const uint8_t *c = colors[g_demo_color_index % 6];
    g_demo_color_index++;
    Serial.printf("[tacmag] maestro: toque de %08lx -> color %u\n",
                  (unsigned long)pixel_id, g_demo_color_index);
    if (pixel_id == g_node_id) {
        tacmag_frame_t f;
        memset(&f, 0, sizeof(f));
        f.type = TACMAG_MSG_LIGHT;
        f.payload_len =
            (uint8_t)tacmag_payload_light(f.payload, c[0], c[1], c[2], 160);
        apply_light_order(&f);
    } else {
        send_light_order(pixel_id, c[0], c[1], c[2]);
    }
}

/* ------------------------------------------------------------------ */
/* Recepción y reenvío                                                 */
/* ------------------------------------------------------------------ */

static void note_neighbor(uint8_t side, uint32_t id)
{
    Neighbor &n = g_neighbors[side];
    bool was_present = n.present;
    n.present = true;
    n.id = id;
    n.last_seen_ms = millis();
    if (!was_present) {
        Serial.printf("[tacmag] vecino nuevo lado=%d id=%08lx\n", side,
                      (unsigned long)id);
        send_hello(side);
    }
}

static void handle_frame(uint8_t side, tacmag_frame_t *f)
{
    if (f->src == g_node_id) {
        return; /* eco de algo nuestro que ha dado la vuelta */
    }
    note_neighbor(side, f->src);

    if (f->flags & TACMAG_FLAG_ACK_REQUESTED) {
        send_ack(side, f);
    }

    bool for_me = (f->dst == g_node_id);
    bool broadcast = (f->dst == TACMAG_ID_BROADCAST);
    bool seen_before = tacmag_dedup_seen(&g_dedup, f->src, f->seq);

    if (!seen_before) {
        switch (f->type) {
        case TACMAG_MSG_HELLO:
            if (f->payload_len >= 1 &&
                (f->payload[0] == TACMAG_ROLE_MASTER ||
                 f->payload[0] == TACMAG_ROLE_USB)) {
                g_coordinator_id = f->src;
            }
            log_frame("hola", f, side);
            break;
        case TACMAG_MSG_HEARTBEAT:
            break; /* ya registrado como vecino vivo */
        case TACMAG_MSG_ACK:
            if (g_pending_ack.active && f->payload_len >= 2) {
                uint16_t acked =
                    (uint16_t)(f->payload[0] | (f->payload[1] << 8));
                if (acked == g_pending_ack.seq) {
                    g_pending_ack.active = false;
                }
            }
            break;
        case TACMAG_MSG_TOUCH:
            log_frame("toque", f, side);
            if (TACMAG_IS_MASTER && f->payload_len >= 1 && f->payload[0]) {
                master_on_touch(f->src);
            }
            break;
        case TACMAG_MSG_LIGHT:
        case TACMAG_MSG_BLINK:
        case TACMAG_MSG_BREATHE:
        case TACMAG_MSG_PATTERN:
        case TACMAG_MSG_OFF:
        case TACMAG_MSG_BRIGHTNESS_LIMIT:
            if (for_me || broadcast) {
                apply_light_order(f);
            }
            break;
        case TACMAG_MSG_ERROR:
            log_frame("error", f, side);
            break;
        default:
            log_frame("desconocido", f, side);
            break;
        }
    }

    /* Reenvío: si no era solo para mí, queda TTL y no lo había visto. */
    if (!seen_before && !for_me && f->ttl > 1) {
        tacmag_frame_t fwd = *f;
        fwd.ttl = (uint8_t)(f->ttl - 1);
        fwd.flags = (uint8_t)(f->flags & ~TACMAG_FLAG_ACK_REQUESTED);
        broadcast_frame(&fwd, side);
    }
}

static void poll_neighbors(void)
{
    for (int side = 0; side < 4; side++) {
        Neighbor &n = g_neighbors[side];
        while (n.rx_tail != n.rx_head) {
            uint8_t byte = n.rx_buf[n.rx_tail];
            n.rx_tail = (uint8_t)((n.rx_tail + 1u) % sizeof(n.rx_buf));
            tacmag_frame_t frame;
            if (tacmag_parser_feed(&n.parser, byte, &frame)) {
                handle_frame((uint8_t)side, &frame);
            }
        }
        if (n.rx_overflow) {
            n.rx_overflow = false;
            Serial.printf("[tacmag] aviso: desborde RX lado=%d\n", side);
        }
        if (n.present &&
            millis() - n.last_seen_ms > TACMAG_NEIGHBOR_TIMEOUT_MS) {
            n.present = false;
            Serial.printf("[tacmag] vecino perdido lado=%d id=%08lx\n", side,
                          (unsigned long)n.id);
            if (n.id == g_coordinator_id) {
                g_coordinator_id = 0;
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* Toque                                                               */
/* ------------------------------------------------------------------ */

static void poll_touch(void)
{
    bool raw = digitalRead(TACMAG_PIN_TOUCH) ==
               (TACMAG_TOUCH_ACTIVE_HIGH ? HIGH : LOW);
    uint32_t now = millis();
    if (raw != g_touch_state && now - g_touch_changed_ms >= 30) {
        g_touch_changed_ms = now;
        g_touch_state = raw;
        if (raw) {
            g_touch_pressed_ms = now;
            send_touch(true, 0);
        } else {
            uint32_t held = now - g_touch_pressed_ms;
            send_touch(false, held > 65535u ? 65535u : (uint16_t)held);
        }
    }
}

/* ------------------------------------------------------------------ */
/* ACK pendiente: reintentos                                           */
/* ------------------------------------------------------------------ */

static void poll_pending_ack(void)
{
    if (!g_pending_ack.active) {
        return;
    }
    if (millis() - g_pending_ack.sent_ms < TACMAG_ACK_TIMEOUT_MS) {
        return;
    }
    if (g_pending_ack.retries_left == 0) {
        Serial.println("[tacmag] aviso: sin ACK tras reintentos");
        g_pending_ack.active = false;
        return;
    }
    g_pending_ack.retries_left--;
    g_pending_ack.sent_ms = millis();
    link_send_wire(g_pending_ack.side, g_pending_ack.wire,
                   g_pending_ack.wire_len);
}

/* ------------------------------------------------------------------ */
/* Arduino                                                             */
/* ------------------------------------------------------------------ */

void setup(void)
{
    Serial.begin(115200);
    delay(200);

    uint64_t mac = ESP.getEfuseMac();
    g_node_id = (uint32_t)(mac & 0xFFFFFFFFu);
    if (g_node_id == TACMAG_ID_BROADCAST) {
        g_node_id = 1;
    }
    if (TACMAG_IS_MASTER) {
        g_coordinator_id = g_node_id;
    }
    tacmag_dedup_init(&g_dedup);
    randomSeed((uint32_t)mac);

    pinMode(TACMAG_PIN_TOUCH, INPUT);
    neopixelWrite(TACMAG_PIN_LED, 0, 0, 0);

    for (int side = 0; side < 4; side++) {
        Neighbor &n = g_neighbors[side];
        memset(&n, 0, sizeof(n));
        tacmag_parser_init(&n.parser);
        line_release(kNeighborPins[side]);
        attachInterruptArg(digitalPinToInterrupt(kNeighborPins[side]),
                           neighbor_isr, (void *)(intptr_t)side, FALLING);
    }

    Serial.printf("[tacmag] nodo %08lx rol=%s baud=%u\n",
                  (unsigned long)g_node_id,
                  TACMAG_IS_MASTER ? "maestro" : "esclavo",
                  (unsigned)TACMAG_LINK_BAUD);
    send_hello(-1);
}

void loop(void)
{
    uint32_t now = millis();

    poll_neighbors();
    poll_touch();
    poll_pending_ack();
    render_led();

    if (now - g_last_heartbeat_ms >= TACMAG_HEARTBEAT_MS) {
        g_last_heartbeat_ms = now;
        send_heartbeat();
    }
    /* HELLO periódico lento: ayuda a descubrir coordinador tras cortes. */
    if (now - g_last_hello_ms >= 5000u) {
        g_last_hello_ms = now;
        send_hello(-1);
    }
    delay(2);
}
