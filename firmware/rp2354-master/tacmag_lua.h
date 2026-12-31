/*
 * TacMag — binding Lua del maestro (API `tacmag`) con sandbox.
 *
 * Solo se compila con -DTACMAG_WITH_LUA y los headers de Lua 5.4
 * en el include path (en el RP2354 vienen vendorizados en
 * tools/lua; en escritorio, de la misma copia). Sin ese define
 * este header no declara nada y tacmag_lua.c queda vacío: así el
 * resto del firmware maestro se puede probar sin intérprete.
 *
 * Sandbox (implementado en tacmag_lua.c, validado en host-lua):
 *  - librerías base/table/string/math, sin os/io/debug/package/
 *    coroutine; de la base se retiran load/loadfile/dofile (el
 *    bytecode de Lua no es seguro frente a código no confiable),
 *    collectgarbage, y print se redirige al log con tope;
 *  - memoria Lua con tope duro vía allocator propio;
 *  - presupuesto de instrucciones por evento (carga, toque,
 *    forma, capacidad, temporizador) vía hook de conteo: una app
 *    en bucle infinito es interrumpida y el maestro sigue vivo;
 *  - temporizadores y órdenes de luz/log con límites de cantidad
 *    y ritmo; handlers que agotan el presupuesto 3 veces seguidas
 *    se desactivan;
 *  - capacidades (batería/sonido/radio) solo si el manifiesto de
 *    la app las declara (ver tacmag_app_package.h).
 */
#ifndef TACMAG_LUA_H
#define TACMAG_LUA_H

#ifdef TACMAG_WITH_LUA

#include <stddef.h>

#include "lua.h"
#include "tacmag_master.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Límites por defecto. Justificación (docs/historia/validacion-maestro.md):
 * el RP2350 tiene 520 KB de SRAM y el firmware estático ronda
 * 25 KB; 192 KB para Lua deja más de la mitad libre para pila,
 * USB y buffers sin estrangular apps razonables (los ejemplos
 * usan <25 KB). El presupuesto por evento manda el bucle
 * principal: mientras un handler corre no se drenan los FIFO
 * PIO de los enlaces (8 bytes a 19200 baudios ~ 4 ms), así que
 * 20k instrucciones (~unos ms estimados en el Cortex-M33, a
 * medir en placa) es el compromiso: 60x lo que usan los
 * ejemplos y de sobra para renderizar 128 píxeles; quien
 * necesite más cálculo debe trocearlo entre temporizadores.
 * La carga inicial puede construir tablas y no compite con el
 * enlace, así que tiene presupuesto mayor. */
#define TACMAG_LUA_DEFAULT_MEMORY_LIMIT   (192u * 1024u)
#define TACMAG_LUA_DEFAULT_EVENT_BUDGET   20000u
#define TACMAG_LUA_DEFAULT_LOAD_BUDGET    200000u
#define TACMAG_LUA_MAX_TIMERS             16u
#define TACMAG_LUA_DEFAULT_MIN_EVERY_MS   10u
#define TACMAG_LUA_MAX_TIMER_MS           (7u * 24u * 3600u * 1000u)
#define TACMAG_LUA_MAX_SCRIPT_BYTES       (64u * 1024u)
#define TACMAG_LUA_MAX_LOG_CHARS          240u
/* Toque largo: on_long_touch dispara una vez por pulsación cuando
 * el dedo lleva este tiempo sin soltar (derivado en el maestro).
 * Solo dispara cuando el propio esclavo confirma haber alcanzado
 * el umbral: repite el TOUCH pulsado cada TACMAG_TOUCH_REPEAT_MS
 * (200 ms) con la duración ya pulsada, y el maestro exige una
 * confirmación >=600 ms además de fresca (<350 ms). La frescura
 * sola no basta: retirar a los 401 ms dejaba un refresco de
 * 400 ms que a los 600 ms aún parecía fresco y borraba el dibujo.
 * Retirar el píxel corta la repetición al quedarse sin energía,
 * mucho antes de que el timeout de vecino (3,5 s) lo note. */
#define TACMAG_LUA_LONG_TOUCH_MS          600u
#define TACMAG_LUA_TOUCH_FRESH_MS         350u

/* Capacidades que una app puede declarar en su manifiesto. */
enum {
    TACMAG_APP_CAP_BATTERY = 1u << 0,
    TACMAG_APP_CAP_SOUND   = 1u << 1,
    TACMAG_APP_CAP_RADIO   = 1u << 2,
    TACMAG_APP_CAP_PRESENCE = 1u << 3,
    TACMAG_APP_CAP_ALL     = 0xfu
};

typedef struct {
    size_t   memory_limit_bytes;   /* 0 = defecto */
    uint32_t event_instruction_budget; /* 0 = defecto */
    uint32_t load_instruction_budget;  /* 0 = defecto */
    uint8_t  max_timers;           /* 0 = TACMAG_LUA_MAX_TIMERS */
    uint32_t min_every_ms;         /* 0 = defecto */
} tacmag_lua_limits_t;

typedef struct {
    size_t   memory_used;
    size_t   memory_peak;
    size_t   memory_limit;
    uint32_t alloc_denied;         /* asignaciones rechazadas por el tope */
    uint32_t budget_exceeded;      /* eventos interrumpidos por presupuesto */
    uint32_t handler_errors;       /* errores Lua en handlers/timers */
    uint32_t dropped_events;       /* eventos sin entregar (sin reserva) */
    uint32_t orders_dropped;       /* órdenes de luz por encima del ritmo */
    uint32_t logs_dropped;
    uint32_t last_event_instructions; /* aproximado (granularidad hook) */
    uint32_t max_event_instructions;
    uint8_t  timers_active;
} tacmag_lua_stats_t;

typedef struct {
    tacmag_master_t *master;
    tacmag_master_hal_t hal; /* HAL original, con su propio ctx */
    lua_State *lua;
    tacmag_lua_limits_t limits;
    uint16_t granted_capabilities;
    int touch_ref;       /* LUA_NOREF si la app no registró handler */
    int release_ref;
    int long_touch_ref;
    int shape_ref;
    int capability_ref;
    int motion_ref;
    uint8_t touch_strikes, release_strikes, long_touch_strikes;
    uint8_t shape_strikes, capability_strikes, motion_strikes;
    /* Dedos actualmente pulsados: para duración al soltar y para
     * derivar el toque largo en tick sin esperar a soltar. */
    struct {
        uint32_t id;         /* 0 = hueco libre */
        uint32_t start_ms;
        uint32_t last_refresh_ms; /* último TOUCH repetido del esclavo */
        int16_t x, y;        /* celda al pulsar: para sintetizar el
                              * soltar si el píxel desaparece */
        bool long_fired;
    } pressed[TACMAG_MASTER_MAX_NODES];
    /* Temporizadores every/after: lista simple revisada en tick.
     * repeat distingue every de after (period_ms=0 ya no es
     * centinela: every(0) es error, no un after encubierto). */
    struct {
        int ref;
        uint32_t period_ms;
        uint32_t next_ms;
        bool used;
        bool repeat;
        uint8_t strikes;
    } timers[TACMAG_LUA_MAX_TIMERS];
    /* Estado del sandbox (allocator + hook + ritmo). */
    size_t mem_used, mem_peak;
    uint32_t alloc_denied, budget_exceeded, handler_errors;
    uint32_t dropped_events, orders_dropped, logs_dropped;
    int32_t budget_remaining;   /* <0 = presupuesto agotado */
    uint32_t budget_total;
    uint32_t last_event_instructions, max_event_instructions;
    uint32_t order_tokens;      /* cubo de órdenes de luz */
    uint32_t order_last_refill_ms;
    uint32_t logs_this_event;
} tacmag_lua_app_t;

/* Crea el estado Lua en sandbox, registra la tabla global
 * `tacmag` y deja los callbacks del maestro apuntando a esta
 * app. Devuelve NULL si no hay memoria (o el límite es tan bajo
 * que ni el intérprete cabe). La app se carga con
 * tacmag_lua_app_load, nunca con lua_pcall directo: así la carga
 * también va con presupuesto y solo acepta texto fuente. */
tacmag_lua_app_t *tacmag_lua_app_create(tacmag_master_t *master);
tacmag_lua_app_t *tacmag_lua_app_create_with_limits(
    tacmag_master_t *master, const tacmag_lua_limits_t *limits);
void tacmag_lua_app_destroy(tacmag_lua_app_t *app);

/* Permisos del manifiesto; llamar antes de cargar. Por defecto
 * se concede todo (app de fábrica / ejemplos). */
void tacmag_lua_app_set_capabilities(tacmag_lua_app_t *app,
                                     uint16_t capabilities);

/* Carga y ejecuta el script (solo texto, sin bytecode) con el
 * presupuesto de carga. Devuelve false y deja el mensaje en
 * errbuf (si no es NULL) ante error de sintaxis, de ejecución,
 * de memoria o de presupuesto. Ojo: si el script falla a mitad,
 * pueden quedar handlers registrados; quien instala apps debe
 * descartar esta app y recargar la anterior (ver host-lua). */
bool tacmag_lua_app_load(tacmag_lua_app_t *app, const char *name,
                         const char *code, size_t len,
                         char *errbuf, size_t errbuf_len);

/* Dispara temporizadores vencidos; llamar desde el bucle principal
 * tras tacmag_master_tick. Los toques/forma llegan por callback.
 * Seguro ante el wrap de 32 bits de now_ms (comparación con
 * signo) y ante saltos largos: un every atrasado dispara una
 * sola vez, no en ráfaga de recuperación. */
void tacmag_lua_app_tick(tacmag_lua_app_t *app, uint32_t now_ms);

void tacmag_lua_app_stats(const tacmag_lua_app_t *app,
                          tacmag_lua_stats_t *out);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_WITH_LUA */
#endif /* TACMAG_LUA_H */
