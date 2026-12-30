/*
 * TacMag — emulador de malla en PC.
 *
 * Ejecuta la lógica portable real del nodo esclavo
 * (firmware/ch32v203-node/tacmag_node.c) como nodos virtuales en una
 * rejilla, conectados por enlaces serie virtuales que transportan las
 * tramas reales del protocolo v0 (COBS+CRC, byte a byte, con retardo).
 * Incluye un maestro virtual mínimo e inyección de fallos.
 *
 * Qué NO emula: TouchKey real ni su analógica, niveles eléctricos,
 * SPICE, consumo, tiempos exactos del CH32V203, colisiones eléctricas
 * open-drain ni el chip en sí. Es un emulador de protocolo/lógica.
 */
#ifndef TACMAG_MESH_SIM_H
#define TACMAG_MESH_SIM_H

#include <stdbool.h>
#include <stdint.h>

#include "tacmag_node.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TACMAG_SIM_MAX_NODES 64
#define TACMAG_SIM_QUEUE 8192

typedef struct tacmag_sim tacmag_sim_t;

typedef struct {
    bool used;
    bool is_master;
    bool present;      /* puesto en la rejilla (quitar = false) */
    int x, y;
    uint32_t id;
    tacmag_node_t node;          /* solo esclavos */
    tacmag_hal_t hal;
    tacmag_sim_t *sim;
    int index;
    /* Maestro virtual */
    tacmag_parser_t m_parsers[TACMAG_SIDE_COUNT];
    tacmag_dedup_t m_dedup;
    uint16_t m_next_seq;
    uint32_t m_last_hello_ms;
    int m_touches;
    uint32_t m_last_touch_src;
    bool m_last_touch_pressed;
    int m_neighbor_events;
    /* Maestro externo (p. ej. tacmag_master + Lua en host-lua):
     * si ext_rx no es NULL, los bytes y el tick van a él en vez de
     * al maestro virtual mínimo. */
    void *ext_ctx;
    void (*ext_rx)(void *ctx, tacmag_side_t side, uint8_t byte);
    void (*ext_tick)(void *ctx);
} tacmag_sim_node_t;

typedef struct {
    uint32_t deliver_ms;
    int target;        /* índice de nodo destino */
    tacmag_side_t side;/* lado por el que entra */
    uint8_t byte;
} tacmag_sim_event_t;

struct tacmag_sim {
    tacmag_sim_node_t nodes[TACMAG_SIM_MAX_NODES];
    int node_count;
    uint32_t now_ms;
    tacmag_sim_event_t queue[TACMAG_SIM_QUEUE];
    int q_head, q_tail;
    /* Fallos */
    uint32_t cut_until_ms;       /* microcorte global de enlaces */
    int corrupt_next_bytes;      /* próximos N bytes se corrompen */
    int drop_next_bytes;         /* próximos N bytes se pierden */
    uint32_t stat_bytes, stat_corrupted, stat_dropped, stat_cut;
};

/* Cada trama tarda 1 ms en cruzar un enlace (a 19200 baudios una
 * trama corta son ~11 ms; para tiempos realistas y colisiones está
 * firmware/robustez). Aquí se valida orden y timeouts. */
void tacmag_sim_init(tacmag_sim_t *sim);
/* Añade esclavo/master en (x,y); devuelve índice o -1. Arranca con energía. */
int tacmag_sim_add_slave(tacmag_sim_t *sim, int x, int y, uint32_t id);
int tacmag_sim_add_master(tacmag_sim_t *sim, int x, int y, uint32_t id);
tacmag_sim_node_t *tacmag_sim_find(tacmag_sim_t *sim, uint32_t id);
/* Quitar/poner píxel: quitar = sin energía y fuera de la rejilla. */
void tacmag_sim_remove(tacmag_sim_t *sim, uint32_t id);
void tacmag_sim_place(tacmag_sim_t *sim, uint32_t id);
/* Energía de un nodo/fragmento: false = apagado total. */
void tacmag_sim_set_power(tacmag_sim_t *sim, uint32_t id, bool powered);
/* Fallos: microcorte de todos los enlaces durante ms; corromper o
 * perder los próximos N bytes que crucen enlaces. */
void tacmag_sim_microcut(tacmag_sim_t *sim, uint32_t duration_ms);
void tacmag_sim_corrupt_next(tacmag_sim_t *sim, int bytes);
void tacmag_sim_drop_next(tacmag_sim_t *sim, int bytes);
/* Acciones */
void tacmag_sim_touch(tacmag_sim_t *sim, uint32_t id, bool pressed);
void tacmag_sim_master_light(tacmag_sim_t *sim, uint32_t dst,
                             uint8_t r, uint8_t g, uint8_t b, uint8_t brightness);
void tacmag_sim_master_off(tacmag_sim_t *sim, uint32_t dst);
/* Conecta un maestro externo al nodo maestro de la rejilla y le
 * permite transmitir por un lado físico (enlaces virtuales). */
void tacmag_sim_set_external_master(tacmag_sim_t *sim, uint32_t id,
                                    void *ctx,
                                    void (*rx)(void *, tacmag_side_t, uint8_t),
                                    void (*tick)(void *));
void tacmag_sim_master_tx(tacmag_sim_t *sim, uint32_t id,
                          tacmag_side_t side,
                          const uint8_t *bytes, size_t len);
/* Avanza el tiempo ms a ms: entrega bytes, tick de nodos y maestro. */
void tacmag_sim_step(tacmag_sim_t *sim, uint32_t ms);
/* LED actual de un esclavo (último emitido por su HAL). */
void tacmag_sim_led(tacmag_sim_t *sim, uint32_t id,
                    uint8_t *r, uint8_t *g, uint8_t *b);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_MESH_SIM_H */
