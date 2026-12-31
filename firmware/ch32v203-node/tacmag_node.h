/*
 * TacMag — máquina de estados del nodo esclavo (portable).
 *
 * Reutiliza el codec de firmware/common/tacmag_protocol y el motor de
 * luz local. No conoce el CH32V203: el HAL (tacmag_hal.h) abstrae
 * transmisión por lado, LED y reloj; la entrada llega por eventos
 * (rx_byte, touch, set_power, tick) que en el chip alimentan las ISR
 * de los 4 USART, el TouchKey y el temporizador de 1 ms.
 *
 * Estados: OFF (sin energía: no luce, no responde, no reenvía) y
 * ACTIVE (boot -> HELLO, latido, vecinos, toques, órdenes, reenvío).
 * Ver docs/actual/protocolo-v0.md para tiempos y reglas.
 *
 * Guarda de raíl (phantom power, docs/historia/comunicacion-electrica.md):
 * el borde es + GND D GND + (un D por lado). En un acople parcial
 * D/GND pueden tocar sin que '+' toque, y el pull-up del vecino
 * encendido levantaría el raíl de 3,3 V a ~2,2 V sin aislamiento.
 * La defensa principal es hardware (aislamiento power-off en cada
 * D + supervisor de 2,93 V); esta guarda es la segunda capa: si el
 * HAL reporta la tensión del bus de 5 V (tacmag_node_set_rail_mv),
 * el nodo solo arranca con bus >= 4,00 V estable 20 ms y se apaga
 * de forma segura si cae bajo 3,70 V durante 5 ms (histéresis
 * 300 mV). Sin reporte de raíl (simuladores de escritorio) se
 * asume válido, como hasta ahora; en placa el HAL debe reportar.
 */
#ifndef TACMAG_NODE_H
#define TACMAG_NODE_H

#include <stdbool.h>
#include <stdint.h>

#include "tacmag_hal.h"
#include "tacmag_light.h"
#include "tacmag_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TACMAG_FW_MAJOR 0u
#define TACMAG_FW_MINOR 1u
#define TACMAG_HELLO_PERIOD_MS 5000u
#define TACMAG_HEARTBEAT_PERIOD_MS 1000u
#define TACMAG_NEIGHBOR_TIMEOUT_MS 3500u
#define TACMAG_ACK_TIMEOUT_MS 120u
/* Señal de vida del dedo: el esclavo repite el TOUCH pulsado
 * cada 200 ms sin ACK durante el primer segundo. El maestro
 * exige refresco fresco (<350 ms) para derivar el toque largo
 * de 600 ms: retirar el píxel pulsado lo deja sin energía, corta
 * la repetición y no hay toque largo fantasma (p. ej. borrado
 * accidental), aunque tarde segundos en notar la desaparición
 * por timeout de vecino. Pasado ese segundo el toque largo ya
 * disparó o no va a disparar, y repetir solo congestionaría. */
#define TACMAG_TOUCH_REPEAT_MS 200u
#define TACMAG_TOUCH_REPEAT_WINDOW_MS 1000u
/* 7 reintentos x 120 ms: ventana ~1 s, cubre microcortes y
 * rebotes de contacto largos; el coste solo se paga al fallar. */
#define TACMAG_ACK_MAX_RETRIES 7u
/* Sin anuncio del coordinador durante este tiempo se olvida (el
 * maestro anuncia cada 1 s): cubre maestro que desaparece y relevo
 * entre dos maestros. Antes un coordinador remoto nunca expiraba. */
#define TACMAG_COORDINATOR_TIMEOUT_MS 3500u
/* Informes NEIGHBOR acompasados: en el descubrimiento de un 8x8
 * todos los nodos informan a la vez y el enlace raíz serializa
 * decenas de tramas; acompasar evita desbordar las colas TX. */
#define TACMAG_REPORT_PACE_MS 50u
/* Refresco lento de aristas: sana un informe perdido sin inundar. */
#define TACMAG_REPORT_REFRESH_MS 30000u
/* Caché de rutas aprendidas (dst -> lado) para no inundar órdenes. */
#define TACMAG_ROUTE_ENTRIES 32u
#define TACMAG_ROUTE_EXPIRY_MS 60000u
#define TACMAG_SIDE_COUNT 4u
#define TACMAG_ALL_SIDES_MASK 0x0Fu
/* Guarda de raíl: umbrales sobre el bus de 5 V entre piezas. El
 * phantom sin aislamiento deja el bus/3,3 V muy por debajo de
 * 3,70 V; el mínimo de diseño en el píxel lejano es 4,2 V, así que
 * 4,00 V de arranque no excluye píxeles válidos de una malla sana. */
#define TACMAG_RAIL_ON_MV 4000u
#define TACMAG_RAIL_OFF_MV 3700u
#define TACMAG_RAIL_ON_STABLE_MS 20u
#define TACMAG_RAIL_OFF_STABLE_MS 5u

typedef enum {
    TACMAG_NODE_OFF = 0,   /* sin energía: apagado del todo */
    TACMAG_NODE_ACTIVE
} tacmag_node_state_t;

typedef struct {
    bool present;
    uint32_t id;
    uint32_t last_seen_ms;
} tacmag_neighbor_t;

typedef struct {
    bool used;
    bool seq_valid; /* false si se aprendió del payload NEIGHBOR */
    uint32_t dst;
    uint16_t last_seq;
    uint32_t last_seen_ms;
    int8_t side;
} tacmag_route_t;

typedef struct {
    tacmag_hal_t hal;
    uint32_t id;
    bool usb_gateway, usb_connected;
    uint16_t usb_budget_ma;
    void *usb_ctx;
    void (*usb_write)(void *, const uint8_t *, size_t);
    uint32_t coordinator_id; /* 0 = aún desconocido */
    int8_t coordinator_side; /* lado hacia el maestro (padre), -1 si no */
    uint8_t coordinator_ttl; /* TTL del anuncio: mayor = más cerca */
    uint8_t coordinator_role; /* solo maestro */
    uint32_t coordinator_last_seen_ms;
    uint16_t coordinator_seq; /* época del anuncio: reparenta cada HELLO */
    bool coordinator_seq_valid;
    uint32_t last_coordinator_id; /* para avisar desconexiones tras
                                     expirar el coordinador */
    tacmag_node_state_t state;
    /* Guarda de raíl: power_requested = set_power(true) recibido;
     * rail_reported = el HAL ya reportó tensión (en placa siempre);
     * rail_valid = veredicto con histéresis; rail_candidate_since_ms
     * = desde cuándo se cumple la condición de cambio pendiente. */
    bool power_requested;
    bool rail_reported;
    bool rail_valid;
    bool rail_candidate;
    uint32_t rail_candidate_since_ms;
    uint16_t rail_mv; /* última tensión de bus reportada */
    uint16_t next_seq;
    tacmag_parser_t parsers[TACMAG_SIDE_COUNT];
    tacmag_dedup_t dedup;
    tacmag_neighbor_t neighbors[TACMAG_SIDE_COUNT];
    tacmag_light_t light;
    uint32_t boot_ms;
    uint32_t last_hello_ms;
    uint32_t last_heartbeat_ms;
    /* Último HELLO/HEARTBEAT/ACK propio POR LADO: solo esas tramas
     * marcan liveness en el vecino físico de ese lado, así que la
     * supresión del heartbeat adaptativo se decide por lado. Una
     * marca global hacía que el tráfico por un lado silenciara el
     * latido hacia los demás y el vecino de otro lado nos diera
     * por desaparecidos (falsa desconexión, 2026-12-30). */
    uint32_t last_link_tx_ms[TACMAG_SIDE_COUNT];
    /* Última actividad de usuario/aplicación para el sueño. Se excluye
     * el mantenimiento de enlaces y de topología, incluso al reenviarlo. */
    uint32_t last_user_activity_ms;
    /* Un solo mensaje pendiente de ACK en v0 (ver protocolo): propio
     * o reenviado (ACK salto a salto). Un pendiente propio no lo
     * pisa un reenvío; entre reenvíos se conserva el primero. */
    bool ack_pending;
    bool ack_is_own;
    uint32_t ack_expected_src; /* origen de la trama pendiente */
    uint16_t ack_seq;
    uint8_t ack_side_mask;
    uint8_t ack_retries_left;
    uint32_t ack_deadline_ms;
    uint8_t ack_wire[TACMAG_MAX_WIRE];
    size_t ack_wire_len;
    tacmag_route_t routes[TACMAG_ROUTE_ENTRIES];
    uint8_t report_mask; /* lados E/S con informe NEIGHBOR pendiente */
    uint8_t report_repeat_mask; /* repetición única a los 3 s: sana
                                   un informe perdido en un bucle de
                                   padres transitorio del boot */
    uint32_t report_repeat_ms;
    uint32_t last_report_ms;
    uint32_t last_refresh_ms;
    bool touch_pressed;        /* dedo puesto según el HAL */
    uint32_t touch_since_ms;
    uint8_t touch_boot_epoch;  /* cambia en cada boot (payload TOUCH) */
    uint32_t last_touch_repeat_ms;
    /* Diagnóstico */
    uint32_t stat_forwarded;
    uint32_t stat_forward_unicast;
    uint32_t stat_duplicates;
    uint32_t stat_foreign_orders;
    uint32_t stat_touches_sent;
    uint32_t stat_ack_timeouts;
    uint32_t stat_ack_retries;
} tacmag_node_t;

void tacmag_node_init(tacmag_node_t *node, const tacmag_hal_t *hal, uint32_t id);
/* Energía: false = apagado total (LED off, ignora todo);
 * true = petición de boot: HELLO por los 4 lados y a funcionar,
 * pero solo si el raíl reportado es válido (ver guarda arriba);
 * si aún no lo es, queda OFF y arranca solo al validarse. */
void tacmag_node_set_power(tacmag_node_t *node, bool powered);
/* Tensión del bus de 5 V en mV (ADC PA4 con divisor 47k/47k en
 * placa). Llamar periódicamente (HAL: cada 5 ms). Primera llamada:
 * el raíl pasa a considerarse no válido hasta superar el umbral
 * de arranque de forma estable. Si cae bajo el umbral de apagado
 * estando ACTIVE: apagado seguro (LED off, sin TX, ignora RX y
 * toques) sin perder la petición de energía; al recuperarse el
 * bus, reboot con HELLO. */
void tacmag_node_set_rail_mv(tacmag_node_t *node, uint16_t rail_mv);
/* Byte recibido por un lado (ISR USART en el chip). */
void tacmag_node_rx_byte(tacmag_node_t *node, tacmag_side_t side, uint8_t byte);
/* Evento táctil ya filtrado (debounce/calibración en el HAL TouchKey). */
void tacmag_node_touch(tacmag_node_t *node, bool pressed, uint16_t held_ms);
/* Avance de tiempo: latidos, timeouts, reintentos ACK, animación. */
void tacmag_node_tick(tacmag_node_t *node);

/* Configurar antes del arranque. El presupuesto ya incluye el límite de la ruta. */
void tacmag_node_usb(tacmag_node_t *node, uint16_t budget_ma, bool connected,
                     void *ctx, void (*write)(void *, const uint8_t *, size_t));
bool tacmag_node_usb_request(tacmag_node_t *node, const tacmag_frame_t *request);
uint8_t tacmag_node_neighbor_mask(const tacmag_node_t *node);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_NODE_H */
