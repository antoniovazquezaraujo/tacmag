/* Tests de escritorio de la lógica portable del nodo esclavo.
 * HAL falso: captura transmisiones por lado y el LED, reloj manual. */
#include <stdio.h>
#include <string.h>

#include "tacmag_idle.h"
#include "tacmag_node.h"

static int failures;
static int checks;
#define CHECK(cond) do { checks++; if (!(cond)) { \
    printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

typedef struct {
    uint32_t now;
    uint8_t tx[4][8192];
    size_t tx_len[4];
    uint8_t led_r, led_g, led_b;
    int led_calls;
} fake_t;

static void fake_tx(void *ctx, tacmag_side_t side, const uint8_t *bytes, size_t len)
{
    fake_t *f = ctx;
    memcpy(f->tx[side] + f->tx_len[side], bytes, len);
    f->tx_len[side] += len;
}
static void fake_led(void *ctx, uint8_t r, uint8_t g, uint8_t b)
{
    fake_t *f = ctx;
    f->led_r = r; f->led_g = g; f->led_b = b; f->led_calls++;
}
static uint32_t fake_now(void *ctx) { return ((fake_t *)ctx)->now; }

/* Decodifica la n-ésima trama transmitida por un lado. */
static int tx_frame(fake_t *f, int side, int index, tacmag_frame_t *out)
{
    size_t pos = 0;
    int i = 0;
    while (pos < f->tx_len[side]) {
        size_t end = pos;
        while (end < f->tx_len[side] && f->tx[side][end] != 0)
            end++;
        if (end >= f->tx_len[side])
            return 0;
        if (i == index)
            return tacmag_decode(f->tx[side] + pos, end - pos + 1, out) == TACMAG_OK;
        i++;
        pos = end + 1;
    }
    return 0;
}
static int tx_count(fake_t *f, int side)
{
    tacmag_frame_t fr;
    int n = 0;
    while (tx_frame(f, side, n, &fr))
        n++;
    return n;
}
static void tx_clear(fake_t *f) { memset(f->tx_len, 0, sizeof(f->tx_len)); }

/* Inyecta una trama como si llegara por un lado. */
static void inject(tacmag_node_t *node, tacmag_side_t side, tacmag_frame_t *frame)
{
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t len = 0, i;
    tacmag_encode(frame, wire, sizeof(wire), &len);
    for (i = 0; i < len; i++)
        tacmag_node_rx_byte(node, side, wire[i]);
}
static tacmag_frame_t mkframe(uint8_t type, uint32_t src, uint32_t dst,
                              uint16_t seq, uint8_t ttl, uint8_t flags,
                              const uint8_t *payload, uint8_t plen)
{
    tacmag_frame_t fr;
    memset(&fr, 0, sizeof(fr));
    fr.type = type; fr.src = src; fr.dst = dst; fr.seq = seq;
    fr.ttl = ttl; fr.flags = flags; fr.payload_len = plen;
    if (plen)
        memcpy(fr.payload, payload, plen);
    return fr;
}

static void setup(tacmag_node_t *node, fake_t *f, tacmag_hal_t *hal)
{
    memset(f, 0, sizeof(*f));
    f->now = 1000;
    hal->ctx = f; hal->tx = fake_tx; hal->led_set = fake_led; hal->now_ms = fake_now;
    tacmag_node_init(node, hal, 0xAABBCC01u);
}

int main(void)
{
    tacmag_node_t node;
    fake_t f;
    tacmag_hal_t hal;
    tacmag_frame_t fr;
    uint8_t payload[16];
    size_t plen;

    /* Sin energía: apagado, ni HELLO ni toque ni reenvío. */
    setup(&node, &f, &hal);
    tacmag_node_touch(&node, true, 0);
    plen = tacmag_payload_light(payload, 255, 0, 0, 255);
    fr = mkframe(TACMAG_MSG_LIGHT, 7, 0xAABBCC01u, 1, 16, 0, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_NORTH, &fr);
    tacmag_node_tick(&node);
    CHECK(tx_count(&f, 0) == 0 && f.led_r == 0);

    /* Boot: HELLO + HEARTBEAT por los 4 lados, rol esclavo. */
    tacmag_node_set_power(&node, true);
    CHECK(tx_count(&f, 0) == 2 && tx_count(&f, 3) == 2);
    CHECK(tx_frame(&f, 0, 0, &fr) && fr.type == TACMAG_MSG_HELLO &&
          fr.payload[0] == TACMAG_ROLE_SLAVE && fr.ttl == 1);
    CHECK(tx_frame(&f, 0, 1, &fr) && fr.type == TACMAG_MSG_HEARTBEAT);
    tx_clear(&f);

    /* Toque sin coordinador conocido: broadcast con ACK pedido. */
    tacmag_node_touch(&node, true, 0);
    CHECK(tx_frame(&f, 1, 0, &fr) && fr.type == TACMAG_MSG_TOUCH &&
          fr.dst == TACMAG_ID_BROADCAST &&
          (fr.flags & TACMAG_FLAG_ACK_REQUESTED));
    uint16_t touch_seq = fr.seq;
    tx_clear(&f);

    /* Sin ACK: reintentos a los 120 ms, máximo 7, luego abandona. */
    f.now += 120; tacmag_node_tick(&node);
    CHECK(tx_count(&f, 0) >= 1);
    tx_clear(&f);
    { int k; for (k = 0; k < 10; k++) { f.now += 120; tacmag_node_tick(&node); } }
    CHECK(node.stat_ack_timeouts == 1 && !node.ack_pending);
    tx_clear(&f);

    /* HELLO de maestro: aprende coordinador; toque dirigido a él. */
    plen = tacmag_payload_hello(payload, TACMAG_ROLE_MASTER, 0, 1, 0);
    fr = mkframe(TACMAG_MSG_HELLO, 0x1111, 0, 5, 1, 0, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_WEST, &fr);
    CHECK(node.coordinator_id == 0x1111);
    CHECK(tacmag_node_neighbor_mask(&node) == (1u << TACMAG_SIDE_WEST));
    tacmag_node_touch(&node, false, 100); /* suelta el toque anterior */
    tx_clear(&f);
    tacmag_node_touch(&node, true, 0);
    /* Dirigido solo por el lado padre (oeste, hacia el maestro). */
    CHECK(tx_frame(&f, TACMAG_SIDE_WEST, 0, &fr) && fr.dst == 0x1111);
    CHECK(tx_count(&f, TACMAG_SIDE_NORTH) == 0);
    touch_seq = fr.seq;
    /* ACK del vecino confirma y cancela reintentos. */
    plen = tacmag_payload_ack(payload, touch_seq, node.id);
    fr = mkframe(TACMAG_MSG_ACK, 0x2222, node.id, 9, 1, TACMAG_FLAG_IS_ACK,
                 payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_EAST, &fr);
    CHECK(!node.ack_pending);
    tx_clear(&f);

    /* Señal de vida: con el dedo puesto repite el TOUCH pulsado
     * cada 200 ms, sin ACK (perder una se cura con la siguiente).
     * Es lo que permite al maestro no disparar un toque largo
     * fantasma si retiran el píxel pulsado. */
    f.now += 200; tacmag_node_tick(&node);
    CHECK(tx_frame(&f, TACMAG_SIDE_WEST, 0, &fr) &&
          fr.type == TACMAG_MSG_TOUCH && fr.dst == 0x1111 &&
          fr.payload[0] == 1 && fr.payload[1] == 200 &&
          !(fr.flags & TACMAG_FLAG_ACK_REQUESTED));
    tx_clear(&f);
    tacmag_node_touch(&node, false, 450); /* suelta: cesa la repetición */
    tx_clear(&f);
    f.now += 1000; tacmag_node_tick(&node);
    { int i, touches = 0;
      for (i = 0; tx_frame(&f, TACMAG_SIDE_WEST, i, &fr); i++)
          if (fr.type == TACMAG_MSG_TOUCH && fr.payload[0]) touches++;
      CHECK(touches == 0); }
    tx_clear(&f);

    /* Orden de luz con brillo sobre el límite local (96): se recorta. */
    plen = tacmag_payload_light(payload, 255, 0, 0, 255);
    fr = mkframe(TACMAG_MSG_LIGHT, 0x1111, node.id, 20, 16,
                 TACMAG_FLAG_ACK_REQUESTED, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_WEST, &fr);
    tacmag_node_tick(&node);
    CHECK(f.led_r == 96 && f.led_g == 0);
    /* Y respondió ACK por el lado de llegada. */
    CHECK(tx_frame(&f, TACMAG_SIDE_WEST, 0, &fr) && fr.type == TACMAG_MSG_ACK);
    tx_clear(&f);

    /* Límite global de brillo más bajo manda. */
    payload[0] = 40;
    fr = mkframe(TACMAG_MSG_BRIGHTNESS_LIMIT, 0x1111, 0, 21, 16, 0, payload, 1);
    inject(&node, TACMAG_SIDE_WEST, &fr);
    tacmag_node_tick(&node);
    CHECK(f.led_r == 40);

    /* Un límite anterior por otro borde no se aplica ni se reenvía. */
    tx_clear(&f);
    payload[0] = 255;
    fr = mkframe(TACMAG_MSG_BRIGHTNESS_LIMIT, 0x1111, 0, 19, 16,
                 TACMAG_FLAG_FORWARDED, payload, 1);
    inject(&node, TACMAG_SIDE_NORTH, &fr);
    CHECK(node.light.brightness_limit == 40);
    CHECK(f.tx_len[TACMAG_SIDE_EAST] == 0);

    /* Parpadeo: encendido en la primera mitad, apagado en la segunda. */
    plen = tacmag_payload_timed(payload, 0, 255, 0, 255, 1000, 0);
    fr = mkframe(TACMAG_MSG_BLINK, 0x1111, node.id, 22, 16, 0, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_WEST, &fr);
    tacmag_node_tick(&node);
    CHECK(f.led_g == 40);
    f.now += 600; tacmag_node_tick(&node);
    CHECK(f.led_g == 0);

    /* Respiración: sube y baja sin quedarse a cero en el pico. */
    plen = tacmag_payload_timed(payload, 0, 0, 255, 255, 2000, 0);
    fr = mkframe(TACMAG_MSG_BREATHE, 0x1111, node.id, 23, 16, 0, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_WEST, &fr);
    f.now += 1000; tacmag_node_tick(&node); /* pico */
    CHECK(f.led_b == 40);
    f.now += 1000; tacmag_node_tick(&node); /* valle */
    CHECK(f.led_b == 0);

    /* Patrón semáforo: rojo -> ámbar -> verde. */
    plen = tacmag_payload_pattern(payload, TACMAG_PATTERN_TRAFFIC, 255);
    fr = mkframe(TACMAG_MSG_PATTERN, 0x1111, node.id, 24, 16, 0, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_WEST, &fr);
    tacmag_node_tick(&node);
    CHECK(f.led_r == 40 && f.led_g == 0);
    f.now += 1100; tacmag_node_tick(&node);
    CHECK(f.led_r == 40 && f.led_g > 0);
    f.now += 1000; tacmag_node_tick(&node);
    CHECK(f.led_r == 0 && f.led_g == 40);

    /* OFF apaga. */
    fr = mkframe(TACMAG_MSG_OFF, 0x1111, node.id, 25, 16, 0, NULL, 0);
    inject(&node, TACMAG_SIDE_WEST, &fr);
    tacmag_node_tick(&node);
    CHECK(f.led_r == 0 && f.led_g == 0 && f.led_b == 0);
    tx_clear(&f);

    /* Reenvío multi-salto: trama para otro, TTL-1, con ACK salto a
     * salto conservado, por todos los lados menos el de llegada;
     * duplicada no se reenvía pero sí se re-ACKa. */
    uint32_t fwd_before = node.stat_forwarded;
    plen = tacmag_payload_light(payload, 1, 2, 3, 4);
    fr = mkframe(TACMAG_MSG_LIGHT, 0x1111, 0x9999, 30, 16,
                 TACMAG_FLAG_ACK_REQUESTED, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_NORTH, &fr);
    /* Puede salir un NEIGHBOR por vecino nuevo; el reenvío de la orden
     * no debe salir por el lado de llegada y conserva ACK_REQUESTED
     * para que el siguiente vecino confirme este salto. */
    { int i, found = 0, leaked = 0;
      for (i = 0; tx_frame(&f, TACMAG_SIDE_SOUTH, i, &fr); i++)
          if (fr.type == TACMAG_MSG_LIGHT && fr.dst == 0x9999 &&
              fr.ttl == 15 && (fr.flags & TACMAG_FLAG_ACK_REQUESTED) &&
              (fr.flags & TACMAG_FLAG_FORWARDED))
              found = 1;
      for (i = 0; tx_frame(&f, TACMAG_SIDE_NORTH, i, &fr); i++)
          if (fr.type == TACMAG_MSG_LIGHT)
              leaked = 1;
      CHECK(found && !leaked); }
    CHECK(node.stat_forwarded == fwd_before + 1);
    tx_clear(&f);
    fr = mkframe(TACMAG_MSG_LIGHT, 0x1111, 0x9999, 30, 16, 0, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_EAST, &fr); /* misma (src,seq): dedup */
    CHECK(node.stat_forwarded == fwd_before + 1);
    /* TTL 1 no se reenvía. */
    fr = mkframe(TACMAG_MSG_LIGHT, 0x1111, 0x9999, 31, 1, 0, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_EAST, &fr);
    CHECK(node.stat_forwarded == fwd_before + 1);
    tx_clear(&f);

    /* Vecino perdido por timeout: aviso NEIGHBOR y olvida coordinador.
     * Refrescar antes el vecino maestro con un HEARTBEAT de enlace
     * (las órdenes reenviadas ya no marcan vecino físico). */
    plen = tacmag_payload_heartbeat(payload, 0, 0);
    fr = mkframe(TACMAG_MSG_HEARTBEAT, 0x1111, 0, 32, 1, 0,
                 payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_WEST, &fr);
    tx_clear(&f);
    f.now += 4000;
    tacmag_node_tick(&node);
    CHECK(tacmag_node_neighbor_mask(&node) == 0);
    CHECK(node.coordinator_id == 0);
    int saw_neighbor = 0, i;
    for (i = 0; tx_frame(&f, 0, i, &fr); i++)
        if (fr.type == TACMAG_MSG_NEIGHBOR && fr.payload[1] == 0)
            saw_neighbor = 1;
    CHECK(saw_neighbor);
    tx_clear(&f);

    /* Latido periódico. */
    f.now += 1000; tacmag_node_tick(&node);
    int saw_hb = 0;
    for (i = 0; tx_frame(&f, 0, i, &fr); i++)
        if (fr.type == TACMAG_MSG_HEARTBEAT)
            saw_hb = 1;
    CHECK(saw_hb);

    /* Quitar energía apaga LED y silencia el nodo; volver = boot. */
    plen = tacmag_payload_light(payload, 255, 255, 255, 255);
    fr = mkframe(TACMAG_MSG_LIGHT, 0x1111, node.id, 40, 16, 0, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_NORTH, &fr);
    tacmag_node_tick(&node);
    CHECK(f.led_r > 0);
    tacmag_node_set_power(&node, false);
    CHECK(f.led_r == 0 && node.state == TACMAG_NODE_OFF);
    tx_clear(&f);
    tacmag_node_touch(&node, true, 0);
    f.now += 2000; tacmag_node_tick(&node);
    CHECK(tx_count(&f, 0) == 0);
    tacmag_node_set_power(&node, true);
    CHECK(tx_frame(&f, 0, 0, &fr) && fr.type == TACMAG_MSG_HELLO);

    /* --- Guarda de raíl / phantom power --- */
    /* Acople parcial: D/GND tocan, '+' no; el HAL reporta bus
     * fantasma (~0-2,2 V). Aunque se pida energía, silencio total:
     * ni HELLO, ni LED, ni respuesta a toque/órdenes. */
    setup(&node, &f, &hal);
    tacmag_node_set_rail_mv(&node, 2200);
    tacmag_node_set_power(&node, true);
    f.now += 1000;
    tacmag_node_set_rail_mv(&node, 2200);
    tacmag_node_touch(&node, true, 0);
    plen = tacmag_payload_light(payload, 255, 0, 0, 255);
    fr = mkframe(TACMAG_MSG_LIGHT, 7, node.id, 1, 16, 0, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_NORTH, &fr);
    tacmag_node_tick(&node);
    CHECK(node.state == TACMAG_NODE_OFF && tx_count(&f, 0) == 0 &&
          f.led_r == 0);
    /* Bus entre umbrales (3,85 V) tampoco arranca desde apagado. */
    tacmag_node_set_rail_mv(&node, 3850);
    f.now += 1000; tacmag_node_set_rail_mv(&node, 3850);
    CHECK(node.state == TACMAG_NODE_OFF && tx_count(&f, 0) == 0);
    /* Bus válido pero aún no estable 20 ms: sigue OFF; al cumplirse
     * la estabilidad, boot solo con HELLO. */
    tacmag_node_set_rail_mv(&node, 5000);
    f.now += 19; tacmag_node_set_rail_mv(&node, 5000);
    CHECK(node.state == TACMAG_NODE_OFF);
    f.now += 1; tacmag_node_set_rail_mv(&node, 5000);
    CHECK(node.state == TACMAG_NODE_ACTIVE);
    CHECK(tx_frame(&f, 0, 0, &fr) && fr.type == TACMAG_MSG_HELLO);
    tx_clear(&f);
    /* Histéresis: bajada a 3,85 V (entre umbrales) no apaga. */
    tacmag_node_set_rail_mv(&node, 3850);
    f.now += 1000; tacmag_node_set_rail_mv(&node, 3850);
    CHECK(node.state == TACMAG_NODE_ACTIVE);
    /* Caída bajo 3,70 V: apagado seguro tras 5 ms sostenidos,
     * LED off y silencio, sin perder la petición de energía. */
    plen = tacmag_payload_light(payload, 255, 255, 255, 255);
    fr = mkframe(TACMAG_MSG_LIGHT, 7, node.id, 2, 16, 0, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_NORTH, &fr);
    tacmag_node_tick(&node);
    CHECK(f.led_r > 0);
    tacmag_node_set_rail_mv(&node, 3600);
    f.now += 4; tacmag_node_set_rail_mv(&node, 3600);
    CHECK(node.state == TACMAG_NODE_ACTIVE); /* aún no sostenido */
    f.now += 1; tacmag_node_set_rail_mv(&node, 3600);
    CHECK(node.state == TACMAG_NODE_OFF && f.led_r == 0);
    tx_clear(&f);
    tacmag_node_touch(&node, true, 0);
    f.now += 2000; tacmag_node_tick(&node);
    CHECK(tx_count(&f, 0) == 0);
    /* Microcorte que se recupera antes de 5 ms no apaga (tras
     * reboot): subir, caer 3 ms, volver: sigue ACTIVE. */
    tacmag_node_set_rail_mv(&node, 5000);
    f.now += 20; tacmag_node_set_rail_mv(&node, 5000);
    CHECK(node.state == TACMAG_NODE_ACTIVE);
    tacmag_node_set_rail_mv(&node, 3000);
    f.now += 3; tacmag_node_set_rail_mv(&node, 5000);
    f.now += 100; tacmag_node_set_rail_mv(&node, 5000);
    CHECK(node.state == TACMAG_NODE_ACTIVE);
    /* set_power(false) manda sobre la guarda: con bus válido no
     * rearranca solo. */
    tacmag_node_set_power(&node, false);
    tx_clear(&f);
    f.now += 1000; tacmag_node_set_rail_mv(&node, 5000);
    CHECK(node.state == TACMAG_NODE_OFF && tx_count(&f, 0) == 0);

    /* Regresión latido adaptativo por lado (2026-12-30): tráfico
     * con ACK por el oeste cada 200 ms no debe suprimir el
     * heartbeat hacia el este; si no, el vecino del este nos da
     * por desaparecidos a los 3,5 s (falsa desconexión). */
    setup(&node, &f, &hal);
    tacmag_node_set_power(&node, true);
    tx_clear(&f);
    { int k, hb_east = 0;
      for (k = 0; k < 20; k++) {
          f.now += 200;
          plen = tacmag_payload_light(payload, 255, 0, 0, 255);
          fr = mkframe(TACMAG_MSG_LIGHT, 0x1111, 0xAABBCC01u,
                       (uint16_t)(100 + k), 16,
                       TACMAG_FLAG_ACK_REQUESTED, payload, (uint8_t)plen);
          inject(&node, TACMAG_SIDE_WEST, &fr);
          tacmag_node_tick(&node);
      }
      for (k = 0; tx_frame(&f, TACMAG_SIDE_EAST, k, &fr); k++)
          if (fr.type == TACMAG_MSG_HEARTBEAT)
              hb_east++;
      CHECK(hb_east >= 3); }

    /* Regresión DEEP (2026-12-30): 60 s solo con mantenimiento
     * (heartbeat del vecino cada 1 s, latidos/HELLO propios) no
     * es actividad de usuario: la inactividad debe superar los
     * 10 s y el plan de sueño llegar a DEEP. Antes cada RX/TX
     * marcaba actividad y DEEP no se activaba nunca. Una orden
     * de luz sí es actividad y devuelve a ECO. */
    setup(&node, &f, &hal);
    tacmag_node_set_power(&node, true);
    { int k; tacmag_idle_input_t in = {0};
      for (k = 0; k < 600; k++) {
          f.now += 100;
          if (k % 10 == 9) {
              plen = tacmag_payload_heartbeat(payload, 0, 0);
              fr = mkframe(TACMAG_MSG_HEARTBEAT, 0x2222,
                           TACMAG_ID_BROADCAST, (uint16_t)(200 + k),
                           1, 0, payload, (uint8_t)plen);
              inject(&node, TACMAG_SIDE_WEST, &fr);
          }
          tacmag_node_tick(&node);
          tx_clear(&f); /* no acumular 60 s de latidos */
      }
      CHECK(f.now - node.last_user_activity_ms >=
            TACMAG_IDLE_DEEP_AFTER_MS);
      in.now_ms = f.now;
      in.last_activity_ms = node.last_user_activity_ms;
      CHECK(tacmag_idle_plan(&in).level == TACMAG_IDLE_DEEP);
      plen = tacmag_payload_light(payload, 0, 255, 0, 255);
      fr = mkframe(TACMAG_MSG_LIGHT, 0x1111, 0xAABBCC01u, 999, 16,
                   0, payload, (uint8_t)plen);
      inject(&node, TACMAG_SIDE_WEST, &fr);
      in.last_activity_ms = node.last_user_activity_ms;
      CHECK(tacmag_idle_plan(&in).level == TACMAG_IDLE_ECO); }

    /* Wrap, reinicio del emisor con semilla anterior y nuevo coordinador. */
    setup(&node, &f, &hal);
    tacmag_node_set_power(&node, true);
    plen = tacmag_payload_hello(payload, TACMAG_ROLE_MASTER, 0, 1, 0);
    fr = mkframe(TACMAG_MSG_HELLO, 100, 0, 65534, 16, 0, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_WEST, &fr);
    CHECK(node.coordinator_id == 100);
    fr = mkframe(TACMAG_MSG_BRIGHTNESS_LIMIT, 100, 0, 65535, 16, 0,
                 (uint8_t[]){25}, 1);
    inject(&node, TACMAG_SIDE_WEST, &fr);
    fr.seq = 0;
    fr.payload[0] = 15;
    inject(&node, TACMAG_SIDE_WEST, &fr);
    CHECK(node.light.brightness_limit == 15);
    f.now += 4499;
    fr.seq = 65000;
    fr.payload[0] = 55;
    inject(&node, TACMAG_SIDE_WEST, &fr);
    CHECK(node.light.brightness_limit == 15);
    f.now++;
    fr.seq++;
    inject(&node, TACMAG_SIDE_WEST, &fr);
    CHECK(node.light.brightness_limit == 55);
    fr = mkframe(TACMAG_MSG_HELLO, 50, 0, 63999, 16, 0, payload, (uint8_t)plen);
    inject(&node, TACMAG_SIDE_WEST, &fr);
    CHECK(node.coordinator_id == 50);
    fr = mkframe(TACMAG_MSG_BRIGHTNESS_LIMIT, 50, 0, 64000, 16, 0,
                 (uint8_t[]){33}, 1);
    inject(&node, TACMAG_SIDE_WEST, &fr);
    CHECK(node.light.brightness_limit == 33);

    printf("%d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
