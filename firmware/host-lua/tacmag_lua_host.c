#include "tacmag_lua_host.h"

#include <stdio.h>
#include <string.h>

#include "lauxlib.h"

static void host_tx(void *ctx, tacmag_side_t side,
                    const uint8_t *bytes, size_t len)
{
    tacmag_lua_host_t *host = (tacmag_lua_host_t *)ctx;
    tacmag_sim_master_tx(&host->sim, host->master_id, side, bytes, len);
}

static uint32_t host_now(void *ctx)
{
    return ((tacmag_lua_host_t *)ctx)->sim.now_ms;
}

static void host_local_light(void *ctx, uint8_t type,
                             const uint8_t *payload, uint8_t payload_len)
{
    tacmag_lua_host_t *host = (tacmag_lua_host_t *)ctx;
    host->local_type = type;
    host->local_orders++;
    host->local_r = host->local_g = host->local_b = 0;
    host->local_pattern = TACMAG_PATTERN_NONE;
    if (type == TACMAG_MSG_LIGHT && payload_len >= 3) {
        host->local_r = payload[0];
        host->local_g = payload[1];
        host->local_b = payload[2];
    } else if ((type == TACMAG_MSG_BLINK || type == TACMAG_MSG_BREATHE) &&
               payload_len >= 3) {
        host->local_r = payload[0];
        host->local_g = payload[1];
        host->local_b = payload[2];
    } else if (type == TACMAG_MSG_PATTERN && payload_len >= 1) {
        host->local_pattern = payload[0];
        /* Color aproximado del patrón, para poder observarlo. */
        if (payload[0] == TACMAG_PATTERN_WARM) {
            host->local_r = 255; host->local_g = 180; host->local_b = 90;
        } else if (payload[0] == TACMAG_PATTERN_SOS) {
            host->local_r = 255;
        } else if (payload[0] == TACMAG_PATTERN_TRAFFIC) {
            host->local_g = 255;
        }
    }
}

static void host_log(void *ctx, const char *message)
{
    tacmag_lua_host_t *host = (tacmag_lua_host_t *)ctx;
    snprintf(host->last_log, sizeof(host->last_log), "%s",
             message ? message : "");
    host->log_count++;
}

static void ext_rx(void *ctx, tacmag_side_t side, uint8_t byte)
{
    tacmag_lua_host_t *host = (tacmag_lua_host_t *)ctx;
    tacmag_master_rx_byte(&host->master, side, byte);
}

static void ext_tick(void *ctx)
{
    tacmag_lua_host_t *host = (tacmag_lua_host_t *)ctx;
    tacmag_master_tick(&host->master);
    if (host->app)
        tacmag_lua_app_tick(host->app, host->sim.now_ms);
}

void tacmag_lua_host_init(tacmag_lua_host_t *host)
{
    memset(host, 0, sizeof(*host));
    tacmag_sim_init(&host->sim);
}

bool tacmag_lua_host_add_master(tacmag_lua_host_t *host,
                                int x, int y, uint32_t id)
{
    tacmag_master_hal_t hal;
    if (host->master_placed)
        return false;
    if (tacmag_sim_add_master(&host->sim, x, y, id) < 0)
        return false;
    host->master_id = id;
    host->master_placed = true;
    memset(&hal, 0, sizeof(hal));
    hal.ctx = host;
    hal.tx = host_tx;
    hal.now_ms = host_now;
    hal.local_light = host_local_light;
    hal.log = host_log;
    tacmag_master_init(&host->master, &hal, id);
    tacmag_master_set_usb_powered(&host->master, true);
    tacmag_sim_set_external_master(&host->sim, id, host, ext_rx, ext_tick);
    return true;
}

bool tacmag_lua_host_add_slave(tacmag_lua_host_t *host,
                               int x, int y, uint32_t id)
{
    return tacmag_sim_add_slave(&host->sim, x, y, id) >= 0;
}

static bool run_loaded(tacmag_lua_host_t *host, int load_status)
{
    if (load_status != LUA_OK ||
        lua_pcall(host->app->lua, 0, 0, 0) != LUA_OK) {
        host_log(host, lua_tostring(host->app->lua, -1));
        lua_pop(host->app->lua, 1);
        return false;
    }
    return true;
}

static bool ensure_app(tacmag_lua_host_t *host)
{
    if (!host->master_placed) {
        host_log(host, "host-lua: falta colocar el maestro");
        return false;
    }
    if (host->app) {
        tacmag_lua_app_destroy(host->app);
        host->app = NULL;
        /* El binding había envuelto el HAL; restaurar el del arnés. */
        host->master.hal.ctx = host;
        host->master.hal.tx = host_tx;
        host->master.hal.now_ms = host_now;
        host->master.hal.local_light = host_local_light;
        host->master.hal.log = host_log;
        host->master.hal.on_touch = NULL;
        host->master.hal.on_shape = NULL;
        host->master.hal.on_capability = NULL;
    }
    host->app = tacmag_lua_app_create(&host->master);
    if (!host->app) {
        host_log(host, "host-lua: sin memoria para Lua");
        return false;
    }
    return true;
}

bool tacmag_lua_host_load_file(tacmag_lua_host_t *host, const char *path)
{
    if (!ensure_app(host))
        return false;
    return run_loaded(host, luaL_loadfile(host->app->lua, path));
}

bool tacmag_lua_host_load_string(tacmag_lua_host_t *host,
                                 const char *name, const char *code)
{
    if (!ensure_app(host))
        return false;
    return run_loaded(host, luaL_loadbuffer(host->app->lua, code,
                                            strlen(code), name));
}

void tacmag_lua_host_step(tacmag_lua_host_t *host, uint32_t ms)
{
    tacmag_sim_step(&host->sim, ms);
}

void tacmag_lua_host_touch(tacmag_lua_host_t *host, uint32_t id)
{
    if (id == host->master_id)
        tacmag_master_local_touch(&host->master, true, 0);
    else
        tacmag_sim_touch(&host->sim, id, true);
}

void tacmag_lua_host_led(tacmag_lua_host_t *host, uint32_t id,
                         uint8_t *r, uint8_t *g, uint8_t *b)
{
    if (id == host->master_id) {
        *r = host->local_r;
        *g = host->local_g;
        *b = host->local_b;
    } else {
        tacmag_sim_led(&host->sim, id, r, g, b);
    }
}

void tacmag_lua_host_shape(tacmag_lua_host_t *host, tacmag_shape_t *out)
{
    tacmag_master_shape(&host->master, out);
}

void tacmag_lua_host_destroy(tacmag_lua_host_t *host)
{
    if (host->app) {
        tacmag_lua_app_destroy(host->app);
        host->app = NULL;
    }
}
