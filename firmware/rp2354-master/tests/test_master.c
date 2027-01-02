/*
 * Tests de escritorio de la lógica portable del maestro.
 * HAL falso: captura lo transmitido por lado y permite inyectar
 * tramas como si llegaran de vecinos/reenvíos.
 */
#include <stdio.h>
#include <string.h>

#include "tacmag_master.h"

static int checks;
static int failures;

#define CHECK(cond)                                                     \
    do {                                                                \
        checks++;                                                       \
        if (!(cond)) {                                                  \
            failures++;                                                 \
            printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond);     \
        }                                                               \
    } while (0)

typedef struct {
    uint32_t now;
    uint8_t tx[4][4096];
    size_t tx_len[4];
    int touches;
    uint32_t last_touch_id;
    int shape_events;
    tacmag_shape_t last_shape;
    int capability_events;
    char last_capability[16];
    bool last_capability_present;
    int local_orders;
    uint8_t last_rgba[4];
} fake_t;

static void fake_tx(void *ctx, tacmag_side_t side,
                    const uint8_t *bytes, size_t len)
{
    fake_t *fake = (fake_t *)ctx;
    if (fake->tx_len[side] + len <= sizeof(fake->tx[side])) {
        memcpy(fake->tx[side] + fake->tx_len[side], bytes, len);
        fake->tx_len[side] += len;
    }
}

static uint32_t fake_now(void *ctx)
{
    return ((fake_t *)ctx)->now;
}

static void fake_local(void *ctx, uint8_t type,
                       const uint8_t *payload, uint8_t payload_len)
{
    fake_t *fake = (fake_t *)ctx;
    if(type==TACMAG_MSG_LIGHT && payload_len>=4) memcpy(fake->last_rgba,payload,4);
    fake->local_orders++;
}

static void fake_touch(void *ctx, const tacmag_master_node_t *pixel,
                       bool pressed, uint16_t held_ms)
{
    fake_t *fake = (fake_t *)ctx;
    (void)held_ms;
    if (pressed) {
        fake->touches++;
        fake->last_touch_id = pixel->id;
    }
}

static void fake_shape(void *ctx, const tacmag_shape_t *shape)
{
    fake_t *fake = (fake_t *)ctx;
    fake->shape_events++;
    fake->last_shape = *shape;
}

static void fake_capability(void *ctx, const char *capability, bool present,
                            uint32_t node_id)
{
    fake_t *fake = (fake_t *)ctx;
    (void)node_id;
    fake->capability_events++;
    strncpy(fake->last_capability, capability,
            sizeof(fake->last_capability) - 1);
    fake->last_capability_present = present;
}

static void make_master(tacmag_master_t *master, fake_t *fake)
{
    tacmag_master_hal_t hal;
    memset(fake, 0, sizeof(*fake));
    fake->now = 1000;
    memset(&hal, 0, sizeof(hal));
    hal.ctx = fake;
    hal.tx = fake_tx;
    hal.now_ms = fake_now;
    hal.local_light = fake_local;
    hal.on_touch = fake_touch;
    hal.on_shape = fake_shape;
    hal.on_capability = fake_capability;
    hal.bench_power = true;
    tacmag_master_init(master, &hal, 100);
}

static uint16_t seq_counter = 1;

static void inject_seq(tacmag_master_t *master, tacmag_side_t side,
                   uint16_t seq, uint8_t flags,
                   uint8_t type, uint32_t src, uint32_t dst,
                   const uint8_t *payload, uint8_t payload_len)
{
    tacmag_frame_t frame;
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t len = 0, i;
    memset(&frame, 0, sizeof(frame));
    frame.type = type;
    frame.src = src;
    frame.dst = dst;
    frame.seq = seq;
    frame.flags = flags;
    frame.ttl = type == TACMAG_MSG_ACK ? TACMAG_TTL_LINK_LOCAL : TACMAG_TTL_DEFAULT;
    frame.payload_len = payload_len;
    if (payload_len)
        memcpy(frame.payload, payload, payload_len);
    if (tacmag_encode(&frame, wire, sizeof(wire), &len) != TACMAG_OK)
        return;
    for (i = 0; i < len; i++)
        tacmag_master_rx_byte(master, side, wire[i]);
}

static void inject(tacmag_master_t *master, tacmag_side_t side,
                   uint8_t type, uint32_t src, uint32_t dst,
                   const uint8_t *payload, uint8_t payload_len)
{
    inject_seq(master, side, seq_counter++, 0, type, src, dst, payload, payload_len);
}

static void inject_hello(tacmag_master_t *master, tacmag_side_t side,
                         uint32_t id, uint8_t role)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_hello(payload, role, 0, 1, 0);
    inject(master, side, TACMAG_MSG_HELLO, id, TACMAG_ID_BROADCAST,
           payload, (uint8_t)len);
}

static void inject_neighbor(tacmag_master_t *master, uint32_t from,
                            tacmag_side_t side, bool connected, uint32_t id)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_neighbor(payload, (uint8_t)side, connected, id);
    /* Llega reenviado por el este; el lado de entrada no es el de
     * la arista reportada. */
    inject(master, TACMAG_SIDE_EAST, TACMAG_MSG_NEIGHBOR, from, 100,
           payload, (uint8_t)len);
}

/* ¿Salió alguna trama de este tipo/destino por este lado? */
static bool tx_has(fake_t *fake, tacmag_side_t side,
                   uint8_t type, uint32_t dst)
{
    tacmag_parser_t parser;
    tacmag_frame_t frame;
    size_t i;
    tacmag_parser_init(&parser);
    for (i = 0; i < fake->tx_len[side]; i++) {
        if (tacmag_parser_feed(&parser, fake->tx[side][i], &frame) &&
            frame.type == type && frame.dst == dst)
            return true;
    }
    return false;
}

static void clear_tx(fake_t *fake)
{
    memset(fake->tx_len, 0, sizeof(fake->tx_len));
}

int main(void)
{
    tacmag_master_t master;
    fake_t fake;
    tacmag_shape_t shape;
    const tacmag_master_node_t *node;
    uint8_t payload[8];
    size_t len;

    make_master(&master, &fake);

    /* Solo el maestro: forma 1x1, sin capacidades extra. */
    tacmag_master_shape(&master, &shape);
    CHECK(shape.count == 1 && shape.width == 1 && shape.is_rectangle);
    CHECK(!tacmag_master_has_capability(&master, TACMAG_CAP_SOUND));

    /* Vecino directo al este y otro a dos saltos vía NEIGHBOR. */
    inject_hello(&master, TACMAG_SIDE_EAST, 101, TACMAG_ROLE_SLAVE);
    inject_neighbor(&master, 101, TACMAG_SIDE_EAST, true, 102);
    inject_neighbor(&master, 102, TACMAG_SIDE_WEST, true, 101);
    tacmag_master_shape(&master, &shape);
    CHECK(shape.count == 3 && shape.width == 3 && shape.height == 1);
    node = tacmag_master_find(&master, 102);
    CHECK(node && node->has_coord && node->x == 2 && node->y == 0);
    CHECK(tacmag_master_region_index(&master, node, 0, 0, 3, 1) == 2);

    /* Batería pegada al norte: capacidad, no celda; no desplaza. */
    inject_hello(&master, TACMAG_SIDE_NORTH, 200, 3 /* batería */);
    tacmag_master_shape(&master, &shape);
    CHECK(shape.count == 3 && shape.batteries == 1);
    CHECK(fake.capability_events >= 1);
    CHECK(strcmp(fake.last_capability, "battery") == 0);
    CHECK(fake.last_capability_present);

    /* Sonido al sur: capacidad anunciada, forma intacta. */
    inject_hello(&master, TACMAG_SIDE_SOUTH, 201, 4 /* sonido */);
    tacmag_master_shape(&master, &shape);
    CHECK(shape.count == 3 && shape.sound_modules == 1);
    CHECK(tacmag_master_has_capability(&master, TACMAG_CAP_SOUND));

    /* Toque reenviado desde el píxel lejano, dos veces la misma
     * trama (dedup): un solo evento. */
    len = tacmag_payload_touch(payload, true, 0, 1);
    inject(&master, TACMAG_SIDE_EAST, TACMAG_MSG_TOUCH, 102, 100,
           payload, (uint8_t)len);
    CHECK(fake.touches == 1 && fake.last_touch_id == 102);
    seq_counter--; /* repetir secuencia: debe deduplicarse */
    inject(&master, TACMAG_SIDE_EAST, TACMAG_MSG_TOUCH, 102, 100,
           payload, (uint8_t)len);
    CHECK(fake.touches == 1);

    /* Orden de luz al lejano: sale solo por el este (ruta BFS). */
    clear_tx(&fake);
    CHECK(tacmag_master_light(&master, 102, 255, 0, 0, 200));
    CHECK(tx_has(&fake, TACMAG_SIDE_EAST, TACMAG_MSG_LIGHT, 102));
    CHECK(!tx_has(&fake, TACMAG_SIDE_NORTH, TACMAG_MSG_LIGHT, 102));
    CHECK(!tx_has(&fake, TACMAG_SIDE_SOUTH, TACMAG_MSG_LIGHT, 102));

    /* Orden a un módulo no-pantalla o desconocido: rechazada. */
    CHECK(!tacmag_master_light(&master, 200, 255, 0, 0, 200));
    CHECK(!tacmag_master_light(&master, 999, 255, 0, 0, 200));

    /* Orden al propio maestro: local, sin cable. */
    clear_tx(&fake);
    CHECK(tacmag_master_pattern(&master, 100, TACMAG_PATTERN_WARM, 255));
    CHECK(fake.local_orders == 1);
    CHECK(fake.tx_len[TACMAG_SIDE_EAST] == 0);

    /* Sin USB y con una batería al 20 % para 3 píxeles: límite
     * recortado por nivel bajo; POWER lo actualiza. */
    len = tacmag_payload_power(payload, 5000, 20);
    inject(&master, TACMAG_SIDE_NORTH, TACMAG_MSG_POWER, 200, 100,
           payload, (uint8_t)len);
    CHECK(tacmag_master_power_level(&master) == 20);
    tacmag_master_set_usb_powered(&master, false);
    CHECK(master.brightness_limit < 255);
    CHECK(master.brightness_limit >= 24);
    tacmag_master_set_usb_powered(&master, true);
    CHECK(master.brightness_limit == 255);

    /* Quitar el píxel lejano por NEIGHBOR: la forma se encoge. */
    inject_neighbor(&master, 101, TACMAG_SIDE_EAST, false, 102);
    tacmag_master_shape(&master, &shape);
    CHECK(shape.count == 2 && shape.width == 2);

    /* Expiración: sin noticias durante el timeout, los nodos salen
     * y se avisa de la forma; el maestro queda solo. */
    fake.now += TACMAG_MASTER_NODE_TIMEOUT_MS + 1000;
    tacmag_master_tick(&master);
    tacmag_master_shape(&master, &shape);
    CHECK(shape.count == 1);
    CHECK(fake.shape_events >= 1);
    CHECK(!tacmag_master_has_capability(&master, TACMAG_CAP_SOUND));

    /* Toque local del maestro. */
    tacmag_master_local_touch(&master, true, 0);
    CHECK(fake.touches == 2 && fake.last_touch_id == 100);

    /* Secundario entre el ganador al oeste y otro píxel al este.
     * El siguiente salto tras el este es sur. Verificar los bytes, pues
     * una inundación accidental también podría alcanzar el destino. */
    make_master(&master, &fake);
    inject_hello(&master, TACMAG_SIDE_WEST, 10, TACMAG_ROLE_MASTER);
    inject_hello(&master, TACMAG_SIDE_EAST, 120, TACMAG_ROLE_SLAVE);
    CHECK(!tacmag_master_is_coordinator(&master));
    clear_tx(&fake);
    {
        const uint8_t routed[] = {1, 2, 3, 80, 2,
                                  TACMAG_SIDE_EAST | (TACMAG_SIDE_SOUTH << 2)};
        tacmag_frame_t out;
        uint16_t seq = seq_counter;
        inject(&master, TACMAG_SIDE_WEST, TACMAG_MSG_LIGHT, 10, 130,
               routed, sizeof(routed));
        CHECK(fake.tx_len[TACMAG_SIDE_WEST] == 0 &&
              fake.tx_len[TACMAG_SIDE_NORTH] == 0 &&
              fake.tx_len[TACMAG_SIDE_SOUTH] == 0);
        CHECK(tacmag_decode(fake.tx[TACMAG_SIDE_EAST],
                            fake.tx_len[TACMAG_SIDE_EAST], &out) == TACMAG_OK &&
              out.type == TACMAG_MSG_LIGHT && out.src == 10 && out.dst == 130 &&
              out.seq == seq && out.ttl == TACMAG_TTL_DEFAULT - 1 &&
              (out.flags & TACMAG_FLAG_FORWARDED) && out.payload_len == 6 &&
              !memcmp(out.payload, routed, 4) && out.payload[4] == 1 &&
              out.payload[5] == TACMAG_SIDE_SOUTH);

        /* Una orden ajena ni se aplica ni se propaga. */
        int before = fake.local_orders;
        clear_tx(&fake);
        inject(&master, TACMAG_SIDE_NORTH, TACMAG_MSG_LIGHT, 50, 100,
               routed, 4);
        inject(&master, TACMAG_SIDE_NORTH, TACMAG_MSG_LIGHT, 50, 130,
               routed, sizeof(routed));
        CHECK(fake.local_orders == before && !tx_has(&fake, TACMAG_SIDE_EAST,
                                                     TACMAG_MSG_LIGHT, 130));
        inject(&master, TACMAG_SIDE_WEST, TACMAG_MSG_BRIGHTNESS_LIMIT, 10, 0,
               (uint8_t[]){37}, 1);
        fake.now += TACMAG_MASTER_HELLO_PERIOD_MS;
        tacmag_master_tick(&master);
        CHECK(master.brightness_limit == 37);
        CHECK(tx_has(&fake, TACMAG_SIDE_EAST, TACMAG_MSG_BRIGHTNESS_LIMIT, 0));
    }

    /* Un límite antiguo tampoco debe atravesar el maestro secundario. */
    inject_seq(&master, TACMAG_SIDE_WEST, 10001, 0,
               TACMAG_MSG_BRIGHTNESS_LIMIT, 10, 0, (uint8_t[]){74}, 1);
    clear_tx(&fake);
    inject_seq(&master, TACMAG_SIDE_NORTH, 10000, TACMAG_FLAG_FORWARDED,
               TACMAG_MSG_BRIGHTNESS_LIMIT, 10, 0, (uint8_t[]){255}, 1);
    CHECK(master.brightness_limit == 74);
    CHECK(!tx_has(&fake, TACMAG_SIDE_EAST, TACMAG_MSG_BRIGHTNESS_LIMIT, 0));

    /* Un maestro que perdió la elección es también un píxel del cuadro:
     * prepara sin tocar el LED y presenta solo desde el ganador. */
    {
        uint8_t map[]={7,0,0,100,0,0,0};
        uint8_t data[]={7,0,1,0,0,1,1,74,12,34,56};
        uint8_t present[]={7,0,1,0};
        int before=fake.local_orders;
        inject(&master,TACMAG_SIDE_WEST,TACMAG_MSG_FRAME_MAP,10,0,map,sizeof(map));
        inject(&master,TACMAG_SIDE_WEST,TACMAG_MSG_FRAME_DATA,10,0,data,sizeof(data));
        CHECK(fake.local_orders==before);
        inject(&master,TACMAG_SIDE_NORTH,TACMAG_MSG_FRAME_PRESENT,999,0,present,sizeof(present));
        CHECK(fake.local_orders==before);
        clear_tx(&fake);
        inject(&master,TACMAG_SIDE_WEST,TACMAG_MSG_FRAME_PRESENT,10,0,present,sizeof(present));
        CHECK(fake.local_orders==before+1 && fake.last_rgba[0]==12 && fake.last_rgba[1]==34 &&
              fake.last_rgba[2]==56 && fake.last_rgba[3]==74);
        CHECK(tx_has(&fake,TACMAG_SIDE_EAST,TACMAG_MSG_FRAME_PRESENT,0));
    }

    /* Cuatro píxeles. La segunda ruta entrega un HELLO viejo, nunca visto. */
    make_master(&master, &fake);
    tacmag_master_set_usb_powered(&master, false);
    inject_hello(&master, TACMAG_SIDE_EAST, 101, TACMAG_ROLE_SLAVE);
    inject_neighbor(&master, 101, TACMAG_SIDE_EAST, true, 102);
    inject_neighbor(&master, 102, TACMAG_SIDE_EAST, true, 103);
    uint8_t low[9] = {TACMAG_ROLE_USB, 0, 1, 0, 8, 0, 255, 50, 0};
    uint8_t high[9] = {TACMAG_ROLE_USB, 0, 1, 0, 8, 0, 255, 244, 1};
    inject_seq(&master, TACMAG_SIDE_WEST, 10001, 0, TACMAG_MSG_HELLO, 900, 0, low, 9);
    CHECK(master.usb_available_ma == 50 && master.brightness_limit == 74);
    clear_tx(&fake);
    fake.now += 3000;
    inject_seq(&master, TACMAG_SIDE_EAST, 10000, TACMAG_FLAG_FORWARDED,
               TACMAG_MSG_HELLO, 900, 0, high, 9);
    CHECK(master.usb_available_ma == 50 && master.brightness_limit == 74);
    CHECK(tacmag_master_find(&master, 900)->last_announcement_ms == 1000);
    CHECK(!tx_has(&fake, TACMAG_SIDE_NORTH, TACMAG_MSG_HELLO, 0));
    CHECK(!tx_has(&fake, TACMAG_SIDE_NORTH, TACMAG_MSG_BRIGHTNESS_LIMIT, 0));
    /* Reinicio con una semilla anterior. La trama vieja no alarga el plazo. */
    fake.now += 1500;
    inject_seq(&master, TACMAG_SIDE_WEST, 7, 0, TACMAG_MSG_HELLO, 900, 0, high, 9);
    CHECK(master.usb_available_ma == 500);
    inject_seq(&master, TACMAG_SIDE_WEST, 8, 0, TACMAG_MSG_HELLO, 900, 0, low, 9);
    CHECK(master.usb_available_ma == 50);

    make_master(&master, &fake);
    tacmag_master_set_usb_powered(&master, false);
    inject_seq(&master, TACMAG_SIDE_WEST, 65535, 0, TACMAG_MSG_HELLO, 900, 0, high, 9);
    inject_seq(&master, TACMAG_SIDE_WEST, 0, 0, TACMAG_MSG_HELLO, 900, 0, low, 9);
    inject_seq(&master, TACMAG_SIDE_WEST, 65534, 0, TACMAG_MSG_HELLO, 900, 0, high, 9);
    CHECK(master.usb_available_ma == 50);

    /* Una retirada explícita conserva el orden incluso a 0 mA. */
    low[7] = 0;
    inject_seq(&master, TACMAG_SIDE_WEST, 2, 0, TACMAG_MSG_HELLO, 900, 0, low, 9);
    inject_seq(&master, TACMAG_SIDE_WEST, 1, 0, TACMAG_MSG_HELLO, 900, 0, high, 9);
    CHECK(master.usb_available_ma == 0 && !master.usb_powered);
    inject_seq(&master, TACMAG_SIDE_NORTH, 1, 0, TACMAG_MSG_HELLO, 901, 0, high, 9);
    CHECK(master.usb_available_ma == 500);

    /* Entrada de 900 mA y diez esclavos en línea. */
    make_master(&master, &fake);
    tacmag_master_set_usb_powered(&master, false);
    uint8_t usb[9] = {TACMAG_ROLE_USB, 0, 1, 0, 0, 0, 255, 0x84, 3};
    inject(&master, TACMAG_SIDE_WEST, TACMAG_MSG_HELLO, 900, 0, usb, sizeof(usb));
    CHECK(master.usb_available_ma == 500);
    inject_hello(&master, TACMAG_SIDE_EAST, 101, TACMAG_ROLE_SLAVE);
    for (unsigned id = 101; id < 110; id++)
        inject_neighbor(&master, id, TACMAG_SIDE_EAST, true, id + 1);
    tacmag_master_tick(&master);
    CHECK(master.usb_available_ma == 299); /* 11 saltos */
    usb[7] = 100;
    usb[8] = 0;
    inject(&master, TACMAG_SIDE_NORTH, TACMAG_MSG_HELLO, 901, 0, usb, sizeof(usb));
    CHECK(master.usb_available_ma == 299);
    usb[7] = 30;
    clear_tx(&fake);
    inject(&master, TACMAG_SIDE_WEST, TACMAG_MSG_HELLO, 900, 0, usb, sizeof(usb));
    CHECK(master.usb_available_ma == 100 && master.brightness_limit == 50);
    CHECK(tx_has(&fake, TACMAG_SIDE_EAST, TACMAG_MSG_BRIGHTNESS_LIMIT, 0));
    /* Desaparece la mejor ruta antes de caducar su anuncio. */
    usb[7] = 200;
    inject(&master, TACMAG_SIDE_WEST, TACMAG_MSG_HELLO, 900, 0, usb, sizeof(usb));
    CHECK(master.usb_available_ma == 200);
    fake.now += 3501;
    inject(&master, TACMAG_SIDE_NORTH, TACMAG_MSG_HEARTBEAT, 901, 0, NULL, 0);
    tacmag_master_tick(&master);
    CHECK(master.usb_available_ma == 100);
    fake.now += 999;
    tacmag_master_tick(&master);
    CHECK(!master.usb_available_ma && !master.brightness_limit);

    /* Un vecino activo puede emitir sólo ACK en vez del latido.
     * El maestro no debe retirar la arista por un timeout falso. */
    make_master(&master, &fake);
    inject_hello(&master, TACMAG_SIDE_EAST, 101, TACMAG_ROLE_SLAVE);
    len = tacmag_payload_ack(payload, 123, 100);
    for (unsigned i = 0; i < 10; i++) {
        fake.now += 800;
        inject_seq(&master, TACMAG_SIDE_EAST, seq_counter++, TACMAG_FLAG_IS_ACK,
                   TACMAG_MSG_ACK, 101, 100, payload, (uint8_t)len);
        tacmag_master_tick(&master);
        tacmag_master_shape(&master, &shape);
        CHECK(shape.count == 2 && master.direct_id[TACMAG_SIDE_EAST] == 101);
    }
    /* ACK de otro origen o reenviado no prolonga la arista. */
    fake.now += 3000;
    inject_seq(&master, TACMAG_SIDE_EAST, seq_counter++, TACMAG_FLAG_IS_ACK,
               TACMAG_MSG_ACK, 102, 100, payload, (uint8_t)len);
    inject_seq(&master, TACMAG_SIDE_EAST, seq_counter++,
               TACMAG_FLAG_IS_ACK | TACMAG_FLAG_FORWARDED,
               TACMAG_MSG_ACK, 101, 100, payload, (uint8_t)len);
    fake.now += 600;
    tacmag_master_tick(&master);
    CHECK(master.direct_id[TACMAG_SIDE_EAST] == 0);
    tacmag_master_shape(&master, &shape);
    CHECK(shape.count == 1);

    printf("test_master: %d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
