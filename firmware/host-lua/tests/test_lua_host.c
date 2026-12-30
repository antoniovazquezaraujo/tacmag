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
    tacmag_lua_host_step(&host, 500);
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
        tacmag_lua_host_step(&host, 900); /* every(220) desplaza */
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

    printf("test_lua_host: %d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
