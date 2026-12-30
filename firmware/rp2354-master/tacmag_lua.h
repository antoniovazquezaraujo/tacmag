/*
 * TacMag — binding Lua del maestro (API `tacmag`).
 *
 * Solo se compila con -DTACMAG_WITH_LUA y los headers de Lua 5.4
 * en el include path (en el RP2354 vendrán del SDK/firmware; en
 * escritorio, de una instalación de Lua). Sin ese define este
 * header no declara nada y tacmag_lua.c queda vacío: así el resto
 * del firmware maestro se puede probar sin intérprete.
 *
 * Sandbox previsto (a implementar en el arranque del maestro):
 * sin os/io/debug/package, límite de memoria e instrucciones por
 * evento, y solo la tabla global `tacmag` de este binding.
 */
#ifndef TACMAG_LUA_H
#define TACMAG_LUA_H

#ifdef TACMAG_WITH_LUA

#include "lua.h"
#include "tacmag_master.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    tacmag_master_t *master;
    tacmag_master_hal_t hal; /* HAL original, con su propio ctx */
    lua_State *lua;
    int touch_ref;       /* LUA_NOREF si la app no registró handler */
    int shape_ref;
    int capability_ref;
    /* Temporizadores every/after: lista simple revisada en tick. */
    struct {
        int ref;
        uint32_t period_ms;   /* 0 = una sola vez */
        uint32_t next_ms;
        bool used;
    } timers[16];
} tacmag_lua_app_t;

/* Crea el estado Lua, registra la tabla global `tacmag` y deja los
 * callbacks del maestro apuntando a esta app. Devuelve NULL si no
 * hay memoria. El llamante carga el script con luaL_loadbuffer y
 * lo ejecuta protegido; los handlers se registran al ejecutarlo. */
tacmag_lua_app_t *tacmag_lua_app_create(tacmag_master_t *master);
void tacmag_lua_app_destroy(tacmag_lua_app_t *app);
/* Dispara temporizadores vencidos; llamar desde el bucle principal
 * tras tacmag_master_tick. Los toques/forma llegan por callback. */
void tacmag_lua_app_tick(tacmag_lua_app_t *app, uint32_t now_ms);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_WITH_LUA */
#endif /* TACMAG_LUA_H */
