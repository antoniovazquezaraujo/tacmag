/*
 * Binding Lua 5.4 de la API `tacmag` sobre tacmag_master.
 * Ver tacmag_lua.h y lua-api.md. Sin TACMAG_WITH_LUA no compila
 * nada (ni siquiera se incluye lua.h).
 *
 * Convenciones Lua que respeta este binding, tomadas de los
 * ejemplos de simulator/lua/ y del runtime JS equivalente:
 *  - pixel = tabla {id=, x=, y=, type="esclavo"|"maestro"|...}
 *    con coordenadas relativas a la esquina de la forma;
 *  - color = "#rrggbb"; brillo 0..1 (defecto 1);
 *  - region_index devuelve índice base 0 o nil;
 *  - pattern acepta "off", "warm", "breathe", "sos", "traffic":
 *    breathe se traduce a orden BREATHE, el resto a PATTERN/OFF.
 */
#ifdef TACMAG_WITH_LUA

#include "tacmag_lua.h"

#include <stdlib.h>
#include <string.h>

#include "lauxlib.h"
#include "lualib.h"

static tacmag_lua_app_t *app_of(lua_State *lua)
{
    tacmag_lua_app_t *app;
    lua_getfield(lua, LUA_REGISTRYINDEX, "tacmag_app");
    app = (tacmag_lua_app_t *)lua_touserdata(lua, -1);
    lua_pop(lua, 1);
    return app;
}

static const char *role_name(uint8_t role)
{
    switch (role) {
    case TACMAG_NODE_ROLE_MASTER: return "maestro";
    case TACMAG_NODE_ROLE_USB: return "usb";
    case TACMAG_NODE_ROLE_BATTERY: return "bateria";
    case TACMAG_NODE_ROLE_SOUND: return "sonido";
    case TACMAG_NODE_ROLE_RADIO: return "radio";
    default: return "esclavo";
    }
}

static void push_pixel(lua_State *lua, tacmag_master_t *master,
                       const tacmag_master_node_t *node)
{
    tacmag_shape_t shape;
    tacmag_master_shape(master, &shape);
    lua_newtable(lua);
    lua_pushinteger(lua, (lua_Integer)node->id);
    lua_setfield(lua, -2, "id");
    lua_pushinteger(lua, node->has_coord ? node->x - shape.min_x : -1);
    lua_setfield(lua, -2, "x");
    lua_pushinteger(lua, node->has_coord ? node->y - shape.min_y : -1);
    lua_setfield(lua, -2, "y");
    lua_pushstring(lua, role_name(node->role));
    lua_setfield(lua, -2, "type");
}

static uint32_t pixel_id_arg(lua_State *lua, int index)
{
    uint32_t id = 0;
    if (lua_istable(lua, index)) {
        lua_getfield(lua, index, "id");
        id = (uint32_t)lua_tointeger(lua, -1);
        lua_pop(lua, 1);
    } else {
        id = (uint32_t)lua_tointeger(lua, index);
    }
    return id;
}

static bool parse_color(const char *text, uint8_t *r, uint8_t *g, uint8_t *b)
{
    unsigned value;
    char *end = NULL;
    if (!text || text[0] != '#' || strlen(text) != 7)
        return false;
    value = (unsigned)strtoul(text + 1, &end, 16);
    if (!end || *end != '\0')
        return false;
    *r = (uint8_t)(value >> 16);
    *g = (uint8_t)(value >> 8);
    *b = (uint8_t)value;
    return true;
}

static uint8_t brightness_arg(lua_State *lua, int index)
{
    double value = luaL_optnumber(lua, index, 1.0);
    if (value < 0.0) value = 0.0;
    if (value > 1.0) value = 1.0;
    return (uint8_t)(value * 255.0 + 0.5);
}

static int l_on_touch(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    luaL_checktype(lua, 1, LUA_TFUNCTION);
    if (app->touch_ref != LUA_NOREF)
        luaL_unref(lua, LUA_REGISTRYINDEX, app->touch_ref);
    lua_pushvalue(lua, 1);
    app->touch_ref = luaL_ref(lua, LUA_REGISTRYINDEX);
    return 0;
}

static int l_on_shape(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    luaL_checktype(lua, 1, LUA_TFUNCTION);
    if (app->shape_ref != LUA_NOREF)
        luaL_unref(lua, LUA_REGISTRYINDEX, app->shape_ref);
    lua_pushvalue(lua, 1);
    app->shape_ref = luaL_ref(lua, LUA_REGISTRYINDEX);
    return 0;
}

static int l_on_capability(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    luaL_checktype(lua, 1, LUA_TFUNCTION);
    if (app->capability_ref != LUA_NOREF)
        luaL_unref(lua, LUA_REGISTRYINDEX, app->capability_ref);
    lua_pushvalue(lua, 1);
    app->capability_ref = luaL_ref(lua, LUA_REGISTRYINDEX);
    return 0;
}

static int add_timer(lua_State *lua, bool repeat)
{
    tacmag_lua_app_t *app = app_of(lua);
    uint32_t ms = (uint32_t)luaL_checkinteger(lua, 1);
    unsigned i;
    luaL_checktype(lua, 2, LUA_TFUNCTION);
    for (i = 0; i < sizeof(app->timers) / sizeof(app->timers[0]); i++) {
        if (!app->timers[i].used) {
            lua_pushvalue(lua, 2);
            app->timers[i].ref = luaL_ref(lua, LUA_REGISTRYINDEX);
            app->timers[i].period_ms = repeat ? ms : 0;
            app->timers[i].next_ms =
                app->master->hal.now_ms(app->master->hal.ctx) + ms;
            app->timers[i].used = true;
            return 0;
        }
    }
    return luaL_error(lua, "tacmag: demasiados temporizadores");
}

static int l_every(lua_State *lua) { return add_timer(lua, true); }
static int l_after(lua_State *lua) { return add_timer(lua, false); }

static int l_shape(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    tacmag_shape_t shape;
    tacmag_master_shape(app->master, &shape);
    lua_newtable(lua);
    lua_pushinteger(lua, shape.width);
    lua_setfield(lua, -2, "width");
    lua_pushinteger(lua, shape.height);
    lua_setfield(lua, -2, "height");
    lua_pushinteger(lua, shape.count);
    lua_setfield(lua, -2, "count");
    lua_pushboolean(lua, shape.is_rectangle);
    lua_setfield(lua, -2, "is_rectangle");
    return 1;
}

static int l_pixels(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    unsigned i;
    int index = 1;
    lua_newtable(lua);
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        const tacmag_master_node_t *node = &app->master->nodes[i];
        if (!node->used || !node->has_coord)
            continue;
        push_pixel(lua, app->master, node);
        lua_rawseti(lua, -2, index++);
    }
    return 1;
}

static int l_pixel_at(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    int x = (int)luaL_checkinteger(lua, 1);
    int y = (int)luaL_checkinteger(lua, 2);
    tacmag_shape_t shape;
    unsigned i;
    tacmag_master_shape(app->master, &shape);
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        const tacmag_master_node_t *node = &app->master->nodes[i];
        if (node->used && node->has_coord &&
            node->x - shape.min_x == x && node->y - shape.min_y == y) {
            push_pixel(lua, app->master, node);
            return 1;
        }
    }
    lua_pushnil(lua);
    return 1;
}

static int l_region_index(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    uint32_t id = pixel_id_arg(lua, 1);
    const tacmag_master_node_t *node = tacmag_master_find(app->master, id);
    int index = tacmag_master_region_index(
        app->master, node,
        (int)luaL_checkinteger(lua, 2), (int)luaL_checkinteger(lua, 3),
        (int)luaL_checkinteger(lua, 4), (int)luaL_checkinteger(lua, 5));
    if (index < 0)
        lua_pushnil(lua);
    else
        lua_pushinteger(lua, index);
    return 1;
}

static int l_light(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    uint8_t r, g, b;
    if (!parse_color(luaL_checkstring(lua, 2), &r, &g, &b))
        return luaL_error(lua, "tacmag.light: color #rrggbb esperado");
    lua_pushboolean(lua, tacmag_master_light(
                             app->master, pixel_id_arg(lua, 1), r, g, b,
                             brightness_arg(lua, 3)));
    return 1;
}

static int l_blink(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    uint8_t r, g, b;
    if (!parse_color(luaL_checkstring(lua, 2), &r, &g, &b))
        return luaL_error(lua, "tacmag.blink: color #rrggbb esperado");
    lua_pushboolean(lua, tacmag_master_blink(
                             app->master, pixel_id_arg(lua, 1), r, g, b, 255u,
                             (uint16_t)luaL_checkinteger(lua, 3),
                             (uint16_t)luaL_optinteger(lua, 4, 0), false));
    return 1;
}

static int l_breathe(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    uint8_t r, g, b;
    if (!parse_color(luaL_checkstring(lua, 2), &r, &g, &b))
        return luaL_error(lua, "tacmag.breathe: color #rrggbb esperado");
    lua_pushboolean(lua, tacmag_master_blink(
                             app->master, pixel_id_arg(lua, 1), r, g, b, 255u,
                             (uint16_t)luaL_checkinteger(lua, 3), 0, true));
    return 1;
}

static int l_pattern(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    const char *name = luaL_checkstring(lua, 2);
    uint32_t id = pixel_id_arg(lua, 1);
    bool ok;
    if (strcmp(name, "off") == 0)
        ok = tacmag_master_off(app->master, id);
    else if (strcmp(name, "warm") == 0)
        ok = tacmag_master_pattern(app->master, id, TACMAG_PATTERN_WARM, 255u);
    else if (strcmp(name, "sos") == 0)
        ok = tacmag_master_pattern(app->master, id, TACMAG_PATTERN_SOS, 255u);
    else if (strcmp(name, "traffic") == 0)
        ok = tacmag_master_pattern(app->master, id, TACMAG_PATTERN_TRAFFIC, 255u);
    else if (strcmp(name, "breathe") == 0)
        ok = tacmag_master_blink(app->master, id, 0x22, 0xd3, 0xee, 255u,
                                 2400u, 0, true);
    else
        return luaL_error(lua, "tacmag.pattern: patrón desconocido");
    lua_pushboolean(lua, ok);
    return 1;
}

static int l_off(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    lua_pushboolean(lua,
                    tacmag_master_off(app->master, pixel_id_arg(lua, 1)));
    return 1;
}

static int l_all(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    uint8_t r, g, b;
    unsigned i;
    if (!parse_color(luaL_checkstring(lua, 1), &r, &g, &b))
        return luaL_error(lua, "tacmag.all: color #rrggbb esperado");
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        const tacmag_master_node_t *node = &app->master->nodes[i];
        if (node->used && node->has_coord)
            tacmag_master_light(app->master, node->id, r, g, b,
                                brightness_arg(lua, 2));
    }
    return 0;
}

static int l_clear(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    tacmag_master_all_off(app->master);
    return 0;
}


/* Fuente 3x5 (la misma de simulator/model.js FONT_3X5): el maestro
 * calcula el texto y ordena luces píxel a píxel, como el runtime JS. */
static const char *glyph_rows(char c)
{
    static const char *const glyphs[][2] = {
        {"A","010101111101101"},{"B","110101110101110"},
        {"C","011100100100011"},{"D","110101101101110"},
        {"E","111100110100111"},{"F","111100110100100"},
        {"G","011100101101011"},{"H","101101111101101"},
        {"I","111010010010111"},{"J","001001001101010"},
        {"K","101110100110101"},{"L","100100100100111"},
        {"M","101111111101101"},{"N","101111111111101"},
        {"O","010101101101010"},{"P","110101110100100"},
        {"Q","010101101110011"},{"R","110101110101101"},
        {"S","011100010001110"},{"T","111010010010010"},
        {"U","101101101101111"},{"V","101101101101010"},
        {"W","101101111111101"},{"X","101101010101101"},
        {"Y","101101010010010"},{"Z","111001010100111"},
        {"0","111101101101111"},{"1","010110010010111"},
        {"2","110001010100111"},{"3","110001010001110"},
        {"4","101101111001001"},{"5","111100110001110"},
        {"6","011100110101010"},{"7","111001010010010"},
        {"8","010101010101010"},{"9","010101011001110"},
        {" ","000000000000000"},{"!","010010010000010"},
        {"?","110001010000010"},{".","000000000000010"},
        {"-","000000111000000"}
    };
    unsigned i;
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    for (i = 0; i < sizeof(glyphs) / sizeof(glyphs[0]); i++)
        if (glyphs[i][0][0] == c)
            return glyphs[i][1];
    return glyph_rows('?');
}

/* tacmag.text(texto, offset, color[, brillo]): texto desplazable
 * centrado verticalmente; cada carácter ocupa 4 columnas (3+1). */
static int l_text(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    const char *raw = luaL_optstring(lua, 1, "HOLA");
    int offset = (int)luaL_optinteger(lua, 2, 0);
    uint8_t r, g, b, brightness = brightness_arg(lua, 4);
    tacmag_shape_t shape;
    size_t len = strlen(raw);
    unsigned i;
    if (!parse_color(luaL_optstring(lua, 3, "#4ade80"), &r, &g, &b))
        return luaL_error(lua, "tacmag.text: color #rrggbb esperado");
    if (len == 0) { raw = "HOLA"; len = 4; }
    tacmag_master_shape(app->master, &shape);
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        const tacmag_master_node_t *node = &app->master->nodes[i];
        int local_x, local_y, row, column;
        bool on = false;
        if (!node->used || !node->has_coord)
            continue;
        local_x = node->x - shape.min_x;
        local_y = node->y - shape.min_y;
        row = local_y - (int)((shape.height >= 5)
                                ? ((int)shape.height - 5) / 2
                                : -((5 - (int)shape.height + 1) / 2));
        if (row >= 0 && row <= 4) {
            /* +3 columnas de espacio tras el texto, como en JS. */
            int total = (int)(len + 3);
            const char *glyph;
            column = local_x + offset;
            column %= total * 4;
            if (column < 0) column += total * 4;
            glyph = glyph_rows(column / 4 < (int)len
                                   ? raw[column / 4] : ' ');
            on = (column % 4) != 3 &&
                 glyph[row * 3 + (column % 4)] == '1';
        }
        if (on)
            tacmag_master_light(app->master, node->id, r, g, b, brightness);
        else
            tacmag_master_off(app->master, node->id);
    }
    return 0;
}

static int l_now_ms(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    lua_pushinteger(lua,
                    (lua_Integer)app->master->hal.now_ms(app->master->hal.ctx));
    return 1;
}

static int l_log(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    if (app->master->hal.log)
        app->master->hal.log(app->master->hal.ctx, luaL_checkstring(lua, 1));
    return 0;
}

/* tacmag.power / sound / radio: capacidades, no celdas. Sin módulo
 * devuelven false/nil y la aplicación sigue (docs/modulos.md). */
static int l_power_level(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    int level = tacmag_master_power_level(app->master);
    if (level < 0)
        lua_pushnil(lua);
    else
        lua_pushnumber(lua, level / 100.0);
    return 1;
}

static int l_power_charging(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    lua_pushboolean(lua, app->master->usb_powered);
    return 1;
}

static int l_sound_available(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    lua_pushboolean(lua, tacmag_master_has_capability(app->master,
                                                      TACMAG_CAP_SOUND));
    return 1;
}

static int l_radio_available(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    lua_pushboolean(lua, tacmag_master_has_capability(app->master,
                                                      TACMAG_CAP_RADIO));
    return 1;
}

static int l_unavailable(lua_State *lua)
{
    /* sound.note/tone/stop y radio.send: el mensaje al módulo aún
     * no está en el protocolo v0; devolver false, no fingir. */
    (void)lua;
    lua_pushboolean(lua, false);
    return 1;
}

static const luaL_Reg tacmag_funcs[] = {
    {"on_touch", l_on_touch},
    {"on_shape", l_on_shape},
    {"on_capability", l_on_capability},
    {"every", l_every},
    {"after", l_after},
    {"shape", l_shape},
    {"pixels", l_pixels},
    {"pixel_at", l_pixel_at},
    {"region_index", l_region_index},
    {"light", l_light},
    {"blink", l_blink},
    {"breathe", l_breathe},
    {"pattern", l_pattern},
    {"off", l_off},
    {"all", l_all},
    {"clear", l_clear},
    {"text", l_text},
    {"now_ms", l_now_ms},
    {"log", l_log},
    {NULL, NULL}
};

static void call_ref(tacmag_lua_app_t *app, int ref, int nargs)
{
    if (ref == LUA_NOREF) {
        lua_pop(app->lua, nargs);
        return;
    }
    lua_rawgeti(app->lua, LUA_REGISTRYINDEX, ref);
    lua_insert(app->lua, -nargs - 1);
    if (lua_pcall(app->lua, nargs, 0, 0) != LUA_OK) {
        if (app->master->hal.log)
            app->master->hal.log(app->master->hal.ctx,
                                 lua_tostring(app->lua, -1));
        lua_pop(app->lua, 1);
    }
}

static void cb_touch(void *ctx, const tacmag_master_node_t *pixel,
                     bool pressed, uint16_t held_ms)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)ctx;
    (void)held_ms;
    if (!pressed)
        return; /* la API v0 avisa al pulsar; soltar, a decidir */
    push_pixel(app->lua, app->master, pixel);
    call_ref(app, app->touch_ref, 1);
}

static void cb_shape(void *ctx, const tacmag_shape_t *shape)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)ctx;
    lua_newtable(app->lua);
    lua_pushinteger(app->lua, shape->width);
    lua_setfield(app->lua, -2, "width");
    lua_pushinteger(app->lua, shape->height);
    lua_setfield(app->lua, -2, "height");
    lua_pushinteger(app->lua, shape->count);
    lua_setfield(app->lua, -2, "count");
    lua_pushboolean(app->lua, shape->is_rectangle);
    lua_setfield(app->lua, -2, "is_rectangle");
    call_ref(app, app->shape_ref, 1);
}

static void cb_capability(void *ctx, const char *capability, bool present,
                          uint32_t node_id)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)ctx;
    (void)node_id;
    lua_pushstring(app->lua, capability);
    lua_pushboolean(app->lua, present);
    call_ref(app, app->capability_ref, 2);
}

static void wrap_tx(void *ctx, tacmag_side_t side,
                    const uint8_t *bytes, size_t len)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)ctx;
    app->hal.tx(app->hal.ctx, side, bytes, len);
}

static uint32_t wrap_now(void *ctx)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)ctx;
    return app->hal.now_ms(app->hal.ctx);
}

static void wrap_local_light(void *ctx, uint8_t type,
                             const uint8_t *payload, uint8_t payload_len)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)ctx;
    if (app->hal.local_light)
        app->hal.local_light(app->hal.ctx, type, payload, payload_len);
}

static void wrap_log(void *ctx, const char *message)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)ctx;
    if (app->hal.log)
        app->hal.log(app->hal.ctx, message);
}

tacmag_lua_app_t *tacmag_lua_app_create(tacmag_master_t *master)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)calloc(1, sizeof(*app));
    if (!app)
        return NULL;
    app->master = master;
    app->touch_ref = LUA_NOREF;
    app->shape_ref = LUA_NOREF;
    app->capability_ref = LUA_NOREF;
    app->lua = luaL_newstate();
    if (!app->lua) {
        free(app);
        return NULL;
    }
    /* Sandbox: solo base, tabla, string y math. Sin os/io/debug/
     * package/coroutine hasta que el manifiesto dé permisos. */
    luaL_requiref(app->lua, LUA_GNAME, luaopen_base, 1);
    lua_pop(app->lua, 1);
    luaL_requiref(app->lua, LUA_TABLIBNAME, luaopen_table, 1);
    lua_pop(app->lua, 1);
    luaL_requiref(app->lua, LUA_STRLIBNAME, luaopen_string, 1);
    lua_pop(app->lua, 1);
    luaL_requiref(app->lua, LUA_MATHLIBNAME, luaopen_math, 1);
    lua_pop(app->lua, 1);

    lua_pushlightuserdata(app->lua, app);
    lua_setfield(app->lua, LUA_REGISTRYINDEX, "tacmag_app");

    luaL_newlib(app->lua, tacmag_funcs);
    /* Subtablas de capacidades. */
    lua_newtable(app->lua);
    lua_pushcfunction(app->lua, l_power_level);
    lua_setfield(app->lua, -2, "level");
    lua_pushcfunction(app->lua, l_power_charging);
    lua_setfield(app->lua, -2, "charging");
    lua_setfield(app->lua, -2, "power");
    lua_newtable(app->lua);
    lua_pushcfunction(app->lua, l_sound_available);
    lua_setfield(app->lua, -2, "available");
    lua_pushcfunction(app->lua, l_unavailable);
    lua_setfield(app->lua, -2, "note");
    lua_pushcfunction(app->lua, l_unavailable);
    lua_setfield(app->lua, -2, "tone");
    lua_pushcfunction(app->lua, l_unavailable);
    lua_setfield(app->lua, -2, "stop");
    lua_setfield(app->lua, -2, "sound");
    lua_newtable(app->lua);
    lua_pushcfunction(app->lua, l_radio_available);
    lua_setfield(app->lua, -2, "available");
    lua_pushcfunction(app->lua, l_unavailable);
    lua_setfield(app->lua, -2, "send");
    lua_setfield(app->lua, -2, "radio");
    lua_setglobal(app->lua, "tacmag");

    /* El maestro avisa a Lua. Su HAL pasa a usar esta app como ctx
     * y reenvía tx/now/local_light/log al HAL original guardado. */
    app->hal = master->hal;
    master->hal.ctx = app;
    master->hal.tx = wrap_tx;
    master->hal.now_ms = wrap_now;
    master->hal.local_light = wrap_local_light;
    master->hal.log = wrap_log;
    master->hal.on_touch = cb_touch;
    master->hal.on_shape = cb_shape;
    master->hal.on_capability = cb_capability;
    return app;
}

void tacmag_lua_app_destroy(tacmag_lua_app_t *app)
{
    if (!app)
        return;
    if (app->lua)
        lua_close(app->lua);
    free(app);
}

void tacmag_lua_app_tick(tacmag_lua_app_t *app, uint32_t now_ms)
{
    unsigned i;
    for (i = 0; i < sizeof(app->timers) / sizeof(app->timers[0]); i++) {
        if (!app->timers[i].used || now_ms < app->timers[i].next_ms)
            continue;
        if (app->timers[i].period_ms)
            app->timers[i].next_ms = now_ms + app->timers[i].period_ms;
        else
            app->timers[i].used = false;
        call_ref(app, app->timers[i].ref, 0);
    }
}

#endif /* TACMAG_WITH_LUA */
