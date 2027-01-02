/*
 * Tests host de punta a punta: ejemplos Lua reales
 * (simulator/lua (ejemplos .lua)) -> binding tacmag -> maestro portable ->
 * protocolo v0 -> esclavos virtuales del emulador de malla.
 * Ejecutar desde firmware/host-lua (make test).
 */
#include <stdio.h>
#include <string.h>

#include "tacmag_lua_host.h"

static int checks, failures;
#define CHECK(cond) do { checks++; if (!(cond)) { \
    printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    failures++; } } while (0)

#define MASTER 100u
static uint32_t id_at(int x, int y) { return 1000u + (uint32_t)(y * 32 + x); }

static void grid(tacmag_lua_host_t *host, int w, int h, int mx, int my)
{
    int x, y;
    tacmag_lua_host_init(host);
    /* Maestro primero: así el HELLO/HEARTBEAT de arranque de cada
     * esclavo ya tiene a quién llegar. */
    CHECK(tacmag_lua_host_add_master(host, mx, my, MASTER));
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            if (!(x == mx && y == my))
                CHECK(tacmag_lua_host_add_slave(host, x, y, id_at(x, y)));
    tacmag_lua_host_step(host, 1600); /* anuncio maestro + NEIGHBOR */
}

static void led(tacmag_lua_host_t *host, int x, int y,
                uint8_t *r, uint8_t *g, uint8_t *b)
{
    uint32_t id = (x == 1 && y == 1 && host->master_id == MASTER)
                      ? MASTER : id_at(x, y);
    /* En tres en raya el maestro está en el centro (1,1); en letras
     * no se usa este ayudante para su celda. */
    tacmag_lua_host_led(host, id, r, g, b);
}

/* Foto de encendidos en un rectángulo w x h (maestro en mx,my).
 * Las celdas sin píxel leen 0: en formas irregulares el hueco
 * simplemente no se enciende. */
static void snapshot(tacmag_lua_host_t *host, int w, int h,
                     int mx, int my, bool *snap)
{
    int x, y;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            uint8_t r, g, b;
            uint32_t id = (x == mx && y == my) ? MASTER : id_at(x, y);
            tacmag_lua_host_led(host, id, &r, &g, &b);
            snap[y * w + x] = g > 40;
        }
}

/* Celdas que no coinciden con el patrón de 5 filas puesto en
 * (ox,oy), con un hueco opcional (hx,hy; -1 si no hay) que debe
 * quedar apagado aunque el patrón lo pida encendido. */
static int pattern_mismatches(const bool *snap, int w, int h,
                              const char *const rows[5],
                              int ox, int oy, int hx, int hy)
{
    int x, y, bad = 0;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            bool want = false;
            if (y >= oy && y < oy + 5 && x >= ox &&
                x - ox < (int)strlen(rows[y - oy]) &&
                rows[y - oy][x - ox] == '1')
                want = true;
            if (x == hx && y == hy)
                want = false;
            if (snap[y * w + x] != want)
                bad++;
        }
    return bad;
}

int main(void)
{
    tacmag_lua_host_t host;
    tacmag_shape_t shape;
    uint8_t r, g, b;
    int x, y;

    /* --- Sandbox y errores --- */
    grid(&host, 1, 1, 0, 0);
    CHECK(tacmag_lua_host_load_string(&host, "sandbox",
                                      "assert(os == nil and io == nil)"));
    CHECK(!tacmag_lua_host_load_string(&host, "roto", "esto no es lua ("));
    CHECK(host.log_count >= 1);
    tacmag_lua_host_destroy(&host);

    /* --- IntelliLamp: un píxel maestro, toque cambia el patrón --- */
    grid(&host, 1, 1, 0, 0);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/intellilamp.lua"));
    tacmag_lua_host_step(&host, 20);
    CHECK(host.local_type == TACMAG_MSG_OFF);
    tacmag_lua_host_touch(&host, MASTER); /* warm */
    tacmag_lua_host_step(&host, 20);
    CHECK(host.local_type == TACMAG_MSG_PATTERN &&
          host.local_pattern == TACMAG_PATTERN_WARM);
    tacmag_lua_host_touch(&host, MASTER); /* breathe cian */
    tacmag_lua_host_step(&host, 20);
    CHECK(host.local_type == TACMAG_MSG_BREATHE && host.local_g > host.local_r);
    tacmag_lua_host_destroy(&host);

    /* --- Tres en raya 3x3, maestro en el centro --- */
    grid(&host, 3, 3, 1, 1);
    tacmag_lua_host_shape(&host, &shape);
    CHECK(shape.count == 9 && shape.width == 3 && shape.height == 3 &&
          shape.is_rectangle);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/tres-en-raya.lua"));
    tacmag_lua_host_step(&host, 100);
    /* X esquina, O borde, X esquina, O centro, X gana la fila. */
    tacmag_lua_host_touch(&host, id_at(0, 0)); tacmag_lua_host_step(&host, 80);
    led(&host, 0, 0, &r, &g, &b);
    CHECK(g > r); /* X cian llegó al esclavo por el protocolo */
    tacmag_lua_host_touch(&host, id_at(0, 1)); tacmag_lua_host_step(&host, 80);
    led(&host, 0, 1, &r, &g, &b);
    CHECK(r > g); /* O rosa */
    /* Toque en celda ocupada no consume turno: sigue tocando X. */
    tacmag_lua_host_touch(&host, id_at(0, 0)); tacmag_lua_host_step(&host, 80);
    tacmag_lua_host_touch(&host, id_at(1, 0)); tacmag_lua_host_step(&host, 80);
    led(&host, 1, 0, &r, &g, &b);
    CHECK(g > r);
    tacmag_lua_host_touch(&host, MASTER);      tacmag_lua_host_step(&host, 80);
    tacmag_lua_host_touch(&host, id_at(2, 0)); tacmag_lua_host_step(&host, 80);
    led(&host, 2, 0, &r, &g, &b);
    CHECK(g > r); /* X completa la fila superior */
    /* Toque tras ganar: reinicia, la esquina vuelve a vacío tenue. */
    tacmag_lua_host_touch(&host, id_at(2, 2)); tacmag_lua_host_step(&host, 80);
    led(&host, 0, 0, &r, &g, &b);
    CHECK(g < 40 && r < 40);
    tacmag_lua_host_destroy(&host);

    /* --- Letras 11x5: texto visible y desplazándose --- */
    grid(&host, 11, 5, 0, 2);
    tacmag_lua_host_step(&host, 2000); /* malla grande: descubrimiento */
    tacmag_lua_host_shape(&host, &shape);
    CHECK(shape.count == 55 && shape.width == 11 && shape.height == 5);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/letras.lua"));
    tacmag_lua_host_step(&host, 2200); /* mapa de IDs + primer fotograma */
    {
        bool before[11][5], after[11][5];
        int lit_before = 0, lit_after = 0, changed = 0;
        for (y = 0; y < 5; y++)
            for (x = 0; x < 11; x++) {
                uint32_t id = (x == 0 && y == 2) ? MASTER : id_at(x, y);
                tacmag_lua_host_led(&host, id, &r, &g, &b);
                before[x][y] = g > 40;
                lit_before += before[x][y] ? 1 : 0;
            }
        CHECK(lit_before >= 8); /* la H de HOLA se ve */
        tacmag_lua_host_step(&host, 650); /* dos fotogramas */
        for (y = 0; y < 5; y++)
            for (x = 0; x < 11; x++) {
                uint32_t id = (x == 0 && y == 2) ? MASTER : id_at(x, y);
                tacmag_lua_host_led(&host, id, &r, &g, &b);
                after[x][y] = g > 40;
                lit_after += after[x][y] ? 1 : 0;
                if (after[x][y] != before[x][y])
                    changed++;
            }
        CHECK(lit_after >= 8);
        CHECK(changed >= 4); /* el patrón se movió */
    }
    tacmag_lua_host_destroy(&host);

    /* --- Texto centrado: panel alto 7x9 (el emulador topa en 64
     * nodos; el 11x9 exacto se prueba en simulator/tests) ---
     * Regla (docs/historia/validacion-texto.md): texto len*4-1 x 5 centrado
     * en la caja envolvente; vertical siempre, horizontal si cabe
     * (offset ignorado), scroll si no cabe. Tiempos simulados
     * cortos a propósito: con pasos largos la forma que conoce el
     * maestro se degrada en esta malla densa (expiración de nodos
     * sin heartbeat a tiempo) y el patrón deja de ser el pedido. */
    grid(&host, 7, 9, 0, 4);
    tacmag_lua_host_step(&host, 1500); /* descubrimiento completo */
    tacmag_lua_host_shape(&host, &shape);
    CHECK(shape.count == 63 && shape.width == 7 && shape.height == 9 &&
          shape.is_rectangle);
    {
        static const char *const h_rows[5] =
            {"101", "101", "111", "101", "101"};
        static const char *const scroll0[5] =
            {"1010010", "1010101", "1110101", "1010101", "1010010"};
        static const char *const scroll1[5] =
            {"0100100", "0101010", "1101010", "0101010", "0100100"};
        bool snap[7 * 9];
        /* Corto que cabe: "H" mide 3x5, origen (2,2); offset no mueve. */
        CHECK(tacmag_lua_host_load_string(
            &host, "centrado", "tacmag.text('H', 0, '#4ade80')"));
        tacmag_lua_host_step(&host, 700);
        snapshot(&host, 7, 9, 0, 4, snap);
        CHECK(pattern_mismatches(snap, 7, 9, h_rows, 2, 2, -1, -1) == 0);
        CHECK(tacmag_lua_host_load_string(
            &host, "centrado5", "tacmag.text('H', 5, '#4ade80')"));
        tacmag_lua_host_step(&host, 700);
        snapshot(&host, 7, 9, 0, 4, snap);
        CHECK(pattern_mismatches(snap, 7, 9, h_rows, 2, 2, -1, -1) == 0);
        /* Largo que no cabe: "HOLA" mide 15 > 7, scroll con el
         * mismo origen_y = 2 (filas 0,1,7,8 apagadas). */
        /* Re-render periódico como letras.lua: alguna orden se
         * pierde en la malla y el siguiente fotograma la repone. */
        CHECK(tacmag_lua_host_load_string(
            &host, "scroll0",
            "local function r() tacmag.text('HOLA', 0, '#4ade80') end "
            "r(); tacmag.every(300, r)"));
        tacmag_lua_host_step(&host, 1500);
        snapshot(&host, 7, 9, 0, 4, snap);
        CHECK(pattern_mismatches(snap, 7, 9, scroll0, 0, 2, -1, -1) == 0);
        CHECK(tacmag_lua_host_load_string(
            &host, "scroll1",
            "local function r() tacmag.text('HOLA', 1, '#4ade80') end "
            "r(); tacmag.every(300, r)"));
        tacmag_lua_host_step(&host, 1500);
        snapshot(&host, 7, 9, 0, 4, snap);
        CHECK(pattern_mismatches(snap, 7, 9, scroll1, 0, 2, -1, -1) == 0);
    }
    tacmag_lua_host_destroy(&host);

    /* --- Texto centrado: forma irregular alta, caja 11x9 ---
     * 58 píxeles: columna izquierda, fila superior y bloque
     * x1..8,y2..6 con un hueco en (3,4). La caja envolvente es
     * 11x9 aunque falte media forma: "HI" (7x5) va en origen
     * (2,2) como en el rectángulo 11x9, y el hueco no se enciende
     * (sus vecinos sí). */
    tacmag_lua_host_init(&host);
    CHECK(tacmag_lua_host_add_master(&host, 0, 0, MASTER));
    for (y = 1; y < 9; y++)
        CHECK(tacmag_lua_host_add_slave(&host, 0, y, id_at(0, y)));
    for (x = 1; x < 11; x++)
        CHECK(tacmag_lua_host_add_slave(&host, x, 0, id_at(x, 0)));
    for (y = 2; y < 7; y++)
        for (x = 1; x < 9; x++)
            if (!(x == 3 && y == 4))
                CHECK(tacmag_lua_host_add_slave(&host, x, y, id_at(x, y)));
    tacmag_lua_host_step(&host, 6000); /* descubrimiento completo */
    tacmag_lua_host_shape(&host, &shape);
    CHECK(shape.count == 58 && shape.width == 11 && shape.height == 9 &&
          !shape.is_rectangle);
    {
        static const char *const hi_rows[5] =
            {"1010111", "1010010", "1110010", "1010010", "1010111"};
        bool snap[11 * 9];
        CHECK(tacmag_lua_host_load_string(
            &host, "irregular", "tacmag.text('HI', 0, '#4ade80')"));
        tacmag_lua_host_step(&host, 1500);
        snapshot(&host, 11, 9, 0, 0, snap);
        CHECK(pattern_mismatches(snap, 11, 9, hi_rows, 2, 2, 3, 4) == 0);
        CHECK(snap[4 * 11 + 2] && snap[4 * 11 + 4]); /* vecinos del hueco */
    }
    tacmag_lua_host_destroy(&host);

    /* --- Soltar y toque largo: on_release / on_long_touch --- */
    grid(&host, 3, 3, 1, 1);
    CHECK(tacmag_lua_host_load_string(&host, "soltar",
        "tacmag.on_touch(function(p) tacmag.log('press '..p.x..','..p.y) end)\n"
        "tacmag.on_release(function(p, ms) tacmag.log('release '..p.x..','..p.y..' '..ms) end)\n"
        "tacmag.on_long_touch(function(p, ms) tacmag.log('long '..p.x..','..p.y..' '..ms) end)"));
    tacmag_lua_host_step(&host, 100);
    /* Toque corto en esclavo: press y release con duración breve. */
    tacmag_lua_host_touch(&host, id_at(0, 0));
    tacmag_lua_host_step(&host, 120);
    tacmag_lua_host_release(&host, id_at(0, 0));
    tacmag_lua_host_step(&host, 120);
    CHECK(strstr(host.log_history, "press 0,0") != NULL);
    CHECK(strstr(host.log_history, "release 0,0") != NULL);
    CHECK(strstr(host.log_history, "long") == NULL);
    /* Toque largo: dispara a los 600 ms SIN soltar, una sola vez. */
    tacmag_lua_host_touch(&host, id_at(2, 2));
    tacmag_lua_host_step(&host, 500);
    CHECK(strstr(host.log_history, "long 2,2") == NULL);
    tacmag_lua_host_step(&host, 400);
    CHECK(strstr(host.log_history, "long 2,2") != NULL);
    tacmag_lua_host_step(&host, 800);
    {
        const char *first = strstr(host.log_history, "long 2,2");
        CHECK(first && strstr(first + 1, "long 2,2") == NULL);
    }
    tacmag_lua_host_release(&host, id_at(2, 2));
    tacmag_lua_host_step(&host, 150);
    CHECK(strstr(host.log_history, "release 2,2") != NULL);
    /* Soltar sin pulsar antes no rompe nada. */
    tacmag_lua_host_release(&host, id_at(0, 2));
    tacmag_lua_host_step(&host, 100);
    tacmag_lua_host_destroy(&host);

    printf("test_lua_host: %d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
