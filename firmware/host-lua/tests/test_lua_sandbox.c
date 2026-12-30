/*
 * Tests de validación del maestro/Lua: sandbox (memoria,
 * instrucciones, errores, app maliciosa), temporizadores y reloj
 * a largo plazo, capacidades batería/sonido/radio de principio a
 * fin, y paquete/instalación/actualización por USB simulada con
 * persistencia. Complementa test_lua_host.c (ejemplos reales).
 * Ejecutar desde firmware/host-lua (make test).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tacmag_lua_host.h"

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { \
    printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    failures++; } } while (0)
#define CHECK_LOG(host, text) \
    CHECK(strstr((host).log_history, (text)) != NULL)

#define MASTER 100u
static uint32_t id_at(int x, int y) { return 1000u + (uint32_t)(y * 32 + x); }

static void grid(tacmag_lua_host_t *host, int w, int h, int mx, int my)
{
    int x, y;
    tacmag_lua_host_init(host);
    CHECK(tacmag_lua_host_add_master(host, mx, my, MASTER));
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            if (!(x == mx && y == my))
                CHECK(tacmag_lua_host_add_slave(host, x, y, id_at(x, y)));
    tacmag_lua_host_step(host, 1600);
}

static tacmag_lua_stats_t stats(tacmag_lua_host_t *host)
{
    tacmag_lua_stats_t out;
    tacmag_lua_app_stats(host->app, &out);
    return out;
}

static size_t build_pkg(const char *id, unsigned major, unsigned minor,
                        uint16_t caps, const char *code,
                        uint8_t *out, size_t cap)
{
    tacmag_app_manifest_t manifest;
    size_t len = 0;
    memset(&manifest, 0, sizeof(manifest));
    snprintf(manifest.id, sizeof(manifest.id), "%s", id);
    snprintf(manifest.name, sizeof(manifest.name), "App %s", id);
    manifest.version[0] = (uint16_t)major;
    manifest.version[1] = (uint16_t)minor;
    manifest.version[2] = 0;
    manifest.api = TACMAG_APP_API_VERSION;
    manifest.capabilities = caps;
    snprintf(manifest.entry, sizeof(manifest.entry), "main.lua");
    CHECK(tacmag_app_package_build(&manifest, code, strlen(code),
                                   out, cap, &len) == TACMAG_PKG_OK);
    return len;
}

/* Paquete artesanal con manifiesto arbitrario (para casos que
 * build rechaza antes de empaquetar). */
static size_t craft_pkg(const char *manifest_text, const char *payload,
                        uint8_t *out, size_t cap)
{
    static uint8_t joined[8192];
    char hash[65];
    size_t mlen = strlen(manifest_text), plen = strlen(payload);
    int header;
    memcpy(joined, manifest_text, mlen);
    memcpy(joined + mlen, payload, plen);
    tacmag_sha256_hex(joined, mlen + plen, hash);
    header = snprintf((char *)out, cap,
                      "TACMAG-APP 1\nmanifest-length: %u\n"
                      "payload-length: %u\nsha256: %s\n\n",
                      (unsigned)mlen, (unsigned)plen, hash);
    memcpy(out + header, joined, mlen + plen);
    return (size_t)header + mlen + plen;
}

/* --- SHA-256 y paquete ------------------------------------------ */

static void test_package(void)
{
    static uint8_t pkg[TACMAG_APP_MAX_PACKAGE];
    static uint8_t copy[TACMAG_APP_MAX_PACKAGE];
    char hex[65];
    tacmag_app_manifest_t manifest;
    const uint8_t *payload;
    size_t payload_len, len;
    const char *code = "tacmag.log('hola')\n";

    /* Vectores conocidos FIPS 180-4. */
    tacmag_sha256_hex((const uint8_t *)"", 0, hex);
    CHECK(strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca"
                      "495991b7852b855") == 0);
    tacmag_sha256_hex((const uint8_t *)"abc", 3, hex);
    CHECK(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb"
                      "410ff61f20015ad") == 0);
    tacmag_sha256_hex((const uint8_t *)
                      "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnom"
                      "nopnopq", 56, hex);
    CHECK(strcmp(hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167"
                      "f6ecedd419db06c1") == 0);

    len = build_pkg("mi-app", 1, 2,
                    TACMAG_PKG_CAP_SOUND | TACMAG_PKG_CAP_BATTERY,
                    code, pkg, sizeof(pkg));
    CHECK(tacmag_app_package_parse(pkg, len, &manifest, &payload,
                                   &payload_len) == TACMAG_PKG_OK);
    CHECK(strcmp(manifest.id, "mi-app") == 0);
    CHECK(manifest.version[0] == 1 && manifest.version[1] == 2);
    CHECK(manifest.capabilities ==
          (TACMAG_PKG_CAP_SOUND | TACMAG_PKG_CAP_BATTERY));
    CHECK(payload_len == strlen(code) &&
          memcmp(payload, code, payload_len) == 0);

    /* Corrupción en payload, manifiesto y hash: rechazo. */
    memcpy(copy, pkg, len); copy[len - 1] ^= 0xFF;
    CHECK(tacmag_app_package_parse(copy, len, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_HASH);
    memcpy(copy, pkg, len); copy[len - strlen(code) - 2] ^= 0xFF;
    CHECK(tacmag_app_package_parse(copy, len, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_HASH);
    /* Truncado y con cola extra: formato. */
    CHECK(tacmag_app_package_parse(pkg, len - 1, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_FORMAT);
    memcpy(copy, pkg, len); copy[len] = 'x';
    CHECK(tacmag_app_package_parse(copy, len + 1, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_FORMAT);
    CHECK(tacmag_app_package_parse(pkg, 10, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_FORMAT);

    /* Manifiestos inválidos con hash correcto. */
    len = craft_pkg("id=x\nversion=1.0.0\napi=1\nentry=main.lua\n"
                    "sorpresa=1\n", code, pkg, sizeof(pkg));
    CHECK(tacmag_app_package_parse(pkg, len, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_MANIFEST); /* clave desconocida */
    len = craft_pkg("id=x\nid=y\nversion=1.0.0\napi=1\nentry=main.lua\n",
                    code, pkg, sizeof(pkg));
    CHECK(tacmag_app_package_parse(pkg, len, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_MANIFEST); /* duplicada */
    len = craft_pkg("id=x\napi=1\nentry=main.lua\n",
                    code, pkg, sizeof(pkg));
    CHECK(tacmag_app_package_parse(pkg, len, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_MANIFEST); /* falta version */
    len = craft_pkg("id=../etc\nversion=1.0.0\napi=1\nentry=main.lua\n",
                    code, pkg, sizeof(pkg));
    CHECK(tacmag_app_package_parse(pkg, len, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_MANIFEST); /* id no slug */
    len = craft_pkg("id=x\nversion=1.0\napi=1\nentry=main.lua\n",
                    code, pkg, sizeof(pkg));
    CHECK(tacmag_app_package_parse(pkg, len, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_MANIFEST); /* versión incompleta */
    len = craft_pkg("id=x\nversion=1.0.0\napi=1\nentry=../fuera.lua\n",
                    code, pkg, sizeof(pkg));
    CHECK(tacmag_app_package_parse(pkg, len, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_MANIFEST); /* entry fuera de v1 */
    len = craft_pkg("id=x\nversion=1.0.0\napi=1\nentry=main.lua\n"
                    "capabilities=laser\n", code, pkg, sizeof(pkg));
    CHECK(tacmag_app_package_parse(pkg, len, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_MANIFEST); /* capacidad desconocida */
    len = craft_pkg("id=x\nversion=1.0.0\napi=99\nentry=main.lua\n",
                    code, pkg, sizeof(pkg));
    CHECK(tacmag_app_package_parse(pkg, len, &manifest, NULL, NULL) ==
          TACMAG_PKG_ERR_API);

    {
        uint16_t a[3] = {1, 2, 0}, b[3] = {1, 10, 0}, c[3] = {1, 2, 0};
        CHECK(tacmag_app_version_compare(a, b) < 0);
        CHECK(tacmag_app_version_compare(b, a) > 0);
        CHECK(tacmag_app_version_compare(a, c) == 0);
    }
}

/* --- Sandbox: superficie y errores ------------------------------- */

static void test_sandbox_surface(void)
{
    tacmag_lua_host_t host;
    grid(&host, 1, 1, 0, 0);
    CHECK(tacmag_lua_host_load_string(&host, "sandbox",
        "assert(os == nil and io == nil and debug == nil)\n"
        "assert(package == nil and coroutine == nil and require == nil)\n"
        "assert(load == nil and loadfile == nil and dofile == nil)\n"
        "assert(collectgarbage == nil and string.dump == nil)\n"
        "assert(getmetatable('') == false)\n"
        "assert(type(tacmag) == 'table' and type(print) == 'function')\n"
        "print('desde-print', 42)\n"
        "warn('desde-warn')\n"));
    CHECK_LOG(host, "desde-print 42");
    CHECK_LOG(host, "desde-warn");

    /* Bytecode rechazado (modo texto): cabecera \x1bLua. */
    CHECK(!tacmag_lua_host_load_string(&host, "bytecode",
                                       "\x1b" "Lua\x54\x00basura"));
    /* Errores de sintaxis y de ejecución al cargar. */
    CHECK(!tacmag_lua_host_load_string(&host, "roto", "esto no es lua ("));
    CHECK(!tacmag_lua_host_load_string(&host, "error-carga",
                                       "error('boom-carga')"));
    CHECK_LOG(host, "boom-carga");
    /* Y el maestro sigue cargando apps buenas después. */
    CHECK(tacmag_lua_host_load_string(&host, "buena",
                                      "tacmag.log('sigo-viva')"));
    CHECK_LOG(host, "sigo-viva");

    /* Argumentos hostiles que antes se colaban. */
    CHECK(tacmag_lua_host_load_string(&host, "args",
        "local p = tacmag.pixels()[1]\n"
        "assert(not pcall(tacmag.light, p, '#-12345'))\n"
        "assert(not pcall(tacmag.light, p, '# 12345'))\n"
        "assert(not pcall(tacmag.blink, p, '#ffffff', 70000))\n"
        "assert(not pcall(tacmag.every, 0, function() end))\n"
        "assert(not pcall(tacmag.every, 9, function() end))\n"
        "assert(not pcall(tacmag.after, -1, function() end))\n"
        "assert(not pcall(tacmag.after, 99999999999, function() end))\n"
        "assert(pcall(tacmag.every, 10, function() end))\n"
        "assert(tacmag.light(p, '#ffffff', 0/0)) -- NaN no rompe\n"
        "tacmag.log('args-ok')\n"));
    CHECK_LOG(host, "args-ok");
    tacmag_lua_host_destroy(&host);
}

static void test_handler_errors(void)
{
    tacmag_lua_host_t host;
    grid(&host, 1, 1, 0, 0);
    /* error con tabla y sin mensaje: log seguro, handler sigue. */
    CHECK(tacmag_lua_host_load_string(&host, "errores",
        "local n = 0\n"
        "tacmag.on_touch(function()\n"
        "  n = n + 1\n"
        "  if n == 1 then error({codigo = 7}) end\n"
        "  if n == 2 then error() end\n"
        "  tacmag.log('toque-' .. n)\n"
        "end)\n"));
    tacmag_lua_host_touch(&host, MASTER);
    tacmag_lua_host_touch(&host, MASTER);
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "error Lua sin mensaje");
    CHECK_LOG(host, "toque-3");
    CHECK(stats(&host).handler_errors == 2);
    tacmag_lua_host_destroy(&host);
}

/* --- Memoria ------------------------------------------------------ */

static void test_memory(void)
{
    tacmag_lua_host_t host;
    tacmag_lua_stats_t st;
    grid(&host, 1, 1, 0, 0);

    /* Tabla gigante al cargar: error de memoria, no cuelgue. */
    CHECK(!tacmag_lua_host_load_string(&host, "gigante",
        "local t = {}\n"
        "while true do t[#t + 1] = string.rep('x', 1024) end\n"));
    st = stats(&host);
    CHECK(st.alloc_denied > 0);
    CHECK(st.memory_peak <= st.memory_limit);
    printf("  memoria: pico tabla gigante %u/%u bytes\n",
           (unsigned)st.memory_peak, (unsigned)st.memory_limit);

    /* string.rep enorme capturado por la propia app: sigue viva. */
    CHECK(tacmag_lua_host_load_string(&host, "rep",
        "local ok = pcall(string.rep, 'x', 100000000)\n"
        "assert(not ok)\n"
        "local ok2 = pcall(string.format, '%100000000d', 1)\n"
        "assert(not ok2)\n"
        "tacmag.log('rep-ok')\n"));
    CHECK_LOG(host, "rep-ok");

    /* Gigante sin capturar en un handler: error y recuperación. */
    CHECK(tacmag_lua_host_load_string(&host, "gigante-handler",
        "local n = 0\n"
        "tacmag.on_touch(function()\n"
        "  n = n + 1\n"
        "  if n == 1 then\n"
        "    local t = {}\n"
        "    while true do t[#t + 1] = string.rep('y', 2048) end\n"
        "  end\n"
        "  tacmag.log('recuperado-' .. n)\n"
        "end)\n"));
    tacmag_lua_host_touch(&host, MASTER);
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "recuperado-2");

    /* Memoria retenida casi al tope: el evento se descarta con
     * cuenta, y al liberarla (temporizador) vuelve solo. */
    CHECK(!tacmag_lua_host_load_string(&host, "retenida",
        "tacmag.on_touch(function() tacmag.log('toque-ok') end)\n"
        "tacmag.after(100, function()\n"
        "  t = nil\n"
        "  tacmag.log('liberada')\n"
        "end)\n"
        "t = {}\n"
        "while true do t[#t + 1] = string.rep('z', 1024) end\n"));
    tacmag_lua_host_touch(&host, MASTER);
    CHECK(stats(&host).dropped_events >= 1);
    CHECK(strstr(host.log_history, "toque-ok") == NULL);
    tacmag_lua_host_step(&host, 150);
    CHECK_LOG(host, "liberada");
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "toque-ok");
    tacmag_lua_host_destroy(&host);
}

/* --- Instrucciones ------------------------------------------------- */

static void test_instructions(void)
{
    tacmag_lua_host_t host;
    tacmag_lua_limits_t limits;
    grid(&host, 1, 1, 0, 0);

    /* Bucle infinito al cargar: presupuesto de carga lo corta. */
    CHECK(!tacmag_lua_host_load_string(&host, "infinito-carga",
                                       "while true do end"));
    CHECK(stats(&host).budget_exceeded >= 1);
    CHECK_LOG(host, "presupuesto de instrucciones");

    /* Bucle infinito en handler + desactivación tras 3 strikes. */
    CHECK(tacmag_lua_host_load_string(&host, "infinito-handler",
        "tacmag.on_touch(function() while true do end end)\n"
        "tacmag.every(50, function() tacmag.log('tick-vivo') end)\n"));
    tacmag_lua_host_touch(&host, MASTER);
    tacmag_lua_host_step(&host, 60); /* el timer sigue vivo */
    CHECK_LOG(host, "tick-vivo");
    tacmag_lua_host_touch(&host, MASTER);
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "desactivado");
    {
        uint32_t exceeded = stats(&host).budget_exceeded;
        tacmag_lua_host_touch(&host, MASTER); /* ya sin handler */
        CHECK(stats(&host).budget_exceeded == exceeded);
    }

    /* Escape con pcall: capturar el error y seguir en bucle. */
    CHECK(tacmag_lua_host_load_string(&host, "escape-pcall",
        "tacmag.on_touch(function()\n"
        "  while true do\n"
        "    pcall(function() while true do end end)\n"
        "  end\n"
        "end)\n"
        "tacmag.after(30, function() tacmag.log('tras-escape') end)\n"));
    tacmag_lua_host_touch(&host, MASTER); /* debe volver */
    tacmag_lua_host_step(&host, 40);
    CHECK_LOG(host, "tras-escape");

    /* Recursión profunda: error Lua, no desborde de pila C. */
    CHECK(tacmag_lua_host_load_string(&host, "recursion",
        "local function f() return f() + 1 end\n"
        "tacmag.on_touch(function()\n"
        "  local ok = pcall(f)\n"
        "  tacmag.log('recursion-' .. tostring(ok))\n"
        "end)\n"));
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "recursion-false");

    /* Trabajo legítimo bajo el presupuesto. */
    CHECK(tacmag_lua_host_load_string(&host, "calculo",
        "tacmag.on_touch(function()\n"
        "  local s = 0\n"
        "  for i = 1, 5000 do s = s + i end\n"
        "  tacmag.log('suma-' .. s)\n"
        "end)\n"));
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "suma-12502500");
    printf("  instrucciones: evento de cálculo ~%u\n",
           (unsigned)stats(&host).last_event_instructions);

    /* Límites a medida más estrictos también se imponen. */
    memset(&limits, 0, sizeof(limits));
    limits.memory_limit_bytes = 64u * 1024u;
    limits.event_instruction_budget = 5000;
    limits.max_timers = 2;
    tacmag_lua_host_set_limits(&host, &limits);
    CHECK(tacmag_lua_host_load_string(&host, "estricta",
        "tacmag.on_touch(function()\n"
        "  local s = 0\n"
        "  for i = 1, 100000 do s = s + i end\n"
        "  tacmag.log('no-deberia')\n"
        "end)\n"
        "tacmag.after(1000, function() end)\n"
        "tacmag.after(1000, function() end)\n"
        "assert(not pcall(tacmag.after, 1000, function() end))\n"));
    tacmag_lua_host_touch(&host, MASTER);
    CHECK(strstr(host.log_history, "no-deberia") == NULL);
    CHECK(stats(&host).budget_exceeded >= 1);
    CHECK(stats(&host).memory_limit == 64u * 1024u);
    tacmag_lua_host_set_limits(&host, NULL);
    tacmag_lua_host_destroy(&host);
}

/* --- Ritmo de órdenes y log --------------------------------------- */

static void test_flood(void)
{
    tacmag_lua_host_t host;
    int logs_before;
    grid(&host, 1, 1, 0, 0);
    CHECK(tacmag_lua_host_load_string(&host, "inundacion",
        "tacmag.on_touch(function()\n"
        "  local p = tacmag.pixels()[1]\n"
        "  for i = 1, 1000 do tacmag.light(p, '#ff0000') end\n"
        "  for i = 1, 100 do tacmag.log('spam') end\n"
        "end)\n"));
    logs_before = host.log_count;
    tacmag_lua_host_touch(&host, MASTER);
    CHECK(host.local_orders <= 512);
    CHECK(stats(&host).orders_dropped > 0);
    CHECK(host.log_count - logs_before <= 8);
    CHECK(stats(&host).logs_dropped > 0);
    /* Log larguísimo truncado a 240 caracteres. */
    CHECK(tacmag_lua_host_load_string(&host, "log-largo",
        "tacmag.log(string.rep('a', 5000))"));
    CHECK(strlen(host.last_log) <= TACMAG_LUA_MAX_LOG_CHARS);
    tacmag_lua_host_destroy(&host);
}

/* --- Temporizadores y reloj --------------------------------------- */

static void test_timers(void)
{
    tacmag_lua_host_t host;
    uint32_t t0;
    grid(&host, 1, 1, 0, 0);

    /* after una vez, every repetido. */
    CHECK(tacmag_lua_host_load_string(&host, "timers",
        "local n = 0\n"
        "tacmag.after(50, function() tacmag.log('after-50') end)\n"
        "tacmag.every(100, function()\n"
        "  n = n + 1\n"
        "  tacmag.log('every-' .. n)\n"
        "end)\n"));
    tacmag_lua_host_step(&host, 360);
    CHECK_LOG(host, "after-50");
    CHECK_LOG(host, "every-3");
    CHECK(strstr(host.log_history, "every-4") == NULL);
    CHECK(stats(&host).timers_active == 1);

    /* Tope de temporizadores: el 17º es error capturable. */
    CHECK(tacmag_lua_host_load_string(&host, "muchos-timers",
        "for i = 1, 16 do tacmag.after(10000, function() end) end\n"
        "assert(not pcall(tacmag.after, 10000, function() end))\n"
        "tacmag.log('tope-ok')\n"));
    CHECK_LOG(host, "tope-ok");
    CHECK(stats(&host).timers_active == 16);

    /* Largo plazo: after de 1 h y every de 1 min, saltando el
     * reloj del arnés sin simular cada ms. */
    CHECK(tacmag_lua_host_load_string(&host, "largo-plazo",
        "tacmag.after(3600000, function() tacmag.log('una-hora') end)\n"
        "local n = 0\n"
        "tacmag.every(60000, function()\n"
        "  n = n + 1\n"
        "  tacmag.log('minuto-' .. n)\n"
        "end)\n"));
    t0 = host.sim.now_ms;
    tacmag_lua_app_tick(host.app, t0 + 59999);
    CHECK(strstr(host.log_history, "minuto-") == NULL);
    tacmag_lua_app_tick(host.app, t0 + 60000);
    CHECK_LOG(host, "minuto-1");
    tacmag_lua_app_tick(host.app, t0 + 3599999);
    CHECK(strstr(host.log_history, "una-hora") == NULL);
    tacmag_lua_app_tick(host.app, t0 + 3600000);
    CHECK_LOG(host, "una-hora");

    /* Salto largo de un every: un disparo, sin ráfaga, y el
     * siguiente vence un periodo después del salto. */
    CHECK(tacmag_lua_host_load_string(&host, "salto",
        "local n = 0\n"
        "tacmag.every(1000, function()\n"
        "  n = n + 1\n"
        "  tacmag.log('salto-' .. n)\n"
        "end)\n"));
    t0 = host.sim.now_ms;
    tacmag_lua_app_tick(host.app, t0 + 10500);
    CHECK_LOG(host, "salto-1");
    CHECK(strstr(host.log_history, "salto-2") == NULL);
    tacmag_lua_app_tick(host.app, t0 + 11499);
    CHECK(strstr(host.log_history, "salto-2") == NULL);
    tacmag_lua_app_tick(host.app, t0 + 11500);
    CHECK_LOG(host, "salto-2");

    /* Wrap de 32 bits (~49,7 días): after cruzando el cero. */
    host.sim.now_ms = 0xFFFFFF00u;
    CHECK(tacmag_lua_host_load_string(&host, "wrap",
        "tacmag.after(1000, function() tacmag.log('tras-wrap') end)\n"));
    tacmag_lua_app_tick(host.app, 500u);  /* aún no: vence a 744 */
    CHECK(strstr(host.log_history, "tras-wrap") == NULL);
    tacmag_lua_app_tick(host.app, 800u);
    CHECK_LOG(host, "tras-wrap");
    host.sim.now_ms = 100000;

    /* Cadena after(0) que se re-registra: una vez por tick. */
    CHECK(tacmag_lua_host_load_string(&host, "cadena",
        "local n = 0\n"
        "local function paso()\n"
        "  n = n + 1\n"
        "  tacmag.log('paso-' .. n)\n"
        "  if n < 5 then tacmag.after(0, paso) end\n"
        "end\n"
        "tacmag.after(0, paso)\n"));
    tacmag_lua_host_step(&host, 10);
    CHECK_LOG(host, "paso-5");
    CHECK(strstr(host.log_history, "paso-6") == NULL);

    /* Timer que agota presupuesto: strikes y desactivación; el
     * vecino sigue disparando. */
    CHECK(tacmag_lua_host_load_string(&host, "timer-malo",
        "tacmag.every(50, function() while true do end end)\n"
        "tacmag.every(50, function() tacmag.log('vecino-vivo') end)\n"));
    tacmag_lua_host_step(&host, 60);
    tacmag_lua_host_step(&host, 60);
    tacmag_lua_host_step(&host, 60);
    CHECK_LOG(host, "temporizador desactivado");
    CHECK_LOG(host, "vecino-vivo");
    {
        uint32_t exceeded = stats(&host).budget_exceeded;
        tacmag_lua_host_step(&host, 200);
        CHECK(stats(&host).budget_exceeded == exceeded);
    }

    /* Presupuesto agregado por tick: 4 timers infinitos vencidos
     * a la vez no bloquean un solo tick; se reparten en dos. */
    CHECK(tacmag_lua_host_load_string(&host, "agregado",
        "for i = 1, 4 do\n"
        "  tacmag.after(10, function() while true do end end)\n"
        "end\n"));
    t0 = host.sim.now_ms;
    tacmag_lua_app_tick(host.app, t0 + 10);
    CHECK(stats(&host).budget_exceeded == 2);
    tacmag_lua_app_tick(host.app, t0 + 11);
    CHECK(stats(&host).budget_exceeded == 4);
    tacmag_lua_host_destroy(&host);
}

/* --- Capacidades batería/sonido/radio ------------------------------ */

static void test_capabilities(void)
{
    tacmag_lua_host_t host;
    static uint8_t pkg[TACMAG_APP_MAX_PACKAGE];
    size_t len;
    char err[256];
    grid(&host, 1, 1, 0, 0);
    CHECK(tacmag_lua_host_load_string(&host, "capacidades",
        "tacmag.on_capability(function(cap, present)\n"
        "  tacmag.log('cap ' .. cap .. ' ' .. tostring(present))\n"
        "end)\n"
        "tacmag.on_touch(function()\n"
        "  local level = tacmag.power.level()\n"
        "  tacmag.log('nivel-' .. (level and string.format('%.2f', level)"
        " or 'nil'))\n"
        "  tacmag.log('carga-' .. tostring(tacmag.power.charging()))\n"
        "  tacmag.log('sonido-' .. tostring(tacmag.sound.available())"
        " .. '-' .. tostring(tacmag.sound.note(440, 100, 0.5)))\n"
        "  tacmag.log('radio-' .. tostring(tacmag.radio.available())"
        " .. '-' .. tostring(tacmag.radio.send('hola')))\n"
        "  tacmag.light(tacmag.pixels()[1], '#ffffff', 1)\n"
        "end)\n"));

    /* Sin módulos: nil/false y la app sigue. */
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "nivel-nil");
    CHECK_LOG(host, "sonido-false-false");
    CHECK_LOG(host, "radio-false-false");
    CHECK(host.local_brightness == 255); /* USB: sin recorte */

    /* Llega batería al 80%: evento + nivel. */
    CHECK(tacmag_lua_host_inject_module(&host, 2001,
                                        TACMAG_NODE_ROLE_BATTERY, 80));
    CHECK_LOG(host, "cap battery true");
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "nivel-0.80");

    /* POWER actualiza el nivel; sin USB y nivel bajo, el límite
     * global recorta el brillo ordenado por Lua. */
    CHECK(tacmag_lua_host_inject_power(&host, 2001, 3700, 20));
    tacmag_lua_host_set_usb_powered(&host, false);
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "nivel-0.20");
    CHECK_LOG(host, "carga-false");
    CHECK(host.local_brightness == 170); /* 255 * 2/3, nivel < 25% */
    CHECK(tacmag_lua_host_inject_power(&host, 2001, 4100, 90));
    tacmag_lua_host_touch(&host, MASTER);
    CHECK(host.local_brightness == 255);
    tacmag_lua_host_set_usb_powered(&host, true);

    /* Sonido y radio aparecen; note/send siguen sin mensaje v0. */
    CHECK(tacmag_lua_host_inject_module(&host, 2002,
                                        TACMAG_NODE_ROLE_SOUND, 255));
    CHECK(tacmag_lua_host_inject_module(&host, 2003,
                                        TACMAG_NODE_ROLE_RADIO, 255));
    CHECK_LOG(host, "cap sound true");
    CHECK_LOG(host, "cap radio true");
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "sonido-true-false");
    CHECK_LOG(host, "radio-true-false");

    /* Los módulos dejan de anunciar: expiración a los 6 s y
     * eventos de desaparición; la app vuelve a nil/false. */
    tacmag_lua_host_step(&host, 6500);
    CHECK_LOG(host, "cap battery false");
    CHECK_LOG(host, "cap sound false");
    CHECK_LOG(host, "cap radio false");
    host.log_history[0] = '\0';
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "nivel-nil");
    CHECK_LOG(host, "sonido-false-false");
    tacmag_lua_host_destroy(&host);

    /* Permisos del manifiesto: sin declarar, ni evento ni nivel
     * aunque el módulo esté presente. */
    grid(&host, 1, 1, 0, 0);
    len = build_pkg("sin-permisos", 1, 0, 0,
        "tacmag.on_capability(function(cap, present)\n"
        "  tacmag.log('cap-no-deberia')\n"
        "end)\n"
        "tacmag.on_touch(function()\n"
        "  tacmag.log('nivel-' .. tostring(tacmag.power.level()))\n"
        "  tacmag.log('sonido-' .. tostring(tacmag.sound.available()))\n"
        "end)\n", pkg, sizeof(pkg));
    CHECK(tacmag_lua_host_load_package(&host, pkg, len, err, sizeof(err)));
    CHECK(tacmag_lua_host_inject_module(&host, 2001,
                                        TACMAG_NODE_ROLE_BATTERY, 80));
    CHECK(tacmag_lua_host_inject_module(&host, 2002,
                                        TACMAG_NODE_ROLE_SOUND, 255));
    tacmag_lua_host_touch(&host, MASTER);
    CHECK(strstr(host.log_history, "cap-no-deberia") == NULL);
    CHECK_LOG(host, "nivel-nil");
    CHECK_LOG(host, "sonido-false");
    tacmag_lua_host_destroy(&host);
}

/* --- Almacén, USB simulado e instalación --------------------------- */

static void test_store(void)
{
    static uint8_t pkg[TACMAG_APP_MAX_PACKAGE];
    static uint8_t pkg2[TACMAG_APP_MAX_PACKAGE];
    tacmag_app_store_t store;
    tacmag_store_entry_t entries[TACMAG_STORE_SLOTS];
    tacmag_pkg_status_t pkg_status;
    size_t len, len2;
    unsigned i;
    char id[32];

    CHECK(tacmag_app_store_init_memory(&store));
    len = build_pkg("app-a", 1, 0, 0, "tacmag.log('a1')",
                    pkg, sizeof(pkg));
    CHECK(tacmag_app_store_install(&store, pkg, len, false,
                                   &pkg_status) == TACMAG_STORE_OK);
    CHECK(tacmag_app_store_catalog(&store, entries,
                                   TACMAG_STORE_SLOTS) == 1);
    CHECK(strcmp(entries[0].manifest.id, "app-a") == 0 &&
          !entries[0].active);

    /* Corrupto: rechazado y catálogo intacto. */
    memcpy(pkg2, pkg, len);
    pkg2[len - 1] ^= 0xFF;
    CHECK(tacmag_app_store_install(&store, pkg2, len, false,
                                   &pkg_status) ==
          TACMAG_STORE_ERR_PACKAGE);
    CHECK(pkg_status == TACMAG_PKG_ERR_HASH);
    CHECK(tacmag_app_store_catalog(&store, entries,
                                   TACMAG_STORE_SLOTS) == 1);

    /* Actualización, downgrade rechazado y forzado. */
    len2 = build_pkg("app-a", 2, 0, 0, "tacmag.log('a2')",
                     pkg2, sizeof(pkg2));
    CHECK(tacmag_app_store_install(&store, pkg2, len2, false,
                                   NULL) == TACMAG_STORE_OK);
    CHECK(tacmag_app_store_install(&store, pkg, len, false,
                                   NULL) == TACMAG_STORE_ERR_DOWNGRADE);
    CHECK(tacmag_app_store_install(&store, pkg, len, true,
                                   NULL) == TACMAG_STORE_OK);
    CHECK(tacmag_app_store_find(&store, "app-a", &entries[0]) &&
          entries[0].manifest.version[0] == 1);

    /* Activa, quitar y errores. */
    CHECK(tacmag_app_store_set_active(&store, "app-a") ==
          TACMAG_STORE_OK);
    CHECK(tacmag_app_store_active_id(&store, id, sizeof(id)) &&
          strcmp(id, "app-a") == 0);
    CHECK(tacmag_app_store_set_active(&store, "no-existe") ==
          TACMAG_STORE_ERR_NOT_FOUND);
    CHECK(tacmag_app_store_remove(&store, "app-a") == TACMAG_STORE_OK);
    CHECK(!tacmag_app_store_active_id(&store, id, sizeof(id)));
    CHECK(tacmag_app_store_remove(&store, "app-a") ==
          TACMAG_STORE_ERR_NOT_FOUND);

    /* Catálogo lleno (7) pero actualizar sigue cabiendo. */
    for (i = 0; i < TACMAG_STORE_MAX_APPS; i++) {
        char app_id[16];
        snprintf(app_id, sizeof(app_id), "app-%u", i);
        len = build_pkg(app_id, 1, 0, 0, "tacmag.log('x')",
                        pkg, sizeof(pkg));
        CHECK(tacmag_app_store_install(&store, pkg, len, false,
                                       NULL) == TACMAG_STORE_OK);
    }
    len = build_pkg("app-extra", 1, 0, 0, "tacmag.log('x')",
                    pkg, sizeof(pkg));
    CHECK(tacmag_app_store_install(&store, pkg, len, false, NULL) ==
          TACMAG_STORE_ERR_FULL);
    len = build_pkg("app-0", 2, 0, 0, "tacmag.log('x2')",
                    pkg, sizeof(pkg));
    CHECK(tacmag_app_store_install(&store, pkg, len, false, NULL) ==
          TACMAG_STORE_OK);
    tacmag_app_store_close(&store);
}

static void test_usb_and_persistence(void)
{
    static uint8_t pkg[TACMAG_APP_MAX_PACKAGE];
    tacmag_app_store_t store;
    tacmag_pkg_status_t pkg_status;
    size_t len, offset;
    char id[32];
    const char *path = "/tmp/tacmag-test-store.bin";
    tacmag_lua_host_t host;
    char err[256];

    remove(path);
    CHECK(tacmag_app_store_init_file(&store, path));
    len = build_pkg("por-usb", 1, 0, 0,
        "tacmag.on_touch(function()\n"
        "  tacmag.light(tacmag.pixels()[1], '#00ff00')\n"
        "  tacmag.log('usb-viva')\n"
        "end)\n", pkg, sizeof(pkg));

    /* Recepción por trozos pequeños estilo CDC. */
    CHECK(tacmag_app_store_usb_begin(&store, len) == TACMAG_STORE_OK);
    CHECK(tacmag_app_store_usb_begin(&store, len) ==
          TACMAG_STORE_ERR_STATE); /* ya hay sesión */
    for (offset = 0; offset < len; offset += 7) {
        size_t chunk = len - offset > 7 ? 7 : len - offset;
        CHECK(tacmag_app_store_usb_feed(&store, pkg + offset, chunk) ==
              TACMAG_STORE_OK);
    }
    CHECK(tacmag_app_store_usb_commit(&store, false, &pkg_status,
                                      id, sizeof(id)) ==
          TACMAG_STORE_OK);
    CHECK(strcmp(id, "por-usb") == 0);
    CHECK(tacmag_app_store_set_active(&store, "por-usb") ==
          TACMAG_STORE_OK);

    /* Abortada e incompleta: nada se instala. */
    len = build_pkg("abortada", 1, 0, 0, "tacmag.log('no')",
                    pkg, sizeof(pkg));
    CHECK(tacmag_app_store_usb_begin(&store, len) == TACMAG_STORE_OK);
    CHECK(tacmag_app_store_usb_feed(&store, pkg, len / 2) ==
          TACMAG_STORE_OK);
    tacmag_app_store_usb_abort(&store);
    CHECK(tacmag_app_store_usb_commit(&store, false, NULL, NULL, 0) ==
          TACMAG_STORE_ERR_STATE);
    CHECK(tacmag_app_store_usb_begin(&store, len) == TACMAG_STORE_OK);
    CHECK(tacmag_app_store_usb_feed(&store, pkg, len / 2) ==
          TACMAG_STORE_OK);
    CHECK(tacmag_app_store_usb_commit(&store, false, NULL, NULL, 0) ==
          TACMAG_STORE_ERR_STATE);
    CHECK(!tacmag_app_store_find(&store, "abortada", NULL));

    /* Más bytes de los anunciados y tamaño absurdo. */
    CHECK(tacmag_app_store_usb_begin(&store, 10) == TACMAG_STORE_OK);
    CHECK(tacmag_app_store_usb_feed(&store, pkg, 11) ==
          TACMAG_STORE_ERR_STATE);
    CHECK(tacmag_app_store_usb_begin(&store,
                                     TACMAG_APP_MAX_PACKAGE + 1) ==
          TACMAG_STORE_ERR_PACKAGE);

    /* Trozo corrupto en tránsito: hash lo caza al commit. */
    pkg[len - 1] ^= 0xFF;
    CHECK(tacmag_app_store_usb_begin(&store, len) == TACMAG_STORE_OK);
    CHECK(tacmag_app_store_usb_feed(&store, pkg, len) ==
          TACMAG_STORE_OK);
    CHECK(tacmag_app_store_usb_commit(&store, false, &pkg_status,
                                      NULL, 0) ==
          TACMAG_STORE_ERR_PACKAGE);
    CHECK(pkg_status == TACMAG_PKG_ERR_HASH);
    CHECK(!tacmag_app_store_find(&store, "abortada", NULL));
    tacmag_app_store_close(&store);

    /* Persistencia: cerrar y reabrir = reinicio del maestro. */
    CHECK(tacmag_app_store_init_file(&store, path));
    CHECK(tacmag_app_store_active_id(&store, id, sizeof(id)) &&
          strcmp(id, "por-usb") == 0);
    grid(&host, 1, 1, 0, 0);
    CHECK(tacmag_lua_host_boot_from_store(&host, &store,
                                          err, sizeof(err)));
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "usb-viva");
    CHECK(host.local_g == 255);
    tacmag_lua_host_destroy(&host);

    /* Meta activa corrupta: manda el registro anterior. */
    len = build_pkg("segunda", 1, 0, 0, "tacmag.log('segunda')",
                    pkg, sizeof(pkg));
    CHECK(tacmag_app_store_install(&store, pkg, len, false, NULL) ==
          TACMAG_STORE_OK);
    CHECK(tacmag_app_store_set_active(&store, "segunda") ==
          TACMAG_STORE_OK);
    /* Generación par -> registro meta 0 (layout interno). */
    tacmag_app_store_test_corrupt(&store, 20);
    CHECK(tacmag_app_store_active_id(&store, id, sizeof(id)) &&
          strcmp(id, "por-usb") == 0);
    tacmag_app_store_close(&store);
    remove(path);
}

static void test_activate_rollback(void)
{
    static uint8_t pkg[TACMAG_APP_MAX_PACKAGE];
    tacmag_app_store_t store;
    tacmag_lua_host_t host;
    size_t len;
    char err[256], id[32];
    const char *good_v1 =
        "tacmag.on_touch(function() tacmag.log('v1') end)\n";
    const char *good_v2 =
        "tacmag.on_touch(function() tacmag.log('v2') end)\n";

    grid(&host, 1, 1, 0, 0);
    CHECK(tacmag_app_store_init_memory(&store));
    len = build_pkg("mi-app", 1, 0, 0, good_v1, pkg, sizeof(pkg));
    CHECK(tacmag_app_store_install(&store, pkg, len, false, NULL) ==
          TACMAG_STORE_OK);
    CHECK(tacmag_lua_host_activate_installed(&host, &store, "mi-app",
                                             err, sizeof(err)));
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "v1");

    /* Actualización rota (error al cargar): vuelta a v1 entera. */
    len = build_pkg("mi-app", 2, 0, 0, "error('v2-rota')",
                    pkg, sizeof(pkg));
    CHECK(!tacmag_lua_host_install_and_activate(&host, &store, pkg, len,
                                                false, err, sizeof(err)));
    CHECK(strstr(err, "v2-rota") != NULL);
    CHECK(tacmag_app_store_active_id(&store, id, sizeof(id)) &&
          strcmp(id, "mi-app") == 0);
    {
        tacmag_store_entry_t entry;
        CHECK(tacmag_app_store_find(&store, "mi-app", &entry) &&
              entry.manifest.version[0] == 1);
    }
    host.log_history[0] = '\0';
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "v1"); /* la app anterior sigue ejecutándose */

    /* Actualización que se cuelga al cargar: también rollback. */
    len = build_pkg("mi-app", 3, 0, 0, "while true do end",
                    pkg, sizeof(pkg));
    CHECK(!tacmag_lua_host_install_and_activate(&host, &store, pkg, len,
                                                false, err, sizeof(err)));
    host.log_history[0] = '\0';
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "v1");

    /* Actualización buena: pasa a v2... en versión 4. */
    len = build_pkg("mi-app", 4, 0, 0, good_v2, pkg, sizeof(pkg));
    CHECK(tacmag_lua_host_install_and_activate(&host, &store, pkg, len,
                                               false, err, sizeof(err)));
    host.log_history[0] = '\0';
    tacmag_lua_host_touch(&host, MASTER);
    CHECK_LOG(host, "v2");
    tacmag_app_store_close(&store);
    tacmag_lua_host_destroy(&host);
}

/* --- Medidas de los ejemplos (para justificar los límites) -------- */

static void test_example_budgets(void)
{
    tacmag_lua_host_t host;
    tacmag_lua_stats_t st;

    grid(&host, 1, 1, 0, 0);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/intellilamp.lua"));
    tacmag_lua_host_touch(&host, MASTER);
    st = stats(&host);
    printf("  intellilamp: memoria pico %u B, evento máx ~%u instr\n",
           (unsigned)st.memory_peak,
           (unsigned)st.max_event_instructions);
    CHECK(st.memory_peak < 64u * 1024u);
    tacmag_lua_host_destroy(&host);

    grid(&host, 3, 3, 1, 1);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/tres-en-raya.lua"));
    tacmag_lua_host_touch(&host, id_at(0, 0));
    tacmag_lua_host_step(&host, 80);
    st = stats(&host);
    printf("  tres-en-raya: memoria pico %u B, evento máx ~%u instr\n",
           (unsigned)st.memory_peak,
           (unsigned)st.max_event_instructions);
    CHECK(st.memory_peak < 64u * 1024u);
    CHECK(st.max_event_instructions < 50000u);
    tacmag_lua_host_destroy(&host);

    grid(&host, 11, 5, 0, 2);
    tacmag_lua_host_step(&host, 2000);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/letras.lua"));
    tacmag_lua_host_step(&host, 1000);
    st = stats(&host);
    printf("  letras 11x5: memoria pico %u B, evento máx ~%u instr\n",
           (unsigned)st.memory_peak,
           (unsigned)st.max_event_instructions);
    CHECK(st.memory_peak < 64u * 1024u);
    CHECK(st.max_event_instructions < 50000u);
    tacmag_lua_host_destroy(&host);
}

int main(void)
{
    test_package();
    test_sandbox_surface();
    test_handler_errors();
    test_memory();
    test_instructions();
    test_flood();
    test_timers();
    test_capabilities();
    test_store();
    test_usb_and_persistence();
    test_activate_rollback();
    test_example_budgets();
    printf("test_lua_sandbox: %d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
