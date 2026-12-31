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
 * Además simula la instalación de apps por USB (paquete +
 * almacén en tacmag_app_store) y la llegada de módulos de
 * capacidad (batería/sonido/radio) inyectando tramas HELLO/POWER
 * reales del protocolo.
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

#include "tacmag_app_store.h"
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
    uint8_t local_brightness;
    uint8_t local_pattern;
    int local_orders;
    /* Log de Lua/maestro: último mensaje e historial completo. */
    char last_log[256];
    char log_history[8192];
    int log_count;
    /* Límites/permisos para la próxima app que se cargue. */
    tacmag_lua_limits_t next_limits;
    bool use_next_limits;
    uint16_t next_capabilities;
    uint16_t inject_seq;
} tacmag_lua_host_t;

void tacmag_lua_host_init(tacmag_lua_host_t *host);
/* Coloca el maestro (una sola vez) y esclavos en la rejilla. */
bool tacmag_lua_host_add_master(tacmag_lua_host_t *host,
                                int x, int y, uint32_t id);
bool tacmag_lua_host_add_slave(tacmag_lua_host_t *host,
                               int x, int y, uint32_t id);
/* Límites sandbox de la próxima carga (NULL = defectos). */
void tacmag_lua_host_set_limits(tacmag_lua_host_t *host,
                                const tacmag_lua_limits_t *limits);
/* Crea el estado Lua y ejecuta el script (ruta o buffer) con el
 * sandbox del binding. Devuelve false y deja el error en
 * last_log si Lua falla. Cargar de nuevo sustituye la app. */
bool tacmag_lua_host_load_file(tacmag_lua_host_t *host, const char *path);
bool tacmag_lua_host_load_string(tacmag_lua_host_t *host,
                                 const char *name, const char *code);
/* Valida un paquete y carga su payload con los permisos del
 * manifiesto. */
bool tacmag_lua_host_load_package(tacmag_lua_host_t *host,
                                  const uint8_t *package, size_t len,
                                  char *errbuf, size_t errbuf_len);
/* Camino completo de actualización por USB: foto de la app
 * activa, instala el paquete recibido, lo carga y lo marca
 * activo; si la carga falla, restaura la anterior entera
 * (paquete en el almacén, marca y ejecución) y devuelve false. */
bool tacmag_lua_host_install_and_activate(tacmag_lua_host_t *host,
                                          tacmag_app_store_t *store,
                                          const uint8_t *package,
                                          size_t len, bool force,
                                          char *errbuf,
                                          size_t errbuf_len);
/* Activa una app ya instalada (p. ej. elegir otra del catálogo).
 * Ojo: para actualizar la misma app usa install_and_activate,
 * porque aquí la foto previa ya sería la versión nueva. */
bool tacmag_lua_host_activate_installed(tacmag_lua_host_t *host,
                                        tacmag_app_store_t *store,
                                        const char *id,
                                        char *errbuf, size_t errbuf_len);
/* Arranque simulado: carga la app activa del almacén. */
bool tacmag_lua_host_boot_from_store(tacmag_lua_host_t *host,
                                     tacmag_app_store_t *store,
                                     char *errbuf, size_t errbuf_len);
/* Avanza ms: enlaces virtuales, tick de esclavos, maestro y
 * temporizadores Lua, en pasos de 1 ms. */
void tacmag_lua_host_step(tacmag_lua_host_t *host, uint32_t ms);
/* Toque en un esclavo (por el protocolo) o en el propio maestro. */
void tacmag_lua_host_touch(tacmag_lua_host_t *host, uint32_t id);
/* Soltar el dedo de ese píxel (TOUCH pulsado=0 por el protocolo). */
void tacmag_lua_host_release(tacmag_lua_host_t *host, uint32_t id);
/* Retira un esclavo de la malla (sin soltar: si estaba pulsado,
 * su release nunca llega; el maestro debe sintetizarlo). */
void tacmag_lua_host_remove(tacmag_lua_host_t *host, uint32_t id);
/* Módulos de capacidad: inyecta HELLO extendido / POWER /
 * HEARTBEAT reales (reenviados, sin ocupar celda). Quitar el
 * módulo = dejar de anunciar y esperar la expiración (6 s). */
bool tacmag_lua_host_inject_module(tacmag_lua_host_t *host, uint32_t id,
                                   uint8_t role, uint8_t battery_pct);
bool tacmag_lua_host_inject_motion(tacmag_lua_host_t *host, uint32_t id,
                                   uint8_t level);
bool tacmag_lua_host_inject_power(tacmag_lua_host_t *host, uint32_t id,
                                  uint16_t rail_mv, uint8_t battery_pct);
bool tacmag_lua_host_inject_heartbeat(tacmag_lua_host_t *host,
                                      uint32_t id);
void tacmag_lua_host_set_usb_powered(tacmag_lua_host_t *host, bool powered);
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
