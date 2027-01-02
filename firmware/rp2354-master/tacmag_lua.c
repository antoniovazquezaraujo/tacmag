/*
 * Binding Lua 5.4 de la API `tacmag` sobre tacmag_master, con
 * sandbox (ver tacmag_lua.h). Sin TACMAG_WITH_LUA no compila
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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lauxlib.h"
#include "lualib.h"

#define HOOK_INTERVAL        100u   /* instrucciones entre hooks */
#define EVENT_RESERVE_BYTES  4096u  /* colchón para entregar eventos */
#define STRIKE_LIMIT         3u     /* presupuestos agotados seguidos */
#define ORDER_BURST          512u   /* órdenes de luz de golpe */
#define ORDER_REFILL_PER_MS  2u     /* 2000 órdenes/s sostenidas */
#define LOGS_PER_EVENT       8u
#define MIN_MEMORY_LIMIT     (64u * 1024u)

static tacmag_lua_app_t *app_of(lua_State *lua)
{
    /* El puntero vive en el extra space del estado: sin asignar
     * memoria ni tocar el registro (el hook lo lee a menudo). */
    return *(tacmag_lua_app_t **)lua_getextraspace(lua);
}

/* --- Allocator con tope --------------------------------------- */

static void *lua_alloc(void *ud, void *ptr, size_t osize, size_t nsize)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)ud;
    /* Con ptr NULL, osize codifica el tipo, no un tamaño. */
    size_t old = ptr ? osize : 0;
    void *np;
    if (nsize == 0) {
        free(ptr);
        app->mem_used -= old;
        return NULL;
    }
    if (nsize > old &&
        app->mem_used + (nsize - old) > app->limits.memory_limit_bytes) {
        app->alloc_denied++;
        return NULL; /* Lua lo convierte en error de memoria */
    }
    np = realloc(ptr, nsize);
    if (!np)
        return NULL;
    app->mem_used = app->mem_used - old + nsize;
    if (app->mem_used > app->mem_peak)
        app->mem_peak = app->mem_used;
    return np;
}

static int lua_panic(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    const char *msg = lua_tostring(lua, -1);
    if (app && app->hal.log)
        app->hal.log(app->hal.ctx,
                     msg ? msg : "tacmag: pánico Lua sin mensaje");
    return 0; /* Lua aborta tras el handler: no hay recuperación */
}

/* --- Presupuesto de instrucciones ------------------------------ */

static void budget_hook(lua_State *lua, lua_Debug *ar)
{
    tacmag_lua_app_t *app = app_of(lua);
    (void)ar;
    if (!app)
        return;
    app->budget_remaining -= (int32_t)HOOK_INTERVAL;
    if (app->budget_remaining < 0) {
        /* A partir de aquí el hook salta en cada instrucción:
         * si la app captura el error con pcall y sigue en bucle,
         * el siguiente error cae fuera del pcall y el evento
         * termina de verdad. Sin esto, pcall(while true) en un
         * while exterior colgaría el maestro para siempre. */
        lua_sethook(lua, budget_hook, LUA_MASKCOUNT, 1);
        luaL_error(lua, "tacmag: presupuesto de instrucciones agotado");
    }
}

static void begin_event(tacmag_lua_app_t *app, uint32_t budget)
{
    app->budget_total = budget;
    app->budget_remaining = (int32_t)budget;
    app->logs_this_event = 0;
    lua_sethook(app->lua, budget_hook, LUA_MASKCOUNT,
                (int)HOOK_INTERVAL);
}

/* Cierra el evento; devuelve true si se agotó el presupuesto. */
static bool end_event(tacmag_lua_app_t *app, bool is_load)
{
    bool exceeded = app->budget_remaining < 0;
    lua_sethook(app->lua, NULL, 0, 0);
    if (!is_load) {
        uint32_t used = exceeded
            ? app->budget_total
            : app->budget_total - (uint32_t)app->budget_remaining;
        app->last_event_instructions = used;
        if (used > app->max_event_instructions)
            app->max_event_instructions = used;
    }
    if (exceeded)
        app->budget_exceeded++;
    return exceeded;
}

static void log_capped(tacmag_lua_app_t *app, const char *msg, size_t len)
{
    char buf[TACMAG_LUA_MAX_LOG_CHARS + 1];
    if (!app->hal.log)
        return;
    if (len > TACMAG_LUA_MAX_LOG_CHARS) {
        memcpy(buf, msg, TACMAG_LUA_MAX_LOG_CHARS - 3);
        memcpy(buf + TACMAG_LUA_MAX_LOG_CHARS - 3, "...", 3);
        buf[TACMAG_LUA_MAX_LOG_CHARS] = '\0';
    } else {
        memcpy(buf, msg, len);
        buf[len] = '\0';
    }
    app->hal.log(app->hal.ctx, buf);
}

/* Llama al handler ref con nargs ya en la pila. Devuelve 0 ok,
 * 1 error Lua, 2 presupuesto agotado. Nunca deja la pila sucia
 * ni propaga: un handler roto no tumba el maestro. */
static int call_ref(tacmag_lua_app_t *app, int ref, int nargs)
{
    int status;
    bool exceeded;
    if (ref == LUA_NOREF) {
        lua_pop(app->lua, nargs);
        return 0;
    }
    lua_rawgeti(app->lua, LUA_REGISTRYINDEX, ref);
    lua_insert(app->lua, -nargs - 1);
    begin_event(app, app->limits.event_instruction_budget);
    status = lua_pcall(app->lua, nargs, 0, 0);
    exceeded = end_event(app, false);
    if (status == LUA_OK)
        return 0;
    {
        const char *msg = lua_tostring(app->lua, -1);
        if (!msg)
            msg = "tacmag: error Lua sin mensaje";
        log_capped(app, msg, strlen(msg));
        lua_pop(app->lua, 1);
    }
    if (exceeded)
        return 2;
    app->handler_errors++;
    return 1;
}

/* ¿Queda colchón para construir los argumentos de un evento sin
 * arriesgar un pánico por OOM fuera de pcall? Si la app llenó su
 * memoria, el evento se descarta y se cuenta; cuando libere,
 * los eventos vuelven solos. */
static bool event_reserve_ok(tacmag_lua_app_t *app)
{
    if (app->mem_used + EVENT_RESERVE_BYTES >
        app->limits.memory_limit_bytes) {
        /* Puede ser basura sin recoger, no memoria viva. */
        lua_gc(app->lua, LUA_GCCOLLECT, 0);
    }
    if (app->mem_used + EVENT_RESERVE_BYTES >
        app->limits.memory_limit_bytes) {
        app->dropped_events++;
        return false;
    }
    return true;
}

/* Ritmo de órdenes de luz: cubo de tokens. Una app puede
 * renderizar la malla entera de golpe (ráfaga 512), pero no
 * inundar el enlace de 19200 baudios en bucle. */
static bool order_allowed(tacmag_lua_app_t *app, uint32_t count)
{
    uint32_t now = app->hal.now_ms(app->hal.ctx);
    uint32_t elapsed = now - app->order_last_refill_ms;
    if (elapsed) {
        uint32_t refill = elapsed * ORDER_REFILL_PER_MS;
        app->order_tokens += refill;
        if (app->order_tokens > ORDER_BURST || refill > ORDER_BURST)
            app->order_tokens = ORDER_BURST;
        app->order_last_refill_ms = now;
    }
    if (app->order_tokens >= count) {
        app->order_tokens -= count;
        return true;
    }
    app->orders_dropped += count;
    return false;
}

static uint32_t count_screen_nodes(tacmag_lua_app_t *app)
{
    uint32_t n = 0;
    unsigned i;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        const tacmag_master_node_t *node = &app->master->nodes[i];
        if (node->used && node->has_coord)
            n++;
    }
    return n;
}

/* --- Ayudantes de argumentos ----------------------------------- */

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
    lua_Integer id = 0;
    if (lua_istable(lua, index)) {
        lua_getfield(lua, index, "id");
        id = lua_tointeger(lua, -1);
        lua_pop(lua, 1);
    } else {
        id = lua_tointeger(lua, index);
    }
    return id > 0 ? (uint32_t)id : 0;
}

static bool parse_color(const char *text, uint8_t *r, uint8_t *g, uint8_t *b)
{
    unsigned value = 0;
    int i;
    if (!text || text[0] != '#' || strlen(text) != 7)
        return false;
    for (i = 1; i < 7; i++) {
        char c = text[i];
        unsigned digit;
        if (c >= '0' && c <= '9') digit = (unsigned)(c - '0');
        else if (c >= 'a' && c <= 'f') digit = (unsigned)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') digit = (unsigned)(c - 'A' + 10);
        else return false; /* strtoul aceptaba "#-12345" y "# 12345" */
        value = (value << 4) | digit;
    }
    *r = (uint8_t)(value >> 16);
    *g = (uint8_t)(value >> 8);
    *b = (uint8_t)value;
    return true;
}

static uint8_t brightness_arg(lua_State *lua, int index)
{
    double value = luaL_optnumber(lua, index, 1.0);
    if (value != value) value = 1.0; /* NaN: no convertir a uint8 */
    if (value < 0.0) value = 0.0;
    if (value > 1.0) value = 1.0;
    return (uint8_t)(value * 255.0 + 0.5);
}

static int clamped_int_arg(lua_State *lua, int index)
{
    lua_Integer value = luaL_checkinteger(lua, index);
    if (value > 1000000) return 1000000;
    if (value < -1000000) return -1000000;
    return (int)value;
}

static uint16_t period_arg(lua_State *lua, int index, lua_Integer def)
{
    lua_Integer value = luaL_optinteger(lua, index, def);
    if (value < 0 || value > 65535)
        luaL_argerror(lua, index, "periodo fuera de rango 0..65535");
    return (uint16_t)value;
}

/* --- Registro de handlers y temporizadores --------------------- */

static int register_handler(lua_State *lua, int *ref, uint8_t *strikes)
{
    luaL_checktype(lua, 1, LUA_TFUNCTION);
    if (*ref != LUA_NOREF)
        luaL_unref(lua, LUA_REGISTRYINDEX, *ref);
    lua_pushvalue(lua, 1);
    *ref = luaL_ref(lua, LUA_REGISTRYINDEX);
    *strikes = 0;
    return 0;
}

static int l_on_touch(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    return register_handler(lua, &app->touch_ref, &app->touch_strikes);
}

static int l_on_release(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    return register_handler(lua, &app->release_ref,
                            &app->release_strikes);
}

static int l_on_long_touch(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    return register_handler(lua, &app->long_touch_ref,
                            &app->long_touch_strikes);
}

static int l_on_shape(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    return register_handler(lua, &app->shape_ref, &app->shape_strikes);
}

static int l_on_capability(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    return register_handler(lua, &app->capability_ref,
                            &app->capability_strikes);
}

static int add_timer(lua_State *lua, bool repeat)
{
    tacmag_lua_app_t *app = app_of(lua);
    lua_Integer ms = luaL_checkinteger(lua, 1);
    unsigned i, active = 0;
    luaL_checktype(lua, 2, LUA_TFUNCTION);
    if (ms < 0 || ms > (lua_Integer)TACMAG_LUA_MAX_TIMER_MS)
        return luaL_error(lua, "tacmag: temporizador fuera de rango");
    if (repeat && ms < (lua_Integer)app->limits.min_every_ms)
        return luaL_error(lua, "tacmag: every demasiado frecuente");
    for (i = 0; i < TACMAG_LUA_MAX_TIMERS; i++)
        if (app->timers[i].used)
            active++;
    if (active >= app->limits.max_timers)
        return luaL_error(lua, "tacmag: demasiados temporizadores");
    for (i = 0; i < TACMAG_LUA_MAX_TIMERS; i++) {
        if (!app->timers[i].used) {
            lua_pushvalue(lua, 2);
            app->timers[i].ref = luaL_ref(lua, LUA_REGISTRYINDEX);
            app->timers[i].period_ms = (uint32_t)ms;
            app->timers[i].repeat = repeat;
            app->timers[i].strikes = 0;
            app->timers[i].next_ms =
                app->master->hal.now_ms(app->master->hal.ctx) +
                (uint32_t)ms;
            app->timers[i].used = true;
            return 0;
        }
    }
    return luaL_error(lua, "tacmag: demasiados temporizadores");
}

static int l_every(lua_State *lua) { return add_timer(lua, true); }
static int l_after(lua_State *lua) { return add_timer(lua, false); }

/* --- Forma y píxeles ------------------------------------------- */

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
    int x = clamped_int_arg(lua, 1);
    int y = clamped_int_arg(lua, 2);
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
        clamped_int_arg(lua, 2), clamped_int_arg(lua, 3),
        clamped_int_arg(lua, 4), clamped_int_arg(lua, 5));
    if (index < 0)
        lua_pushnil(lua);
    else
        lua_pushinteger(lua, index);
    return 1;
}

/* --- Luz -------------------------------------------------------- */

static int l_light(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    uint8_t r, g, b;
    if (!parse_color(luaL_checkstring(lua, 2), &r, &g, &b))
        return luaL_error(lua, "tacmag.light: color #rrggbb esperado");
    lua_pushboolean(lua, order_allowed(app, 1) &&
                    tacmag_master_light(app->master, pixel_id_arg(lua, 1),
                                        r, g, b, brightness_arg(lua, 3)));
    return 1;
}

static int l_blink(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    uint8_t r, g, b;
    uint16_t period = period_arg(lua, 3, 1000);
    uint16_t phase = period_arg(lua, 4, 0);
    if (!parse_color(luaL_checkstring(lua, 2), &r, &g, &b))
        return luaL_error(lua, "tacmag.blink: color #rrggbb esperado");
    lua_pushboolean(lua, order_allowed(app, 1) &&
                    tacmag_master_blink(app->master, pixel_id_arg(lua, 1),
                                        r, g, b, 255u, period, phase,
                                        false));
    return 1;
}

static int l_breathe(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    uint8_t r, g, b;
    uint16_t period = period_arg(lua, 3, 2400);
    if (!parse_color(luaL_checkstring(lua, 2), &r, &g, &b))
        return luaL_error(lua, "tacmag.breathe: color #rrggbb esperado");
    lua_pushboolean(lua, order_allowed(app, 1) &&
                    tacmag_master_blink(app->master, pixel_id_arg(lua, 1),
                                        r, g, b, 255u, period, 0, true));
    return 1;
}

static int l_pattern(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    const char *name = luaL_checkstring(lua, 2);
    uint32_t id = pixel_id_arg(lua, 1);
    bool ok;
    if (!order_allowed(app, 1)) {
        lua_pushboolean(lua, false);
        return 1;
    }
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
    lua_pushboolean(lua, order_allowed(app, 1) &&
                    tacmag_master_off(app->master, pixel_id_arg(lua, 1)));
    return 1;
}

static int l_all(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    uint8_t r, g, b, brightness = brightness_arg(lua, 2);
    unsigned i;
    if (!parse_color(luaL_checkstring(lua, 1), &r, &g, &b))
        return luaL_error(lua, "tacmag.all: color #rrggbb esperado");
    if (!order_allowed(app, count_screen_nodes(app)))
        return 0; /* fotograma entero descartado, no a medias */
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        const tacmag_master_node_t *node = &app->master->nodes[i];
        if (node->used && node->has_coord)
            tacmag_master_light(app->master, node->id, r, g, b, brightness);
    }
    return 0;
}

/* Cuadro completo: tabla [id] = "#rrggbb", omitidos en negro.
 * Una cola ocupada devuelve false para que el autor no salte cuadros. */
static int l_frame(lua_State *lua)
{
    tacmag_lua_app_t *app=app_of(lua);
    uint8_t rgb[TACMAG_MASTER_MAX_NODES][3]={{0}};
    uint8_t brightness=brightness_arg(lua,2);
    unsigned i,count=0;
    luaL_checktype(lua,1,LUA_TTABLE);
    lua_pushnil(lua);
    while(lua_next(lua,1)) {
        const tacmag_master_node_t *node;
        lua_Integer id;
        if(++count>TACMAG_MASTER_MAX_NODES || !lua_isinteger(lua,-2))
            return luaL_error(lua,"tacmag.frame: claves de ID y máximo 128 píxeles");
        id=lua_tointeger(lua,-2);
        if(id<=0 || (uint64_t)id>UINT32_MAX)
            return luaL_error(lua,"tacmag.frame: ID fuera de rango");
        node=tacmag_master_find(app->master,(uint32_t)id);
        if(!node || !node->has_coord)
            return luaL_error(lua,"tacmag.frame: ID fuera de la malla");
        i=(unsigned)(node-app->master->nodes);
        if(!lua_isstring(lua,-1) || !parse_color(lua_tostring(lua,-1),
                   &rgb[i][0],&rgb[i][1],&rgb[i][2]))
            return luaL_error(lua,"tacmag.frame: color #rrggbb esperado");
        lua_pop(lua,1);
    }
    for(i=0;i<TACMAG_MASTER_MAX_NODES;i++) {
        const tacmag_master_node_t *n=&app->master->nodes[i];
        if(n->used && n->has_coord && n->id!=app->master->id &&
           n->last_announcement_ms && n->fw_major==0 && n->fw_minor<2) {
            lua_pushboolean(lua,false);
            lua_pushliteral(lua,"fotogramas: actualizar firmware de todos los píxeles a 0.2");
            return 2;
        }
    }
    if(!order_allowed(app,1)) {lua_pushboolean(lua,false); return 1;}
    lua_pushboolean(lua,tacmag_master_present(app->master,
                    (const uint8_t (*)[3])rgb,brightness));
    return 1;
}

static int l_clear(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    if (order_allowed(app, count_screen_nodes(app)))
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

/* floor(v/2) también para v negativo (el / de C trunca hacia 0). */
static int floor_half(int v)
{
    return v >= 0 ? v / 2 : -((-v + 1) / 2);
}

/* tacmag.text(texto, offset, color[, brillo]): cada carácter ocupa
 * 4 columnas (3 de glifo + 1 de separación; tras el último no hay
 * separación, así que el texto mide len*4-1 columnas y 5 filas).
 *
 * Centrado sobre la caja envolvente (bounding box) de la forma que
 * conoce el maestro, no sobre el centro de masa: en una forma
 * irregular las celdas ausentes simplemente no reciben orden y el
 * resto se enciende/apaga según su posición en la caja.
 * - Vertical, siempre: origen_y = floor((alto - 5) / 2). Si el alto
 *   es par sobra una fila abajo; si alto < 5 el origen es negativo
 *   y el glifo se recorta (p. ej. alto 4: se ven las filas 1..4).
 * - Horizontal, si el texto cabe (len*4-1 <= ancho): origen_x =
 *   floor((ancho - (len*4-1)) / 2), sobra una columna a la derecha
 *   si la diferencia es impar, y offset se ignora: no hay scroll.
 * - Si no cabe: scroll como antes, columna = x_local + offset
 *   módulo (len+3)*4 (3 caracteres de espacio tras el texto antes
 *   de repetir), pero manteniendo el centrado vertical. */
static int l_text(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    const char *raw = luaL_optstring(lua, 1, "HOLA");
    int offset = (int)luaL_optinteger(lua, 2, 0);
    uint8_t r, g, b, brightness = brightness_arg(lua, 4);
    tacmag_shape_t shape;
    size_t len = strlen(raw);
    int text_width, origin_x, origin_y;
    bool fits;
    unsigned i;
    if (offset > 1000000) offset = 1000000;
    if (offset < -1000000) offset = -1000000;
    if (!parse_color(luaL_optstring(lua, 3, "#4ade80"), &r, &g, &b))
        return luaL_error(lua, "tacmag.text: color #rrggbb esperado");
    if (len == 0) { raw = "HOLA"; len = 4; }
    if (len > 4096) len = 4096; /* cartel, no novela */
    if (!order_allowed(app, count_screen_nodes(app)))
        return 0;
    tacmag_master_shape(app->master, &shape);
    text_width = (int)len * 4 - 1;
    fits = text_width <= (int)shape.width;
    origin_x = fits ? floor_half((int)shape.width - text_width) : 0;
    origin_y = floor_half((int)shape.height - 5);
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        const tacmag_master_node_t *node = &app->master->nodes[i];
        int local_x, local_y, row, column;
        bool on = false;
        if (!node->used || !node->has_coord)
            continue;
        local_x = node->x - shape.min_x;
        local_y = node->y - shape.min_y;
        row = local_y - origin_y;
        if (row >= 0 && row <= 4) {
            const char *glyph;
            if (fits) {
                column = local_x - origin_x;
                if (column < 0 || column >= text_width)
                    column = -1; /* margen del centrado: apagado */
            } else {
                /* +3 caracteres de espacio tras el texto, como en JS. */
                int cycle = (int)(len + 3) * 4;
                column = (local_x + offset) % cycle;
                if (column < 0) column += cycle;
            }
            if (column >= 0) {
                glyph = glyph_rows(column / 4 < (int)len
                                       ? raw[column / 4] : ' ');
                on = (column % 4) != 3 &&
                     glyph[row * 3 + (column % 4)] == '1';
            }
        }
        if (on)
            tacmag_master_light(app->master, node->id, r, g, b, brightness);
        else
            tacmag_master_off(app->master, node->id);
    }
    return 0;
}

/* --- Utilidades y capacidades ----------------------------------- */

static int l_now_ms(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    /* Monótono módulo 2^32 (~49,7 días): las apps deben comparar
     * diferencias, no valores absolutos. */
    lua_pushinteger(lua,
                    (lua_Integer)app->master->hal.now_ms(app->master->hal.ctx));
    return 1;
}

static int l_log(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    size_t len;
    const char *msg = luaL_checklstring(lua, 1, &len);
    if (app->logs_this_event >= LOGS_PER_EVENT) {
        app->logs_dropped++;
        return 0;
    }
    app->logs_this_event++;
    log_capped(app, msg, len);
    return 0;
}

/* print/warn de la base, redirigidos al log con los mismos topes
 * (en placa, print iría a la consola USB sin control). */
static int l_print(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    char buf[TACMAG_LUA_MAX_LOG_CHARS + 1];
    size_t used = 0;
    int i, nargs = lua_gettop(lua);
    if (app->logs_this_event >= LOGS_PER_EVENT) {
        app->logs_dropped++;
        return 0;
    }
    app->logs_this_event++;
    buf[0] = '\0';
    for (i = 1; i <= nargs && used < TACMAG_LUA_MAX_LOG_CHARS; i++) {
        size_t len;
        const char *text = luaL_tolstring(lua, i, &len);
        size_t room = TACMAG_LUA_MAX_LOG_CHARS - used;
        if (i > 1 && room > 1) {
            buf[used++] = ' ';
            room--;
        }
        if (len > room) len = room;
        memcpy(buf + used, text, len);
        used += len;
        buf[used] = '\0';
        lua_pop(lua, 1);
    }
    log_capped(app, buf, used);
    return 0;
}

/* tacmag.power / sound / radio: capacidades, no celdas. Sin módulo
 * —o sin permiso en el manifiesto— devuelven false/nil y la
 * aplicación sigue (docs/actual/modulos.md). */
static int l_power_level(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    int level;
    if (!(app->granted_capabilities & TACMAG_APP_CAP_BATTERY)) {
        lua_pushnil(lua);
        return 1;
    }
    level = tacmag_master_power_level(app->master);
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
    lua_pushboolean(lua,
                    (app->granted_capabilities & TACMAG_APP_CAP_SOUND) &&
                    tacmag_master_has_capability(app->master,
                                                 TACMAG_CAP_SOUND));
    return 1;
}

static int l_radio_available(lua_State *lua)
{
    tacmag_lua_app_t *app = app_of(lua);
    lua_pushboolean(lua,
                    (app->granted_capabilities & TACMAG_APP_CAP_RADIO) &&
                    tacmag_master_has_capability(app->master,
                                                 TACMAG_CAP_RADIO));
    return 1;
}

static int l_unavailable(lua_State *lua)
{
    /* sound.note/tone/stop y radio.send: el mensaje al módulo aún
     * no está en el protocolo v0; devolver false, no fingir. */
    lua_pushboolean(lua, false);
    return 1;
}

static const luaL_Reg tacmag_funcs[] = {
    {"on_touch", l_on_touch},
    {"on_release", l_on_release},
    {"on_long_touch", l_on_long_touch},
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
    {"frame", l_frame},
    {"now_ms", l_now_ms},
    {"log", l_log},
    {NULL, NULL}
};

/* --- Callbacks del maestro hacia Lua ---------------------------- */

static void note_strike(tacmag_lua_app_t *app, int *ref,
                        uint8_t *strikes, int result, const char *what)
{
    if (result == 2) {
        if (++(*strikes) >= STRIKE_LIMIT && *ref != LUA_NOREF) {
            char buf[96];
            luaL_unref(app->lua, LUA_REGISTRYINDEX, *ref);
            *ref = LUA_NOREF;
            *strikes = 0;
            snprintf(buf, sizeof(buf),
                     "tacmag: handler %s desactivado tras %u "
                     "presupuestos agotados", what, STRIKE_LIMIT);
            log_capped(app, buf, strlen(buf));
        }
    } else {
        *strikes = 0;
    }
}

/* Dedos pulsados: seguimiento para duración y toque largo. */
static unsigned pressed_slot(tacmag_lua_app_t *app, uint32_t id,
                             bool create)
{
    unsigned i, free_slot = TACMAG_MASTER_MAX_NODES;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        if (app->pressed[i].id == id)
            return i;
        if (!app->pressed[i].id && free_slot == TACMAG_MASTER_MAX_NODES)
            free_slot = i;
    }
    return create ? free_slot : TACMAG_MASTER_MAX_NODES;
}

static void call_pixel_handler(tacmag_lua_app_t *app, int *ref,
                               uint8_t *strikes, const char *what,
                               const tacmag_master_node_t *pixel,
                               bool with_held, uint32_t held_ms)
{
    int result;
    if (*ref == LUA_NOREF || !event_reserve_ok(app))
        return;
    push_pixel(app->lua, app->master, pixel);
    if (with_held)
        lua_pushinteger(app->lua, (lua_Integer)held_ms);
    result = call_ref(app, *ref, with_held ? 2 : 1);
    note_strike(app, ref, strikes, result, what);
}

static void cb_touch(void *ctx, const tacmag_master_node_t *pixel,
                     bool pressed, uint16_t held_ms)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)ctx;
    uint32_t now = app->master->hal.now_ms(app->master->hal.ctx);
    unsigned slot = pressed_slot(app, pixel->id, pressed);
    if (pressed) {
        /* El núcleo del maestro ya filtra la repetición de señal
         * de vida: cada pulsar que llega aquí es una transición
         * (o un toque nuevo tras un soltar perdido). */
        if (slot < TACMAG_MASTER_MAX_NODES) {
            app->pressed[slot].id = pixel->id;
            app->pressed[slot].start_ms = now;
            app->pressed[slot].x = pixel->x;
            app->pressed[slot].y = pixel->y;
            app->pressed[slot].long_fired = false;
            app->pressed[slot].last_refresh_ms = now;
        }
        call_pixel_handler(app, &app->touch_ref, &app->touch_strikes,
                           "on_touch", pixel, false, 0);
    } else {
        /* Duración: la que mide el esclavo si la manda; si no
         * (held_ms=0), la que ha visto el maestro desde el pulsar. */
        uint32_t held = held_ms;
        if (!held && slot < TACMAG_MASTER_MAX_NODES)
            held = now - app->pressed[slot].start_ms;
        if (slot < TACMAG_MASTER_MAX_NODES)
            app->pressed[slot].id = 0;
        call_pixel_handler(app, &app->release_ref,
                           &app->release_strikes, "on_release",
                           pixel, true, held);
    }
}

/* Toque largo derivado en el maestro: dispara en tick, con el
 * dedo aún puesto, una sola vez por pulsación. */
static void check_long_touches(tacmag_lua_app_t *app, uint32_t now_ms)
{
    unsigned i;
    if (app->long_touch_ref == LUA_NOREF)
        return;
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        uint32_t id = app->pressed[i].id;
        uint32_t held;
        unsigned n;
        if (!id || app->pressed[i].long_fired)
            continue;
        held = now_ms - app->pressed[i].start_ms;
        if (held < TACMAG_LUA_LONG_TOUCH_MS)
            continue;
        /* Sin confirmación del esclavo de haber llegado a
         * 600 ms no hay toque largo: un refresco de 400 ms sigue
         * "fresco" a los 600 ms aunque la pieza se retirara a
         * los 401 ms. El píxel propio del maestro no repite: su
         * dedo es local y no puede desaparecer. Si la
         * confirmación de 600/800 ms llega tarde, dispara
         * entonces. */
        if (id != app->master->id) {
            const tacmag_master_node_t *node = NULL;
            unsigned n;
            for (n = 0; n < TACMAG_MASTER_MAX_NODES; n++)
                if (app->master->nodes[n].used &&
                    app->master->nodes[n].id == id)
                    node = &app->master->nodes[n];
            if (!node || !node->touch_pressed ||
                node->last_touch_held_ms < TACMAG_LUA_LONG_TOUCH_MS ||
                now_ms - node->last_touch_refresh_ms >
                    TACMAG_LUA_TOUCH_FRESH_MS)
                continue;
        }
        app->pressed[i].long_fired = true;
        for (n = 0; n < TACMAG_MASTER_MAX_NODES; n++) {
            const tacmag_master_node_t *node = &app->master->nodes[n];
            if (node->used && node->id == id) {
                call_pixel_handler(app, &app->long_touch_ref,
                                   &app->long_touch_strikes,
                                   "on_long_touch", node, true, held);
                break;
            }
        }
    }
}

static void cb_shape(void *ctx, const tacmag_shape_t *shape)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)ctx;
    int result;
    unsigned i;
    /* Un píxel retirado (o en un fragmento cortado) con el dedo
     * puesto nunca mandará su soltar: sintetizar on_release aquí o
     * la app se queda con el dedo bloqueado (p. ej. el pincel de
     * dibujo pintando para siempre) y el toque largo fantasma. */
    for (i = 0; i < TACMAG_MASTER_MAX_NODES; i++) {
        uint32_t id = app->pressed[i].id;
        const tacmag_master_node_t *node = NULL;
        unsigned n;
        if (!id)
            continue;
        for (n = 0; n < TACMAG_MASTER_MAX_NODES; n++) {
            const tacmag_master_node_t *cand = &app->master->nodes[n];
            if (cand->used && cand->id == id && cand->has_coord) {
                node = cand;
                break;
            }
        }
        if (node)
            continue;
        {
            tacmag_master_node_t gone;
            uint32_t now = app->master->hal.now_ms(app->master->hal.ctx);
            memset(&gone, 0, sizeof(gone));
            gone.used = true;
            gone.id = id;
            gone.has_coord = true;
            gone.x = app->pressed[i].x;
            gone.y = app->pressed[i].y;
            app->pressed[i].id = 0;
            call_pixel_handler(app, &app->release_ref,
                               &app->release_strikes, "on_release",
                               &gone, true, now - app->pressed[i].start_ms);
        }
    }
    if (app->shape_ref == LUA_NOREF)
        return;
    if (!event_reserve_ok(app))
        return;
    lua_newtable(app->lua);
    lua_pushinteger(app->lua, shape->width);
    lua_setfield(app->lua, -2, "width");
    lua_pushinteger(app->lua, shape->height);
    lua_setfield(app->lua, -2, "height");
    lua_pushinteger(app->lua, shape->count);
    lua_setfield(app->lua, -2, "count");
    lua_pushboolean(app->lua, shape->is_rectangle);
    lua_setfield(app->lua, -2, "is_rectangle");
    result = call_ref(app, app->shape_ref, 1);
    note_strike(app, &app->shape_ref, &app->shape_strikes, result,
                "on_shape");
}

static void cb_capability(void *ctx, const char *capability, bool present,
                          uint32_t node_id)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)ctx;
    uint16_t bit = 0;
    int result;
    (void)node_id;
    if (app->capability_ref == LUA_NOREF)
        return;
    if (strcmp(capability, "sound") == 0) bit = TACMAG_APP_CAP_SOUND;
    else if (strcmp(capability, "radio") == 0) bit = TACMAG_APP_CAP_RADIO;
    else if (strcmp(capability, "battery") == 0) bit = TACMAG_APP_CAP_BATTERY;
    if (bit && !(app->granted_capabilities & bit))
        return; /* no declarado en el manifiesto: no se avisa */
    if (!event_reserve_ok(app))
        return;
    lua_pushstring(app->lua, capability);
    lua_pushboolean(app->lua, present);
    result = call_ref(app, app->capability_ref, 2);
    note_strike(app, &app->capability_ref, &app->capability_strikes,
                result, "on_capability");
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

static void wrap_power(void *ctx, uint8_t brightness_limit)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)ctx;
    if (app->hal.on_power)
        app->hal.on_power(app->hal.ctx, brightness_limit);
}

/* --- Creación / carga / tick ------------------------------------ */

static tacmag_lua_limits_t normalize_limits(const tacmag_lua_limits_t *in)
{
    tacmag_lua_limits_t limits;
    memset(&limits, 0, sizeof(limits));
    if (in)
        limits = *in;
    if (!limits.memory_limit_bytes)
        limits.memory_limit_bytes = TACMAG_LUA_DEFAULT_MEMORY_LIMIT;
    if (limits.memory_limit_bytes < MIN_MEMORY_LIMIT)
        limits.memory_limit_bytes = MIN_MEMORY_LIMIT;
    if (!limits.event_instruction_budget)
        limits.event_instruction_budget =
            TACMAG_LUA_DEFAULT_EVENT_BUDGET;
    if (limits.event_instruction_budget < 1000u)
        limits.event_instruction_budget = 1000u;
    if (!limits.load_instruction_budget)
        limits.load_instruction_budget = TACMAG_LUA_DEFAULT_LOAD_BUDGET;
    if (limits.load_instruction_budget < 10000u)
        limits.load_instruction_budget = 10000u;
    if (!limits.max_timers || limits.max_timers > TACMAG_LUA_MAX_TIMERS)
        limits.max_timers = TACMAG_LUA_MAX_TIMERS;
    if (!limits.min_every_ms)
        limits.min_every_ms = TACMAG_LUA_DEFAULT_MIN_EVERY_MS;
    return limits;
}

tacmag_lua_app_t *tacmag_lua_app_create_with_limits(
    tacmag_master_t *master, const tacmag_lua_limits_t *limits_in)
{
    tacmag_lua_app_t *app = (tacmag_lua_app_t *)calloc(1, sizeof(*app));
    unsigned i;
    if (!app)
        return NULL;
    app->master = master;
    app->limits = normalize_limits(limits_in);
    app->granted_capabilities = TACMAG_APP_CAP_ALL;
    app->touch_ref = LUA_NOREF;
    app->release_ref = LUA_NOREF;
    app->long_touch_ref = LUA_NOREF;
    app->shape_ref = LUA_NOREF;
    app->capability_ref = LUA_NOREF;
    for (i = 0; i < TACMAG_LUA_MAX_TIMERS; i++)
        app->timers[i].ref = LUA_NOREF;
    app->hal = master->hal;
    app->order_tokens = ORDER_BURST;
    app->order_last_refill_ms = master->hal.now_ms(master->hal.ctx);

    app->lua = lua_newstate(lua_alloc, app);
    if (!app->lua) {
        free(app);
        return NULL;
    }
    *(tacmag_lua_app_t **)lua_getextraspace(app->lua) = app;
    lua_atpanic(app->lua, lua_panic);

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

    /* De la base, fuera lo que escapa del sandbox: load acepta
     * bytecode (no seguro con código no confiable) y
     * loadfile/dofile tocan el sistema de ficheros del host. */
    lua_pushnil(app->lua); lua_setglobal(app->lua, "load");
    lua_pushnil(app->lua); lua_setglobal(app->lua, "loadfile");
    lua_pushnil(app->lua); lua_setglobal(app->lua, "dofile");
    lua_pushnil(app->lua); lua_setglobal(app->lua, "collectgarbage");
    lua_pushcfunction(app->lua, l_print);
    lua_setglobal(app->lua, "print");
    lua_pushcfunction(app->lua, l_print);
    lua_setglobal(app->lua, "warn");
    /* string.dump produce bytecode: fuera también. Y la metatabla
     * de string queda protegida contra reescritura. */
    lua_getglobal(app->lua, LUA_STRLIBNAME);
    lua_pushnil(app->lua);
    lua_setfield(app->lua, -2, "dump");
    lua_pop(app->lua, 1);
    lua_pushstring(app->lua, "");
    if (lua_getmetatable(app->lua, -1)) {
        lua_pushboolean(app->lua, 0);
        lua_setfield(app->lua, -2, "__metatable");
        lua_pop(app->lua, 1);
    }
    lua_pop(app->lua, 1);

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
     * y reenvía tx/now/local_light/log/power al HAL original. */
    master->hal.ctx = app;
    master->hal.tx = wrap_tx;
    master->hal.now_ms = wrap_now;
    master->hal.local_light = wrap_local_light;
    master->hal.log = wrap_log;
    master->hal.on_touch = cb_touch;
    master->hal.on_shape = cb_shape;
    master->hal.on_capability = cb_capability;
    master->hal.on_power = wrap_power;
    return app;
}

tacmag_lua_app_t *tacmag_lua_app_create(tacmag_master_t *master)
{
    return tacmag_lua_app_create_with_limits(master, NULL);
}

void tacmag_lua_app_set_capabilities(tacmag_lua_app_t *app,
                                     uint16_t capabilities)
{
    if (app)
        app->granted_capabilities = capabilities & TACMAG_APP_CAP_ALL;
}

void tacmag_lua_app_destroy(tacmag_lua_app_t *app)
{
    if (!app)
        return;
    /* Restaurar el HAL original: si no, el maestro seguiría
     * llamando a callbacks con ctx liberado tras destruir la app
     * (p. ej. al sustituirla por una actualización). */
    if (app->master && app->master->hal.ctx == app) {
        app->master->display_enabled=false;
        app->master->display_phase=0;
        app->master->hal = app->hal;
    }
    if (app->lua)
        lua_close(app->lua);
    free(app);
}

bool tacmag_lua_app_load(tacmag_lua_app_t *app, const char *name,
                         const char *code, size_t len,
                         char *errbuf, size_t errbuf_len)
{
    int status;
    bool exceeded;
    if (errbuf && errbuf_len)
        errbuf[0] = '\0';
    if (!app || !code || len > TACMAG_LUA_MAX_SCRIPT_BYTES) {
        if (errbuf && errbuf_len)
            snprintf(errbuf, errbuf_len,
                     "tacmag: script ausente o mayor de %u bytes",
                     TACMAG_LUA_MAX_SCRIPT_BYTES);
        return false;
    }
    /* Modo "t": solo texto fuente, nunca bytecode. */
    status = luaL_loadbufferx(app->lua, code, len,
                              name ? name : "app", "t");
    if (status == LUA_OK) {
        begin_event(app, app->limits.load_instruction_budget);
        status = lua_pcall(app->lua, 0, 0, 0);
        exceeded = end_event(app, true);
        (void)exceeded;
    }
    if (status != LUA_OK) {
        const char *msg = lua_tostring(app->lua, -1);
        if (!msg)
            msg = "tacmag: error Lua sin mensaje al cargar";
        if (errbuf && errbuf_len)
            snprintf(errbuf, errbuf_len, "%s", msg);
        log_capped(app, msg, strlen(msg));
        lua_pop(app->lua, 1);
        return false;
    }
    return true;
}

void tacmag_lua_app_tick(tacmag_lua_app_t *app, uint32_t now_ms)
{
    /* Foto de vencidos: un handler que registra after(0) no debe
     * disparar dentro de este mismo tick (cadena infinita). */
    struct { unsigned idx; int ref; bool repeat; } due[TACMAG_LUA_MAX_TIMERS];
    unsigned i, ndue = 0;
    uint32_t tick_budget = app->limits.event_instruction_budget * 2u;
    uint32_t tick_used = 0;
    if (!app)
        return;
    check_long_touches(app, now_ms);
    for (i = 0; i < TACMAG_LUA_MAX_TIMERS; i++) {
        if (!app->timers[i].used)
            continue;
        /* Comparación con signo: correcta tras el wrap de 2^32
         * mientras el plazo sea < 2^31 ms (tope: 7 días). */
        if ((int32_t)(now_ms - app->timers[i].next_ms) < 0)
            continue;
        due[ndue].idx = i;
        due[ndue].ref = app->timers[i].ref;
        due[ndue].repeat = app->timers[i].repeat;
        ndue++;
        if (app->timers[i].repeat) {
            /* Avanzar desde lo programado (sin deriva), pero si
             * el retraso supera un periodo, saltar los perdidos:
             * un solo disparo, no una ráfaga de recuperación. */
            uint32_t next = app->timers[i].next_ms +
                            app->timers[i].period_ms;
            if ((int32_t)(now_ms - next) >= 0)
                next = now_ms + app->timers[i].period_ms;
            app->timers[i].next_ms = next;
        } else {
            app->timers[i].used = false; /* hueco reutilizable ya */
        }
    }
    for (i = 0; i < ndue; i++) {
        unsigned idx = due[i].idx;
        int result;
        if (tick_used >= tick_budget) {
            /* Presupuesto agregado del tick agotado: aplazar el
             * resto al siguiente tick en vez de bloquear el
             * bucle principal con 16 handlers pesados seguidos. */
            if (app->timers[idx].ref == due[i].ref) {
                if (due[i].repeat) {
                    if (app->timers[idx].used)
                        app->timers[idx].next_ms = now_ms;
                } else if (!app->timers[idx].used) {
                    app->timers[idx].used = true;
                    app->timers[idx].next_ms = now_ms;
                }
            }
            continue;
        }
        result = call_ref(app, due[i].ref, 0);
        tick_used += app->last_event_instructions;
        if (!due[i].repeat) {
            /* Liberar la referencia si el hueco no se reutilizó. */
            if (app->timers[idx].ref == due[i].ref &&
                !app->timers[idx].used) {
                luaL_unref(app->lua, LUA_REGISTRYINDEX, due[i].ref);
                app->timers[idx].ref = LUA_NOREF;
            }
        } else if (app->timers[idx].ref == due[i].ref &&
                   app->timers[idx].used) {
            if (result == 2) {
                if (++app->timers[idx].strikes >= STRIKE_LIMIT) {
                    luaL_unref(app->lua, LUA_REGISTRYINDEX, due[i].ref);
                    app->timers[idx].ref = LUA_NOREF;
                    app->timers[idx].used = false;
                    {
                        const char *msg =
                            "tacmag: temporizador desactivado tras "
                            "presupuestos agotados";
                        log_capped(app, msg, strlen(msg));
                    }
                }
            } else {
                app->timers[idx].strikes = 0;
            }
        }
    }
}

void tacmag_lua_app_stats(const tacmag_lua_app_t *app,
                          tacmag_lua_stats_t *out)
{
    unsigned i;
    memset(out, 0, sizeof(*out));
    if (!app)
        return;
    out->memory_used = app->mem_used;
    out->memory_peak = app->mem_peak;
    out->memory_limit = app->limits.memory_limit_bytes;
    out->alloc_denied = app->alloc_denied;
    out->budget_exceeded = app->budget_exceeded;
    out->handler_errors = app->handler_errors;
    out->dropped_events = app->dropped_events;
    out->orders_dropped = app->orders_dropped;
    out->logs_dropped = app->logs_dropped;
    out->last_event_instructions = app->last_event_instructions;
    out->max_event_instructions = app->max_event_instructions;
    for (i = 0; i < TACMAG_LUA_MAX_TIMERS; i++)
        if (app->timers[i].used)
            out->timers_active++;
}

#endif /* TACMAG_WITH_LUA */
