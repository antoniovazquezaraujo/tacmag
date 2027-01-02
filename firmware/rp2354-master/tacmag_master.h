/*
 * TacMag — lógica portable del maestro/coordinador (RP2354 / Pico 2).
 *
 * No conoce el chip: el HAL abstrae transmisión por lado, reloj, LED
 * local del propio píxel maestro y callbacks hacia la aplicación
 * (Lua en el producto; tests o maestro virtual en escritorio).
 *
 * Responsabilidades:
 *  - descubrimiento: grafo físico a partir de HELLO (vecino directo)
 *    y NEIGHBOR (aristas que reporta cada nodo);
 *  - forma de pantalla: coordenadas BFS solo por aristas
 *    píxel-píxel; batería/sonido/radio son capacidades, no celdas;
 *  - toques: TOUCH reenviado -> callback con el píxel y su celda;
 *  - órdenes de luz encaminadas por el siguiente salto BFS (o por
 *    todos los lados si aún no hay ruta conocida);
 *  - límite global de brillo según fuentes de energía conocidas.
 *
 * El maestro secundario conserva el catálogo, recibe luz y reenvía
 * tráfico como un píxel. Solo el ganador ejecuta la aplicación.
 * Los HELLO de maestro y pasarela se propagan con TTL 128.
 */
#ifndef TACMAG_MASTER_H
#define TACMAG_MASTER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tacmag_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TACMAG_MASTER_MAX_NODES 128u
#define TACMAG_MASTER_HELLO_PERIOD_MS 1000u
#define TACMAG_MASTER_NODE_TIMEOUT_MS 6000u
/* Vecino directo sin HELLO/HEARTBEAT: su arista caduca como en el
 * esclavo. Los nodos lejanos con aristas en el grafo NO caducan por
 * silencio (su heartbeat es TTL 1 y nunca llega): salen cuando un
 * NEIGHBOR de desconexión borra sus aristas. Antes todo nodo lejano
 * desaparecía de la forma a los 6 s de reposo. */
#define TACMAG_MASTER_DIRECT_TIMEOUT_MS 3500u
#define TACMAG_MASTER_ACK_TIMEOUT_MS 120u
#define TACMAG_MASTER_ACK_MAX_RETRIES 7u
/* Cola de órdenes con ritmo por lado de salida: una orden ocupa
 * ~13 ms de medio en el primer enlace a 19200 (su ACK contiende en
 * el mismo enlace y lo absorbe la cola TX del HAL). Despachar sin
 * ritmo desborda esa cola y pierde órdenes (medido en
 * firmware/robustez); la app puede pedir el panel entero de golpe
 * y el maestro lo dosifica, fusionando por destino. */
#define TACMAG_MASTER_ORDER_QUEUE 64u
#define TACMAG_MASTER_ORDER_PACE_MS 25u
#define TACMAG_MASTER_SIDE_COUNT 4u
#define TACMAG_MASTER_ALL_SIDES_MASK 0x0Fu

/* Roles: 0..2 son los del protocolo v0; 3..5 son la extensión
 * propuesta para módulos de capacidad (docs/actual/modulos.md). Un HELLO
 * extendido puede llevar además capacidades (u16 LE) y nivel de
 * batería (u8, 255 = n/a) tras los 4 bytes v0. */
typedef enum {
    TACMAG_NODE_ROLE_SLAVE = 0,
    TACMAG_NODE_ROLE_MASTER = 1,
    TACMAG_NODE_ROLE_USB = 2,
    TACMAG_NODE_ROLE_BATTERY = 3,
    TACMAG_NODE_ROLE_SOUND = 4,
    TACMAG_NODE_ROLE_RADIO = 5
} tacmag_node_role_t;

enum {
    TACMAG_CAP_LIGHT = 1u << 0,
    TACMAG_CAP_TOUCH = 1u << 1,
    TACMAG_CAP_COORDINATOR = 1u << 2,
    TACMAG_CAP_POWER_SOURCE = 1u << 3,
    TACMAG_CAP_SOUND = 1u << 4,
    TACMAG_CAP_RADIO = 1u << 5
};

typedef struct {
    bool used;
    uint32_t id;
    uint8_t role;
    uint16_t capabilities;
    uint8_t fw_major;
    uint8_t fw_minor;
    uint8_t battery_pct;          /* 255 = desconocido */
    uint16_t rail_mv;
    uint16_t usb_budget_ma;
    tacmag_power_order_t usb_order;
    uint32_t last_announcement_ms;
    tacmag_side_t announcement_side;
    uint32_t neighbor_id[TACMAG_MASTER_SIDE_COUNT]; /* 0 = ninguno */
    uint32_t last_seen_ms;
    /* Dedo puesto y última señal de vida: el esclavo repite el
     * TOUCH pulsado cada 200 ms; el callback on_touch solo se
     * llama en transiciones, la repetición solo refresca esto.
     * El toque largo exige que el esclavo confirme la duración
     * umbral, no solo un refresco fresco (ver tacmag_lua.h). */
    bool touch_pressed;
    uint32_t last_touch_refresh_ms;
    uint16_t last_touch_held_ms; /* duración confirmada por esclavo */
    uint16_t last_touch_seq;   /* última trama TOUCH aceptada */
    bool last_touch_seq_valid;
    uint8_t touch_boot_epoch;  /* época del esclavo en curso */
    bool touch_boot_epoch_valid;
    /* Coordenada de pantalla (solo píxeles alcanzables por
     * aristas píxel-píxel desde el maestro). */
    bool has_coord;
    int16_t x;
    int16_t y;
    /* Última orden enviada a este píxel: un re-render idéntico de la
     * app no genera tráfico. Caduca a los 2 s para que el refresco
     * periódico sane una orden perdida aguas abajo. */
    bool last_order_valid;
    uint8_t last_order_type;
    uint8_t last_order_len;
    uint8_t last_order_payload[8];
    uint32_t last_order_ms;
} tacmag_master_node_t;

typedef struct {
    uint16_t width;
    uint16_t height;
    uint16_t count;               /* píxeles con coordenada */
    uint16_t known_pixels;        /* píxeles conocidos, con o sin celda */
    int16_t min_x;
    int16_t min_y;
    bool is_rectangle;
    uint16_t batteries;
    uint16_t sound_modules;
    uint16_t radio_modules;
} tacmag_shape_t;

typedef struct tacmag_master tacmag_master_t;

typedef struct {
    void *ctx;
    /* Transmitir bytes COBS+0x00 por un lado físico. */
    void (*tx)(void *ctx, tacmag_side_t side, const uint8_t *bytes, size_t len);
    uint32_t (*now_ms)(void *ctx);
    /* LED del propio píxel maestro (orden local, sin cable). */
    void (*local_light)(void *ctx, uint8_t type, const uint8_t *payload,
                        uint8_t payload_len);
    /* Eventos hacia la aplicación. Cualquiera puede ser NULL. */
    void (*on_touch)(void *ctx, const tacmag_master_node_t *pixel,
                     bool pressed, uint16_t held_ms);
    void (*on_shape)(void *ctx, const tacmag_shape_t *shape);
    void (*on_capability)(void *ctx, const char *capability, bool present,
                          uint32_t node_id);
    void (*on_power)(void *ctx, uint8_t brightness_limit);
    void (*log)(void *ctx, const char *message);
    bool bench_power; /* alimentación de laboratorio al arrancar */
} tacmag_master_hal_t;

typedef struct {
    uint8_t type;
    uint32_t dst;
    uint8_t payload_len;
    uint8_t payload[8];
} tacmag_master_order_t;

struct tacmag_master {
    tacmag_master_hal_t hal;
    uint32_t id;
    uint16_t next_seq;
    tacmag_parser_t parsers[TACMAG_MASTER_SIDE_COUNT];
    tacmag_dedup_t dedup;
    tacmag_master_node_t nodes[TACMAG_MASTER_MAX_NODES];
    uint32_t last_hello_ms;
    /* Los maestros secundarios conservan el catálogo y relevan al ganador. */
    tacmag_power_order_t brightness_order;
    tacmag_display_receiver_t display_receiver;
    /* Emisor de fotogramas. Un mapa estable y un buffer de RGB por ID. */
    uint32_t display_ids[TACMAG_DISPLAY_SLOTS];
    uint8_t display_rgb[TACMAG_DISPLAY_SLOTS][3];
    uint16_t display_epoch, display_frame;
    uint8_t display_count, display_index, display_round, display_phase,
            display_brightness, display_refresh_index;
    uint32_t display_next_ms, display_refresh_ms, display_last_present_ms;
    bool display_enabled, display_have_frame;
    uint32_t coordinator_id;
    uint8_t uplink_mask;
    uint8_t report_mask;
    uint32_t last_report_ms, last_refresh_ms;
    uint8_t touch_boot_epoch;
    uint32_t touch_since_ms, last_touch_repeat_ms;
    uint32_t direct_id[TACMAG_MASTER_SIDE_COUNT];
    uint32_t direct_last_seen_ms[TACMAG_MASTER_SIDE_COUNT];
    /* Una orden pendiente de ACK de enlace, con reintentos como el
     * esclavo. Enviar otra orden la sustituye (limitación v0: en
     * ráfagas de letras solo la última tiene reintento garantizado;
     * el ACK salto a salto de los esclavos cubre el resto). */
    bool ack_pending;
    uint16_t ack_seq;
    uint32_t ack_origin;
    uint8_t ack_side_mask;
    uint8_t ack_retries_left;
    uint32_t ack_deadline_ms;
    uint8_t ack_wire[TACMAG_MAX_WIRE];
    size_t ack_wire_len;
    tacmag_master_order_t order_queue[TACMAG_MASTER_ORDER_QUEUE];
    unsigned order_head, order_tail, order_count;
    uint32_t order_last_dispatch_ms[TACMAG_MASTER_SIDE_COUNT];
    void *file_ctx;
    uint8_t (*file_request)(void *, const tacmag_frame_t *, uint32_t, uint8_t *);
    bool local_supply;
    bool usb_powered;
    uint16_t usb_available_ma;    /* mejor ruta remota, sin sumar fuentes */
    uint8_t brightness_limit;     /* límite global vigente 0..255 */
    bool shape_dirty;
    /* Diagnóstico */
    uint32_t stat_touches;
    uint32_t stat_orders;
    uint32_t stat_unknown_nodes;
    uint32_t stat_ack_timeouts;
    uint32_t stat_ack_retries;
    uint32_t stat_duplicates;
    uint32_t stat_orders_dropped; /* cola de órdenes llena */
    uint32_t stat_orders_coalesced;
    uint32_t stat_orders_skipped; /* idéntica a la última, sin tráfico */ /* sustituida en cola por una
                                       más nueva al mismo píxel */
};

void tacmag_master_init(tacmag_master_t *master,
                        const tacmag_master_hal_t *hal, uint32_t id);
bool tacmag_master_is_coordinator(const tacmag_master_t *master);
/* Solo para la fuente local del banco. En producto se usan los HELLO. */
void tacmag_master_set_usb_powered(tacmag_master_t *master, bool powered);
/* Byte recibido por un lado (ISR/PIO en el chip). */
void tacmag_master_rx_byte(tacmag_master_t *master, tacmag_side_t side,
                           uint8_t byte);
/* Toque en el propio píxel maestro (tacto por software o TTP223). */
void tacmag_master_local_touch(tacmag_master_t *master, bool pressed,
                               uint16_t held_ms);
/* HELLO periódico, expiración de nodos, aviso de forma si cambió. */
void tacmag_master_tick(tacmag_master_t *master);

const tacmag_master_node_t *tacmag_master_find(const tacmag_master_t *master,
                                               uint32_t id);
void tacmag_master_shape(const tacmag_master_t *master, tacmag_shape_t *out);
/* Índice de celda dentro de una región, o -1 (como region_index en Lua). */
int tacmag_master_region_index(const tacmag_master_t *master,
                               const tacmag_master_node_t *pixel,
                               int region_x, int region_y,
                               int region_w, int region_h);
/* Nivel medio de baterías conocidas 0..100, o -1 si no se sabe. */
int tacmag_master_power_level(const tacmag_master_t *master);
bool tacmag_master_has_capability(const tacmag_master_t *master,
                                  uint16_t capability);
/* Órdenes de luz. Devuelven false si el destino no es un píxel
 * conocido (salvo el propio maestro). El brillo pedido se recorta
 * al límite global vigente. */
/* Colores indexados por entrada de master->nodes. false = ocupado;
 * llamar de nuevo sin avanzar la animación. No altera el cuadro visible. */
bool tacmag_master_present(tacmag_master_t *master,
                           const uint8_t rgb[][3], uint8_t brightness);
bool tacmag_master_light(tacmag_master_t *master, uint32_t dst,
                         uint8_t r, uint8_t g, uint8_t b, uint8_t brightness);
bool tacmag_master_blink(tacmag_master_t *master, uint32_t dst,
                         uint8_t r, uint8_t g, uint8_t b, uint8_t brightness,
                         uint16_t period_ms, uint16_t phase_ms, bool breathe);
bool tacmag_master_pattern(tacmag_master_t *master, uint32_t dst,
                           uint8_t pattern, uint8_t brightness);
bool tacmag_master_off(tacmag_master_t *master, uint32_t dst);
void tacmag_master_all_off(tacmag_master_t *master);
/* Difunde el límite global a todos (BRIGHTNESS_LIMIT broadcast). */
void tacmag_master_broadcast_brightness_limit(tacmag_master_t *master);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_MASTER_H */
