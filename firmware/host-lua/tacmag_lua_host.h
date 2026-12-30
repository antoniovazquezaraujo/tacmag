/*
 * TacMag — arnés host: Lua real + maestro portable + emulador de malla.
 *
 * Conecta las tres piezas que en el producto irán separadas:
 *  - la aplicación Lua (simulator/lua (ejemplos .lua)) sobre el binding
 *    firmware/rp2354-master/tacmag_lua.c, compilado con
 *    -DTACMAG_WITH_LUA contra Lua 5.4 de tools/lua;
 *  - la lógica portable del maestro (tacmag_master.c);
 *  - los esclavos virtuales del emulador firmware/host-sim, que
 *    ejecutan la lógica real del nodo y hablan el protocolo v0
 *    (COBS+CRC) por enlaces virtuales.
 *
 * Qué NO prueba: el chip RP2354/CH32V203, TouchKey, la parte
 * analógica ni tiempos exactos. Sí prueba de punta a punta que un
 * toque en un esclavo llega a Lua y que las órdenes de Lua llegan
 * como luz a los esclavos.
 */
#ifndef TACMAG_LUA_HOST_H
#define TACMAG_LUA_HOST_H

#include <stdbool.h>
#include <stdint.h>

#include "tacmag_lua.h"
#include "tacmag_master.h"
#include "tacmag_mesh_sim.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    tacmag_sim_t sim;
    tacmag_master_t master;
    tacmag_lua_app_t *app;
    uint32_t master_id;
    bool master_placed;
    /* LED local del propio píxel maestro (última orden local). */
    uint8_t local_type; /* TACMAG_MSG_* o 0 si aún ninguna */
    uint8_t local_r, local_g, local_b;
    uint8_t local_pattern;
    int local_orders;
    /* Último mensaje de log de Lua/maestro (errores incluidos). */
    char last_log[256];
    int log_count;
} tacmag_lua_host_t;

void tacmag_lua_host_init(tacmag_lua_host_t *host);
/* Coloca el maestro (una sola vez) y esclavos en la rejilla. */
bool tacmag_lua_host_add_master(tacmag_lua_host_t *host,
                                int x, int y, uint32_t id);
bool tacmag_lua_host_add_slave(tacmag_lua_host_t *host,
                               int x, int y, uint32_t id);
/* Crea el estado Lua y ejecuta el script (ruta o buffer). Devuelve
 * false y deja el error en last_log si Lua falla. Cargar de nuevo
 * sustituye la aplicación anterior. */
bool tacmag_lua_host_load_file(tacmag_lua_host_t *host, const char *path);
bool tacmag_lua_host_load_string(tacmag_lua_host_t *host,
                                 const char *name, const char *code);
/* Avanza ms: enlaces virtuales, tick de esclavos, maestro y
 * temporizadores Lua, en pasos de 1 ms. */
void tacmag_lua_host_step(tacmag_lua_host_t *host, uint32_t ms);
/* Toque en un esclavo (por el protocolo) o en el propio maestro. */
void tacmag_lua_host_touch(tacmag_lua_host_t *host, uint32_t id);
/* LED visible de un píxel: esclavo según su motor de luz, maestro
 * según su última orden local (patrones como color aproximado). */
void tacmag_lua_host_led(tacmag_lua_host_t *host, uint32_t id,
                         uint8_t *r, uint8_t *g, uint8_t *b);
void tacmag_lua_host_shape(tacmag_lua_host_t *host, tacmag_shape_t *out);
void tacmag_lua_host_destroy(tacmag_lua_host_t *host);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_LUA_HOST_H */
