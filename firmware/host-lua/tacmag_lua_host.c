#include "tacmag_lua_host.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    host->local_brightness = 0;
    host->local_pattern = TACMAG_PATTERN_NONE;
    if (type == TACMAG_MSG_LIGHT && payload_len >= 3) {
        host->local_r = payload[0];
        host->local_g = payload[1];
        host->local_b = payload[2];
        if (payload_len >= 4) host->local_brightness = payload[3];
    } else if ((type == TACMAG_MSG_BLINK || type == TACMAG_MSG_BREATHE) &&
               payload_len >= 3) {
        host->local_r = payload[0];
        host->local_g = payload[1];
        host->local_b = payload[2];
        if (payload_len >= 4) host->local_brightness = payload[3];
    } else if (type == TACMAG_MSG_PATTERN && payload_len >= 1) {
        host->local_pattern = payload[0];
        if (payload_len >= 2) host->local_brightness = payload[1];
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
    size_t used;
    snprintf(host->last_log, sizeof(host->last_log), "%s",
             message ? message : "");
    host->log_count++;
    used = strlen(host->log_history);
    if (used + 2 < sizeof(host->log_history))
        snprintf(host->log_history + used,
                 sizeof(host->log_history) - used, "%s\n",
                 host->last_log);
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
    host->next_capabilities = TACMAG_APP_CAP_ALL;
    host->inject_seq = 1;
    tacmag_sim_init(&host->sim);
}

void tacmag_lua_host_set_limits(tacmag_lua_host_t *host,
                                const tacmag_lua_limits_t *limits)
{
    if (limits) {
        host->next_limits = *limits;
        host->use_next_limits = true;
    } else {
        host->use_next_limits = false;
    }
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

static bool ensure_app(tacmag_lua_host_t *host)
{
    if (!host->master_placed) {
        host_log(host, "host-lua: falta colocar el maestro");
        return false;
    }
    if (host->app) {
        /* El binding restaura el HAL original al destruirse. */
        tacmag_lua_app_destroy(host->app);
        host->app = NULL;
    }
    host->app = tacmag_lua_app_create_with_limits(
        &host->master,
        host->use_next_limits ? &host->next_limits : NULL);
    if (!host->app) {
        host_log(host, "host-lua: sin memoria para Lua");
        return false;
    }
    tacmag_lua_app_set_capabilities(host->app, host->next_capabilities);
    return true;
}

bool tacmag_lua_host_load_string(tacmag_lua_host_t *host,
                                 const char *name, const char *code)
{
    char err[256];
    host->next_capabilities = TACMAG_APP_CAP_ALL;
    if (!ensure_app(host))
        return false;
    if (!tacmag_lua_app_load(host->app, name, code, strlen(code),
                             err, sizeof(err))) {
        host_log(host, err);
        return false;
    }
    return true;
}

bool tacmag_lua_host_load_file(tacmag_lua_host_t *host, const char *path)
{
    FILE *f = fopen(path, "rb");
    char *code;
    long size;
    bool ok;
    if (!f) {
        host_log(host, "host-lua: no se puede abrir el script");
        return false;
    }
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size < 0 || size > (long)TACMAG_LUA_MAX_SCRIPT_BYTES) {
        fclose(f);
        host_log(host, "host-lua: script demasiado grande");
        return false;
    }
    code = (char *)malloc((size_t)size + 1);
    if (!code || fread(code, 1, (size_t)size, f) != (size_t)size) {
        free(code);
        fclose(f);
        host_log(host, "host-lua: error leyendo el script");
        return false;
    }
    fclose(f);
    code[size] = '\0';
    ok = tacmag_lua_host_load_string(host, path, code);
    free(code);
    return ok;
}

bool tacmag_lua_host_load_package(tacmag_lua_host_t *host,
                                  const uint8_t *package, size_t len,
                                  char *errbuf, size_t errbuf_len)
{
    tacmag_app_manifest_t manifest;
    const uint8_t *payload;
    size_t payload_len;
    tacmag_pkg_status_t status = tacmag_app_package_parse(
        package, len, &manifest, &payload, &payload_len);
    if (status != TACMAG_PKG_OK) {
        if (errbuf && errbuf_len)
            snprintf(errbuf, errbuf_len, "paquete rechazado: %s",
                     tacmag_pkg_status_name(status));
        return false;
    }
    host->next_capabilities = manifest.capabilities;
    if (!ensure_app(host)) {
        if (errbuf && errbuf_len)
            snprintf(errbuf, errbuf_len, "sin memoria para Lua");
        return false;
    }
    return tacmag_lua_app_load(host->app, manifest.id,
                               (const char *)payload, payload_len,
                               errbuf, errbuf_len);
}

/* Foto de la app activa (id + paquete) para poder volver. */
static bool snapshot_active(tacmag_app_store_t *store, char *id_out,
                            uint8_t **pkg_out, size_t *len_out)
{
    *pkg_out = NULL;
    *len_out = 0;
    if (!tacmag_app_store_active_id(store, id_out, 32))
        return false;
    *pkg_out = (uint8_t *)malloc(TACMAG_APP_MAX_PACKAGE);
    if (!*pkg_out ||
        !tacmag_app_store_read(store, id_out, *pkg_out,
                               TACMAG_APP_MAX_PACKAGE, len_out)) {
        free(*pkg_out);
        *pkg_out = NULL;
        return false;
    }
    return true;
}

static void rollback_active(tacmag_lua_host_t *host,
                            tacmag_app_store_t *store,
                            const char *prev_id, const uint8_t *prev_pkg,
                            size_t prev_len, bool has_prev,
                            const char *failed_id)
{
    if (has_prev) {
        tacmag_app_store_install(store, prev_pkg, prev_len, true, NULL);
        tacmag_app_store_set_active(store, prev_id);
        tacmag_lua_host_load_package(host, prev_pkg, prev_len, NULL, 0);
        if (failed_id && strcmp(failed_id, prev_id) != 0)
            tacmag_app_store_remove(store, failed_id);
    } else {
        if (failed_id)
            tacmag_app_store_remove(store, failed_id);
        tacmag_app_store_set_active(store, NULL);
        if (host->app) {
            tacmag_lua_app_destroy(host->app);
            host->app = NULL;
        }
    }
}

bool tacmag_lua_host_install_and_activate(tacmag_lua_host_t *host,
                                          tacmag_app_store_t *store,
                                          const uint8_t *package,
                                          size_t len, bool force,
                                          char *errbuf, size_t errbuf_len)
{
    tacmag_app_manifest_t manifest;
    tacmag_pkg_status_t pkg_status;
    char prev_id[32] = "";
    uint8_t *prev_pkg = NULL;
    size_t prev_len = 0;
    bool has_prev;
    char load_err[256] = "";
    if (tacmag_app_package_parse(package, len, &manifest, NULL, NULL) !=
        TACMAG_PKG_OK) {
        if (errbuf && errbuf_len)
            snprintf(errbuf, errbuf_len, "paquete rechazado");
        return false;
    }
    has_prev = snapshot_active(store, prev_id, &prev_pkg, &prev_len);
    if (tacmag_app_store_install(store, package, len, force,
                                 &pkg_status) != TACMAG_STORE_OK) {
        if (errbuf && errbuf_len)
            snprintf(errbuf, errbuf_len, "instalación rechazada: %s",
                     tacmag_pkg_status_name(pkg_status));
        free(prev_pkg);
        return false;
    }
    if (tacmag_lua_host_load_package(host, package, len,
                                     load_err, sizeof(load_err)) &&
        tacmag_app_store_set_active(store, manifest.id) ==
            TACMAG_STORE_OK) {
        free(prev_pkg);
        return true;
    }
    if (errbuf && errbuf_len)
        snprintf(errbuf, errbuf_len, "%s", load_err);
    rollback_active(host, store, prev_id, prev_pkg, prev_len, has_prev,
                    manifest.id);
    free(prev_pkg);
    return false;
}

bool tacmag_lua_host_activate_installed(tacmag_lua_host_t *host,
                                        tacmag_app_store_t *store,
                                        const char *id,
                                        char *errbuf, size_t errbuf_len)
{
    char prev_id[32] = "";
    uint8_t *prev_pkg = NULL, *new_pkg = NULL;
    size_t prev_len = 0, new_len = 0;
    bool has_prev, ok = false;
    char load_err[256] = "";
    has_prev = snapshot_active(store, prev_id, &prev_pkg, &prev_len);
    new_pkg = (uint8_t *)malloc(TACMAG_APP_MAX_PACKAGE);
    if (!new_pkg ||
        !tacmag_app_store_read(store, id, new_pkg,
                               TACMAG_APP_MAX_PACKAGE, &new_len)) {
        if (errbuf && errbuf_len)
            snprintf(errbuf, errbuf_len, "app no instalada: %s", id);
        goto done;
    }
    if (tacmag_lua_host_load_package(host, new_pkg, new_len,
                                     load_err, sizeof(load_err)) &&
        tacmag_app_store_set_active(store, id) == TACMAG_STORE_OK) {
        ok = true;
        goto done;
    }
    if (errbuf && errbuf_len)
        snprintf(errbuf, errbuf_len, "%s", load_err);
    rollback_active(host, store, prev_id, prev_pkg, prev_len, has_prev,
                    NULL);
done:
    free(prev_pkg);
    free(new_pkg);
    return ok;
}

bool tacmag_lua_host_boot_from_store(tacmag_lua_host_t *host,
                                     tacmag_app_store_t *store,
                                     char *errbuf, size_t errbuf_len)
{
    char id[32];
    uint8_t *pkg;
    size_t len = 0;
    bool ok;
    if (!tacmag_app_store_active_id(store, id, sizeof(id))) {
        if (errbuf && errbuf_len)
            snprintf(errbuf, errbuf_len, "sin app activa en el almacén");
        return false;
    }
    pkg = (uint8_t *)malloc(TACMAG_APP_MAX_PACKAGE);
    if (!pkg || !tacmag_app_store_read(store, id, pkg,
                                       TACMAG_APP_MAX_PACKAGE, &len)) {
        free(pkg);
        if (errbuf && errbuf_len)
            snprintf(errbuf, errbuf_len, "app activa ilegible: %s", id);
        return false;
    }
    ok = tacmag_lua_host_load_package(host, pkg, len, errbuf, errbuf_len);
    free(pkg);
    return ok;
}

/* Inyección de tramas de módulo (HELLO extendido/POWER/HEARTBEAT)
 * como si llegaran reenviadas desde otro punto de la malla. */
static bool inject_frame(tacmag_lua_host_t *host, uint8_t type,
                         uint32_t src, const uint8_t *payload,
                         uint8_t payload_len)
{
    tacmag_frame_t frame;
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t len = 0, i;
    memset(&frame, 0, sizeof(frame));
    frame.flags = TACMAG_FLAG_FORWARDED;
    frame.type = type;
    frame.src = src;
    frame.dst = host->master_id;
    frame.seq = host->inject_seq++;
    frame.ttl = TACMAG_TTL_DEFAULT;
    frame.payload_len = payload_len;
    if (payload_len)
        memcpy(frame.payload, payload, payload_len);
    if (tacmag_encode(&frame, wire, sizeof(wire), &len) != TACMAG_OK)
        return false;
    for (i = 0; i < len; i++)
        tacmag_master_rx_byte(&host->master, TACMAG_SIDE_EAST, wire[i]);
    return true;
}

bool tacmag_lua_host_inject_module(tacmag_lua_host_t *host, uint32_t id,
                                   uint8_t role, uint8_t battery_pct)
{
    uint8_t payload[7];
    uint16_t caps = 0;
    if (role == TACMAG_NODE_ROLE_BATTERY) caps = TACMAG_CAP_POWER_SOURCE;
    else if (role == TACMAG_NODE_ROLE_SOUND) caps = TACMAG_CAP_SOUND;
    else if (role == TACMAG_NODE_ROLE_RADIO) caps = TACMAG_CAP_RADIO;
    else if (role == TACMAG_NODE_ROLE_PRESENCE) caps = TACMAG_CAP_PRESENCE;
    payload[0] = role;
    payload[1] = 1; /* fw mayor */
    payload[2] = 0; /* fw menor */
    payload[3] = 0; /* máscara de vecinos */
    payload[4] = (uint8_t)caps;
    payload[5] = (uint8_t)(caps >> 8);
    payload[6] = battery_pct;
    return inject_frame(host, TACMAG_MSG_HELLO, id, payload, 7);
}

bool tacmag_lua_host_inject_motion(tacmag_lua_host_t *host, uint32_t id,
                                   uint8_t level)
{
    tacmag_master_presence_motion(&host->master, level, id);
    return true;
}

bool tacmag_lua_host_inject_power(tacmag_lua_host_t *host, uint32_t id,
                                  uint16_t rail_mv, uint8_t battery_pct)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_power(payload, rail_mv, battery_pct);
    return inject_frame(host, TACMAG_MSG_POWER, id, payload,
                        (uint8_t)len);
}

bool tacmag_lua_host_inject_heartbeat(tacmag_lua_host_t *host, uint32_t id)
{
    uint8_t payload[8];
    size_t len = tacmag_payload_heartbeat(payload, 0, 0);
    return inject_frame(host, TACMAG_MSG_HEARTBEAT, id, payload,
                        (uint8_t)len);
}

void tacmag_lua_host_set_usb_powered(tacmag_lua_host_t *host, bool powered)
{
    tacmag_master_set_usb_powered(&host->master, powered);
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

void tacmag_lua_host_release(tacmag_lua_host_t *host, uint32_t id)
{
    if (id == host->master_id)
        tacmag_master_local_touch(&host->master, false, 0);
    else
        tacmag_sim_touch(&host->sim, id, false);
}

void tacmag_lua_host_remove(tacmag_lua_host_t *host, uint32_t id)
{
    tacmag_sim_remove(&host->sim, id);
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
