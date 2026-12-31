/*
 * TacMag — simulador temporizado de malla para validación de robustez.
 *
 * A diferencia de firmware/host-sim (1 ms por enlace, maestro virtual),
 * aquí corren la lógica portable REAL del esclavo (tacmag_node) y del
 * maestro (tacmag_master) sobre enlaces semidúplex con tiempo de cable
 * realista a 19200 baudios 8N1: cada byte ocupa 10 tiempos de bit
 * (0,5208 ms). Unidad de tiempo interna: 1 tick = 1/192000 s, de modo
 * que un byte = 100 ticks y 1 ms = 192 ticks, sin flotantes.
 *
 * Modelo de enlace (un hilo open-drain por lado, compartido por ambos
 * sentidos):
 *  - Cada nodo tiene una cola TX por lado (como el anillo del HAL).
 *    Si la cola está llena, la trama entera se descarta y se cuenta.
 *  - Con CSMA activado (defecto, como manda docs/actual/protocolo-v0.md):
 *    antes de transmitir se escucha el medio; si está ocupado se
 *    espera a que quede libre y se añade un backoff aleatorio
 *    0-1,5 ms. Dos nodos cuyo backoff expira en el mismo tick pueden
 *    colisionar igualmente.
 *  - Con CSMA desactivado se transmite en cuanto hay trama: si el
 *    vecino transmite a la vez, los bytes solapados llegan garabateados
 *    (AND de ambos, como el wired-AND open-drain) y la trama se pierde
 *    por CRC/COBS. Sirve para medir cuánto aporta el CSMA.
 *  - Fallos inyectables por trama en el medio: pérdida, corrupción de
 *    un bit, duplicado (copia retardada), microcortes (global o por
 *    enlace, también a mitad de trama) y ruido crudo en un parser.
 *
 * Qué NO modela: niveles eléctricos, forma de onda, tiempos de ISR del
 * chip, TouchKey analógico, consumo ni caída de tensión. Los relojes
 * de nodo son el reloj global (sin deriva salvo el desfase de boot que
 * introduzca el escenario escalonando el encendido).
 */
#ifndef TACMAG_RSIM_H
#define TACMAG_RSIM_H

#include <stdbool.h>
#include <stdint.h>

#include "tacmag_master.h"
#include "tacmag_node.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RSIM_MAX_NODES 160
#define RSIM_TICKS_PER_MS 192u
#define RSIM_BYTE_TICKS 100u /* 10 bits a 19200 baudios */
#define RSIM_TX_QUEUE_FRAMES 64
#define RSIM_MAX_TOUCH_LOG 512

typedef struct rsim rsim_t;

typedef struct {
    bool used;
    bool is_master;
    bool present; /* puesto en la rejilla */
    bool powered; /* esclavos: energía; maestro: en marcha */
    int x, y;
    uint32_t id;
    tacmag_node_t node;     /* esclavo */
    tacmag_master_t master; /* maestro */
    tacmag_hal_t hal;
    tacmag_master_hal_t mhal;
    rsim_t *sim;
    int index;
    /* Registro de toques vistos por este maestro. */
    uint8_t light_type, light_len, light_payload[8];
    uint16_t last_touch_held_ms;
    int touches;
    uint32_t last_touch_src;
    bool last_touch_pressed;
    uint64_t last_touch_tick;
    int shape_events;
    tacmag_shape_t last_shape;
} rsim_node_t;

typedef struct {
    uint64_t frames_tx;      /* tramas puestas en el medio */
    uint64_t bytes_tx;       /* bytes puestos en el medio */
    uint64_t frames_by_type[256];
    uint64_t collisions;     /* arranques con el medio ocupado (sin CSMA
                                o backoff empatado) */
    uint64_t garbled_bytes;  /* bytes solapados por colisión */
    uint64_t dropped_fault;  /* tramas perdidas por inyección */
    uint64_t corrupted_fault;/* tramas con un bit volteado */
    uint64_t duplicated_fault;
    uint64_t cut_bytes;      /* bytes que no llegaron por microcorte */
    uint64_t queue_drops;    /* tramas descartadas por cola TX llena */
    uint64_t noise_bytes;
    int max_queue_depth;
    uint64_t max_queue_wait_ticks;
    uint64_t busy_ticks_max_link; /* enlace más ocupado (suma de
                                     duraciones; >100% si hubo solape) */
} rsim_stats_t;

struct rsim {
    rsim_node_t nodes[RSIM_MAX_NODES];
    int node_count;
    uint64_t now_ticks;
    uint32_t rng;
    bool csma;
    int tx_queue_frames; /* capacidad efectiva por lado */
    /* Fallos probabilísticos por trama en el medio (0..1). */
    double drop_p, corrupt_p, dup_p;
    uint32_t dup_delay_ms;
    /* Microcorte global y por enlace (extremos por id, 0 = ninguno). */
    uint64_t cut_until_tick;
    uint32_t cut_a, cut_b;
    uint64_t link_cut_until_tick;
    rsim_stats_t stats;
    void *impl; /* colas/eventos internos */
};

void rsim_init(rsim_t *sim, uint32_t seed);
void rsim_free(rsim_t *sim);
int rsim_add_slave(rsim_t *sim, int x, int y, uint32_t id);
int rsim_add_master(rsim_t *sim, int x, int y, uint32_t id);
rsim_node_t *rsim_find(rsim_t *sim, uint32_t id);

/* Quitar/poner (hot-plug) y energía de fragmento. Poner un esclavo =
 * boot con HELLO; poner un maestro = reinicio del maestro portable. */
void rsim_remove(rsim_t *sim, uint32_t id);
void rsim_place(rsim_t *sim, uint32_t id);
void rsim_set_power(rsim_t *sim, uint32_t id, bool powered);

void rsim_touch(rsim_t *sim, uint32_t id, bool pressed);
/* Orden de luz vía el maestro real indicado (devuelve su bool). */
bool rsim_master_light(rsim_t *sim, uint32_t master_id, uint32_t dst,
                       uint8_t r, uint8_t g, uint8_t b, uint8_t brightness);
bool rsim_master_off(rsim_t *sim, uint32_t master_id, uint32_t dst);

/* Fallos. */
void rsim_microcut(rsim_t *sim, uint32_t duration_ms);
void rsim_link_cut(rsim_t *sim, uint32_t a, uint32_t b, uint32_t duration_ms);
void rsim_inject_noise(rsim_t *sim, uint32_t id, tacmag_side_t side,
                       const uint8_t *bytes, size_t len, uint32_t delay_ms);
/* Inyecta una trama cruda ya codificada en el parser de un nodo/lado
 * (duplicados retardados, reordenación, tramas forjadas). */
void rsim_inject_wire(rsim_t *sim, uint32_t id, tacmag_side_t side,
                      const uint8_t *wire, size_t len, uint32_t delay_ms);

/* Avanza el tiempo simulado procesando eventos y ticks de 1 ms. */
void rsim_step_ms(rsim_t *sim, uint32_t ms);
/* Salta el reloj sin procesar eventos (p. ej. hasta el wrap de
 * 32 bits de now_ms): desplaza también los eventos programados. */
void rsim_jump_ms(rsim_t *sim, uint32_t ms);
uint32_t rsim_now_ms(const rsim_t *sim);
void rsim_led(rsim_t *sim, uint32_t id, uint8_t *r, uint8_t *g, uint8_t *b);
/* Ticks de medio ocupado acumulados en el enlace a-b (y el máximo
 * entre enlaces): utilización en una ventana = delta / ticks ventana. */
uint64_t rsim_link_busy_ticks(const rsim_t *sim, uint32_t a, uint32_t b);
uint64_t rsim_max_link_busy_ticks(const rsim_t *sim);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_RSIM_H */
