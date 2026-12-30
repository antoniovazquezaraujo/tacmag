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
 * Ver docs/protocolo-v0.md para tiempos y reglas.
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
#define TACMAG_ACK_MAX_RETRIES 3u
#define TACMAG_SIDE_COUNT 4u
#define TACMAG_ALL_SIDES_MASK 0x0Fu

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
    tacmag_hal_t hal;
    uint32_t id;
    uint32_t coordinator_id; /* 0 = aún desconocido */
    int8_t coordinator_side; /* lado hacia el maestro (padre), -1 si no */
    uint8_t coordinator_ttl; /* TTL del anuncio: mayor = más cerca */
    tacmag_node_state_t state;
    uint16_t next_seq;
    tacmag_parser_t parsers[TACMAG_SIDE_COUNT];
    tacmag_dedup_t dedup;
    tacmag_neighbor_t neighbors[TACMAG_SIDE_COUNT];
    tacmag_light_t light;
    uint32_t boot_ms;
    uint32_t last_hello_ms;
    uint32_t last_heartbeat_ms;
    /* Un solo mensaje pendiente de ACK en v0 (ver protocolo). */
    bool ack_pending;
    uint16_t ack_seq;
    uint8_t ack_side_mask;
    uint8_t ack_retries_left;
    uint32_t ack_deadline_ms;
    uint8_t ack_wire[TACMAG_MAX_WIRE];
    size_t ack_wire_len;
    /* Diagnóstico */
    uint32_t stat_forwarded;
    uint32_t stat_touches_sent;
    uint32_t stat_ack_timeouts;
} tacmag_node_t;

void tacmag_node_init(tacmag_node_t *node, const tacmag_hal_t *hal, uint32_t id);
/* Energía: false = apagado total (LED off, ignora todo);
 * true = boot: HELLO por los 4 lados y a funcionar. */
void tacmag_node_set_power(tacmag_node_t *node, bool powered);
/* Byte recibido por un lado (ISR USART en el chip). */
void tacmag_node_rx_byte(tacmag_node_t *node, tacmag_side_t side, uint8_t byte);
/* Evento táctil ya filtrado (debounce/calibración en el HAL TouchKey). */
void tacmag_node_touch(tacmag_node_t *node, bool pressed, uint16_t held_ms);
/* Avance de tiempo: latidos, timeouts, reintentos ACK, animación. */
void tacmag_node_tick(tacmag_node_t *node);
uint8_t tacmag_node_neighbor_mask(const tacmag_node_t *node);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_NODE_H */
