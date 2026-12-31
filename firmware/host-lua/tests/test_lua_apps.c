/*
 * Tests de las aplicaciones de ejemplo nuevas de simulator/lua:
 * reloj, temporizador, dado, semáforo, dibujo, Simon, mezclador, metrónomo, ambiente, presencia e invaders,
 * ejecutadas contra esclavos virtuales por el protocolo real.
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
    CHECK(tacmag_lua_host_add_master(host, mx, my, MASTER));
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            if (!(x == mx && y == my))
                CHECK(tacmag_lua_host_add_slave(host, x, y, id_at(x, y)));
    tacmag_lua_host_step(host, 1600); /* descubrimiento */
}

static void led_at(tacmag_lua_host_t *host, int x, int y, int mx, int my,
                   uint8_t *r, uint8_t *g, uint8_t *b)
{
    tacmag_lua_host_led(host, (x == mx && y == my) ? MASTER : id_at(x, y),
                        r, g, b);
}

/* Foto de encendidos (canal máximo > 40) en un rectángulo. */
static void snapshot(tacmag_lua_host_t *host, int w, int h,
                     int mx, int my, bool *snap)
{
    int x, y;
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++) {
            uint8_t r, g, b, m;
            led_at(host, x, y, mx, my, &r, &g, &b);
            m = r > g ? r : g;
            if (b > m) m = b;
            snap[y * w + x] = m > 40;
        }
}

static int lit_count(const bool *snap, int n)
{
    int i, c = 0;
    for (i = 0; i < n; i++) c += snap[i] ? 1 : 0;
    return c;
}

static int snap_diff(const bool *a, const bool *b, int n)
{
    int i, c = 0;
    for (i = 0; i < n; i++) c += a[i] != b[i] ? 1 : 0;
    return c;
}

static void touch_at(tacmag_lua_host_t *host, int x, int y, int mx, int my)
{
    tacmag_lua_host_touch(host, (x == mx && y == my) ? MASTER : id_at(x, y));
}

/* Intensidad de una celda 2x2 de Simon: en el maestro el RGB local
 * no lleva el brillo aplicado, así que se usa local_brightness. */
static int simon_intensity(tacmag_lua_host_t *host, int x, int y)
{
    uint8_t r, g, b, m;
    if (x == 0 && y == 0)
        return host->local_brightness;
    led_at(host, x, y, 0, 0, &r, &g, &b);
    m = r > g ? r : g;
    if (b > m) m = b;
    return m;
}

/* Cuadrante encendido a plena luz (1..4) o 0 si ninguno. */
static int simon_flash(tacmag_lua_host_t *host)
{
    static const int cells[4][2] = {{0,0},{1,0},{0,1},{1,1}};
    int q;
    for (q = 0; q < 4; q++)
        if (simon_intensity(host, cells[q][0], cells[q][1]) > 50)
            return q + 1;
    return 0;
}

static int simon_wait_flash(tacmag_lua_host_t *host)
{
    int i, q;
    for (i = 0; i < 30; i++) {
        q = simon_flash(host);
        if (q) return q;
        tacmag_lua_host_step(host, 100);
    }
    return 0;
}

static void simon_wait_dim(tacmag_lua_host_t *host)
{
    int i;
    for (i = 0; i < 30 && simon_flash(host); i++)
        tacmag_lua_host_step(host, 100);
}


/* Arrastre en mezclador 3x3 con maestro en el centro. */
static void drag3(tacmag_lua_host_t *host, int x1, int y1, int x2, int y2)
{
    touch_at(host, x1, y1, 1, 1);
    tacmag_lua_host_step(host, 300);
    touch_at(host, x2, y2, 1, 1);
    tacmag_lua_host_step(host, 300);
    tacmag_lua_host_release(host, (x1 == 1 && y1 == 1) ? MASTER : id_at(x1, y1));
    tacmag_lua_host_release(host, (x2 == 1 && y2 == 1) ? MASTER : id_at(x2, y2));
    tacmag_lua_host_step(host, 900);
}

int main(void)
{
    tacmag_lua_host_t host;
    uint8_t r, g, b;
    bool a[7 * 6], c[7 * 6];

    /* --- Reloj 7x5: HH, toque derecha suma minuto y enseña MM --- */
    grid(&host, 7, 5, 0, 2);
    CHECK(tacmag_lua_host_load_file(&host, "../../simulator/lua/reloj.lua"));
    tacmag_lua_host_step(&host, 600);
    snapshot(&host, 7, 5, 0, 2, a);
    CHECK(lit_count(a, 35) >= 6); /* "12" visible */
    touch_at(&host, 6, 2, 0, 2);  /* +1 minuto -> enseña "01" */
    tacmag_lua_host_step(&host, 600);
    snapshot(&host, 7, 5, 0, 2, c);
    CHECK(snap_diff(a, c, 35) >= 4);
    tacmag_lua_host_step(&host, 2200); /* alterna de vuelta a HH */
    snapshot(&host, 7, 5, 0, 2, c);
    CHECK(snap_diff(a, c, 35) == 0);
    tacmag_lua_host_destroy(&host);

    /* --- Temporizador 7x6: +30 s, arranca, cuenta, pausa --- */
    grid(&host, 7, 6, 0, 0);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/temporizador.lua"));
    tacmag_lua_host_step(&host, 400);
    touch_at(&host, 0, 5, 0, 0);  /* izquierda: +30 s */
    tacmag_lua_host_step(&host, 200);
    tacmag_lua_host_release(&host, id_at(0, 5));
    tacmag_lua_host_step(&host, 400);
    snapshot(&host, 7, 6, 0, 0, a);
    CHECK(lit_count(a, 42) >= 8); /* "30" y barra llena */
    touch_at(&host, 6, 0, 0, 0);  /* derecha: arranca */
    tacmag_lua_host_step(&host, 200);
    tacmag_lua_host_release(&host, id_at(6, 0));
    tacmag_lua_host_step(&host, 1400);
    snapshot(&host, 7, 6, 0, 0, c);
    CHECK(snap_diff(a, c, 42) >= 2); /* ya va por 29/28 */
    touch_at(&host, 6, 0, 0, 0);  /* pausa */
    tacmag_lua_host_step(&host, 200);
    tacmag_lua_host_release(&host, id_at(6, 0));
    tacmag_lua_host_step(&host, 1000); /* que lleguen todas las órdenes */
    snapshot(&host, 7, 6, 0, 0, a);
    tacmag_lua_host_step(&host, 1600);
    snapshot(&host, 7, 6, 0, 0, c);
    CHECK(snap_diff(a, c, 42) == 0); /* en pausa no cuenta */
    touch_at(&host, 6, 0, 0, 0);  /* reanuda hasta la alarma */
    tacmag_lua_host_step(&host, 200);
    tacmag_lua_host_release(&host, id_at(6, 0));
    tacmag_lua_host_step(&host, 31800);
    {
        int i, red = 0;
        for (i = 0; i < 10 && !red; i++) {
            led_at(&host, 3, 3, 0, 0, &r, &g, &b);
            red = r > 40 && r > g * 2;
            tacmag_lua_host_step(&host, 200);
        }
        CHECK(red); /* alarma: parpadeo rojo */
    }
    touch_at(&host, 3, 3, 0, 0);  /* toque apaga la alarma */
    tacmag_lua_host_step(&host, 200);
    tacmag_lua_host_release(&host, id_at(3, 3));
    tacmag_lua_host_step(&host, 600);
    led_at(&host, 3, 3, 0, 0, &r, &g, &b);
    CHECK(!(r > 40 && r > g * 2));
    tacmag_lua_host_destroy(&host);

    /* --- Dado 3x3: tirar deja una cara válida de 1 a 6 --- */
    grid(&host, 3, 3, 1, 1);
    CHECK(tacmag_lua_host_load_file(&host, "../../simulator/lua/dado.lua"));
    tacmag_lua_host_step(&host, 300);
    snapshot(&host, 3, 3, 1, 1, a);
    CHECK(lit_count(a, 9) == 1); /* cara inicial */
    touch_at(&host, 1, 1, 1, 1);
    tacmag_lua_host_step(&host, 1400); /* animación de 8 caras x 90 ms */
    snapshot(&host, 3, 3, 1, 1, a);
    CHECK(lit_count(a, 9) >= 1 && lit_count(a, 9) <= 6);
    CHECK(a[4] == (lit_count(a, 9) % 2 == 1)); /* centro en caras impares */
    touch_at(&host, 0, 0, 1, 1);
    tacmag_lua_host_step(&host, 1400);
    snapshot(&host, 3, 3, 1, 1, a);
    CHECK(lit_count(a, 9) >= 1 && lit_count(a, 9) <= 6);
    tacmag_lua_host_destroy(&host);

    /* --- Semáforo 3x3: verde -> ámbar -> rojo; peatón acorta --- */
    grid(&host, 3, 3, 1, 1);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/semaforo.lua"));
    tacmag_lua_host_step(&host, 300);
    led_at(&host, 0, 2, 1, 1, &r, &g, &b);
    CHECK(g > r && g > 40); /* verde abajo */
    tacmag_lua_host_step(&host, 4300);
    led_at(&host, 0, 1, 1, 1, &r, &g, &b);
    CHECK(r > g && g > b && r > 40); /* ámbar en medio */
    tacmag_lua_host_step(&host, 1400);
    led_at(&host, 0, 0, 1, 1, &r, &g, &b);
    CHECK(r > g && r > 40); /* rojo arriba */
    tacmag_lua_host_destroy(&host);

    grid(&host, 3, 3, 1, 1);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/semaforo.lua"));
    tacmag_lua_host_step(&host, 300);
    touch_at(&host, 2, 2, 1, 1); /* peatón: ámbar en 0,5 s, no en 4 s */
    tacmag_lua_host_step(&host, 1100);
    led_at(&host, 0, 1, 1, 1, &r, &g, &b);
    CHECK(r > g && r > 40);
    tacmag_lua_host_destroy(&host);

    /* --- Dibujo 3x3: cicla, desliza pintando, largo borra --- */
    grid(&host, 3, 3, 1, 1);
    CHECK(tacmag_lua_host_load_file(&host, "../../simulator/lua/dibujo.lua"));
    tacmag_lua_host_step(&host, 300);
    touch_at(&host, 0, 0, 1, 1);
    tacmag_lua_host_step(&host, 200);
    led_at(&host, 0, 0, 1, 1, &r, &g, &b);
    CHECK(g > r); /* cian */
    tacmag_lua_host_release(&host, id_at(0, 0));
    tacmag_lua_host_step(&host, 200);
    touch_at(&host, 0, 0, 1, 1);
    tacmag_lua_host_step(&host, 120);
    led_at(&host, 0, 0, 1, 1, &r, &g, &b);
    CHECK(r > g); /* rosa: segundo toque cicla */
    /* Deslizar sin soltar (antes de los 600 ms de toque largo):
     * pinta rosa (pincel) en la fila. */
    touch_at(&host, 1, 0, 1, 1);
    tacmag_lua_host_step(&host, 120);
    touch_at(&host, 2, 0, 1, 1);
    tacmag_lua_host_step(&host, 200);
    led_at(&host, 1, 0, 1, 1, &r, &g, &b);
    CHECK(r > g); /* pintada rosa, no cian: no cicló */
    led_at(&host, 2, 0, 1, 1, &r, &g, &b);
    CHECK(r > g);
    tacmag_lua_host_release(&host, id_at(0, 0));
    tacmag_lua_host_release(&host, id_at(1, 0));
    tacmag_lua_host_step(&host, 200);
    /* (2,0) sigue pulsado: a los 600 ms, toque largo borra todo. */
    tacmag_lua_host_step(&host, 700);
    led_at(&host, 0, 0, 1, 1, &r, &g, &b);
    CHECK(r < 40 && g < 40);
    led_at(&host, 2, 0, 1, 1, &r, &g, &b);
    CHECK(r < 40 && g < 40);
    tacmag_lua_host_release(&host, id_at(2, 0));
    tacmag_lua_host_step(&host, 100);
    tacmag_lua_host_destroy(&host);

    /* Dibujo, orden real de deslizamiento: el sensor anterior
     * suelta ANTES de que pulse el siguiente. Debe pintar con el
     * pincel (rosa), no ciclar a cian. Y retirar un píxel pulsado
     * no deja el pincel bloqueado: el siguiente toque cicla. */
    grid(&host, 3, 3, 1, 1);
    CHECK(tacmag_lua_host_load_file(&host, "../../simulator/lua/dibujo.lua"));
    tacmag_lua_host_step(&host, 300);
    touch_at(&host, 0, 0, 1, 1);
    tacmag_lua_host_step(&host, 150);
    tacmag_lua_host_release(&host, id_at(0, 0));
    tacmag_lua_host_step(&host, 400); /* toque separado: cicla a rosa */
    touch_at(&host, 0, 0, 1, 1);
    tacmag_lua_host_step(&host, 150);
    tacmag_lua_host_release(&host, id_at(0, 0)); /* suelta... */
    tacmag_lua_host_step(&host, 30);
    touch_at(&host, 1, 0, 1, 1);                /* ...y pulsa el vecino */
    tacmag_lua_host_step(&host, 200);
    led_at(&host, 1, 0, 1, 1, &r, &g, &b);
    CHECK(r > g); /* rosa pincel, no cian ciclado */
    /* Retirar (1,0) con el dedo puesto tras 450 ms: el esclavo
     * confirmó 400 ms y ese refresco aún es fresco a los 600 ms,
     * pero nunca confirmó el umbral: no debe borrar. Tras la
     * expiración, tocar (2,0) debe ciclar (cian), no pintar rosa. */
    tacmag_lua_host_step(&host, 250);
    tacmag_lua_host_remove(&host, id_at(1, 0));
    tacmag_lua_host_step(&host, 8000);
    /* Retirar pulsado NO es un toque largo: lo pintado se conserva. */
    led_at(&host, 0, 0, 1, 1, &r, &g, &b);
    CHECK(r > g); /* (0,0) sigue rosa: no hubo borrado fantasma */
    touch_at(&host, 2, 0, 1, 1);
    tacmag_lua_host_step(&host, 300);
    led_at(&host, 2, 0, 1, 1, &r, &g, &b);
    CHECK(g > r); /* cian: cicló, pincel no bloqueado */
    tacmag_lua_host_release(&host, id_at(2, 0));
    tacmag_lua_host_step(&host, 100);
    tacmag_lua_host_destroy(&host);

    /* --- Simon 2x2 juguete: reposo negro, luz al pulsar, crece; fallo rojo breve --- */
    grid(&host, 2, 2, 0, 0);
    CHECK(tacmag_lua_host_load_file(&host, "../../simulator/lua/simon.lua"));
    tacmag_lua_host_step(&host, 300);
    {
        /* Atracción: destello, negro, destello del siguiente. */
        int attract_first = simon_flash(&host);
        CHECK(attract_first >= 1 && attract_first <= 4);
        simon_wait_dim(&host);
        CHECK(simon_flash(&host) == 0); /* reposo en negro */
        CHECK(simon_wait_flash(&host) != attract_first);
    }
    touch_at(&host, 0, 0, 0, 0); /* empieza */
    tacmag_lua_host_release(&host, MASTER);
    {
        static const int cells[4][2] = {{0,0},{1,0},{0,1},{1,1}};
        int first;
        simon_wait_dim(&host); /* se apaga la atracción al empezar */
        first = simon_wait_flash(&host);
        CHECK(first >= 1 && first <= 4);
        simon_wait_dim(&host);
        tacmag_lua_host_step(&host, 500); /* fin de playback -> input */
        touch_at(&host, cells[first - 1][0], cells[first - 1][1], 0, 0);
        tacmag_lua_host_step(&host, 300);
        /* Pulsado: su cuadrante luce y se mantiene encendido. */
        CHECK(simon_flash(&host) == first);
        tacmag_lua_host_release(&host,
            (cells[first - 1][0] == 0 && cells[first - 1][1] == 0)
                ? MASTER
                : id_at(cells[first - 1][0], cells[first - 1][1]));
        tacmag_lua_host_step(&host, 100);
        /* Soltado: todo el panel en negro antes de la ronda 2. */
        CHECK(simon_flash(&host) == 0);
        /* Ronda 2: el primer destello repite el de la ronda 1. */
        CHECK(simon_wait_flash(&host) == first);
    }
    tacmag_lua_host_destroy(&host);

    grid(&host, 2, 2, 0, 0);
    CHECK(tacmag_lua_host_load_file(&host, "../../simulator/lua/simon.lua"));
    tacmag_lua_host_step(&host, 300);
    touch_at(&host, 0, 0, 0, 0);
    {
        static const int cells[4][2] = {{0,0},{1,0},{0,1},{1,1}};
        int first = simon_wait_flash(&host);
        int wrong = first % 4 + 1;
        CHECK(first >= 1 && first <= 4);
        simon_wait_dim(&host);
        tacmag_lua_host_step(&host, 500);
        touch_at(&host, cells[wrong - 1][0], cells[wrong - 1][1], 0, 0);
        tacmag_lua_host_step(&host, 300);
        CHECK(simon_flash(&host) == wrong); /* luce mientras se pulsa */
        tacmag_lua_host_release(&host,
            (cells[wrong - 1][0] == 0 && cells[wrong - 1][1] == 0)
                ? MASTER
                : id_at(cells[wrong - 1][0], cells[wrong - 1][1]));
        tacmag_lua_host_step(&host, 200);
        led_at(&host, 1, 1, 0, 0, &r, &g, &b);
        CHECK(r > g && r > 40); /* fallo al soltar: todo rojo */
        /* Reiniciar durante el rojo no debe tapar la primera
         * jugada: el toque se ignora hasta que acabe la animación. */
        touch_at(&host, 0, 0, 0, 0);
        tacmag_lua_host_release(&host, MASTER);
        tacmag_lua_host_step(&host, 200);
        led_at(&host, 1, 1, 0, 0, &r, &g, &b);
        CHECK(r > g && r > 40); /* sigue rojo, sin partida nueva */
        tacmag_lua_host_step(&host, 800);
        CHECK(simon_flash(&host) == 0); /* y vuelta a negro, no fijo */
        touch_at(&host, 0, 0, 0, 0); /* ahora sí reinicia */
        tacmag_lua_host_release(&host, MASTER);
        CHECK(simon_wait_flash(&host) >= 1); /* primera jugada visible */
    }
    tacmag_lua_host_destroy(&host);

    /* --- Simon forma en L: falta un cuadrante, no empieza --- */
    tacmag_lua_host_init(&host);
    CHECK(tacmag_lua_host_add_master(&host, 0, 0, MASTER));
    CHECK(tacmag_lua_host_add_slave(&host, 1, 0, id_at(1, 0)));
    CHECK(tacmag_lua_host_add_slave(&host, 2, 0, id_at(2, 0)));
    CHECK(tacmag_lua_host_add_slave(&host, 0, 1, id_at(0, 1)));
    tacmag_lua_host_step(&host, 1600);
    CHECK(tacmag_lua_host_load_file(&host, "../../simulator/lua/simon.lua"));
    tacmag_lua_host_step(&host, 300);
    touch_at(&host, 0, 0, 0, 0); /* intento de empezar */
    tacmag_lua_host_release(&host, MASTER);
    {
        /* Si empezara, solo destellaría un cuadrante y luego input
         * en negro; en atracción sigue rotando por varios. */
        int seen[5] = {0, 0, 0, 0, 0};
        int i, distinct = 0, q;
        for (i = 0; i < 40; i++) {
            q = simon_flash(&host);
            if (q >= 1 && q <= 4) seen[q] = 1;
            tacmag_lua_host_step(&host, 100);
        }
        for (q = 1; q <= 4; q++) distinct += seen[q];
        CHECK(distinct >= 3); /* sigue en atracción, sin partida */
    }
    tacmag_lua_host_destroy(&host);


    /* --- Mezclador 3x3: gestos RGB/luminosidad en ambos sentidos --- */
    grid(&host, 3, 3, 1, 1);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/mezclador.lua"));
    tacmag_lua_host_step(&host, 600);
    led_at(&host, 0, 0, 1, 1, &r, &g, &b);
    CHECK(r == g && g == b && r > 0); /* gris neutro en el panel */
    {
        uint8_t cr, cg, cb;
        led_at(&host, 1, 1, 1, 1, &cr, &cg, &cb);
        /* Centro marcado: más claro que una esquina. En el maestro
         * el RGB local puede no llevar brillo; basta que difiera
         * o que su brillo local sea mayor. */
        CHECK(cr != r || host.local_brightness > r);
    }
    drag3(&host, 1, 1, 0, 1); /* centro->izquierda: +rojo */
    led_at(&host, 0, 0, 1, 1, &r, &g, &b); CHECK(r > g && g == b);
    drag3(&host, 0, 1, 1, 1); /* contrario: -rojo */
    led_at(&host, 0, 0, 1, 1, &r, &g, &b); CHECK(r == g && g == b);
    drag3(&host, 1, 1, 2, 1); /* +azul */
    led_at(&host, 0, 0, 1, 1, &r, &g, &b); CHECK(b > r && r == g);
    drag3(&host, 2, 1, 1, 1); /* -azul */
    led_at(&host, 0, 0, 1, 1, &r, &g, &b); CHECK(r == g && g == b);
    drag3(&host, 1, 1, 1, 0); /* +verde */
    led_at(&host, 0, 0, 1, 1, &r, &g, &b); CHECK(g > r && r == b);
    drag3(&host, 1, 0, 1, 1); /* -verde */
    led_at(&host, 0, 0, 1, 1, &r, &g, &b); CHECK(r == g && g == b);
    {
        uint8_t before = r;
        drag3(&host, 1, 1, 1, 2); /* centro->abajo: -luminosidad */
        led_at(&host, 0, 0, 1, 1, &r, &g, &b); CHECK(r < before);
        drag3(&host, 1, 2, 1, 1); /* abajo->centro: +luminosidad */
        led_at(&host, 0, 0, 1, 1, &r, &g, &b); CHECK(r == before);
    }
    tacmag_lua_host_destroy(&host);

    /* --- Metrónomo 7x5: late cada segundo y el toque sube BPM --- */
    grid(&host, 7, 5, 0, 2);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/metronomo.lua"));
    tacmag_lua_host_step(&host, 600);
    snapshot(&host, 7, 5, 0, 2, a);
    CHECK(lit_count(a, 35) >= 6); /* "60" visible */
    tacmag_lua_host_step(&host, 1200); /* al menos un tiempo */
    snapshot(&host, 7, 5, 0, 2, c);
    CHECK(snap_diff(a, c, 35) >= 1); /* el péndulo se movió */
    memcpy(a, c, sizeof(a));
    touch_at(&host, 6, 2, 0, 2); /* +5 BPM -> "65" */
    tacmag_lua_host_step(&host, 600);
    snapshot(&host, 7, 5, 0, 2, c);
    CHECK(snap_diff(a, c, 35) >= 2);
    tacmag_lua_host_destroy(&host);


    /* --- Ambiente 3x3: fundido lento, paleta al tocar, pausa largo --- */
    grid(&host, 3, 3, 1, 1);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/ambiente.lua"));
    tacmag_lua_host_step(&host, 600);
    led_at(&host, 0, 0, 1, 1, &r, &g, &b);
    CHECK(r > g && g > b); /* atardecer: naranja */
    {
        uint8_t r0 = r, g0 = g;
        tacmag_lua_host_step(&host, 12000); /* media transición */
        led_at(&host, 0, 0, 1, 1, &r, &g, &b);
        CHECK(r != r0 || g != g0); /* el color se ha movido */
        /* Toque corto: paleta océano (azul dominante). */
        touch_at(&host, 0, 0, 1, 1);
        tacmag_lua_host_step(&host, 200);
        tacmag_lua_host_release(&host, id_at(0, 0));
        tacmag_lua_host_step(&host, 600);
        led_at(&host, 0, 0, 1, 1, &r, &g, &b);
        CHECK(b > r);
        /* Toque largo: pausa, color congelado 10 s. */
        touch_at(&host, 0, 0, 1, 1);
        tacmag_lua_host_step(&host, 900);
        tacmag_lua_host_release(&host, id_at(0, 0));
        tacmag_lua_host_step(&host, 600);
        led_at(&host, 0, 0, 1, 1, &r, &g, &b);
        r0 = r; g0 = g;
        tacmag_lua_host_step(&host, 10000);
        led_at(&host, 0, 0, 1, 1, &r, &g, &b);
        CHECK(r == r0 && g == g0);
    }
    tacmag_lua_host_destroy(&host);


    /* --- Presencia 3x3: apagado, paso enciende, inactividad apaga --- */
    grid(&host, 3, 3, 1, 1);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/presencia.lua"));
    CHECK(tacmag_lua_host_inject_module(&host, 9001,
                                        TACMAG_NODE_ROLE_PRESENCE, 255));
    tacmag_lua_host_step(&host, 600);
    led_at(&host, 0, 0, 1, 1, &r, &g, &b);
    CHECK(r == 0 && g == 0 && b == 0); /* reposo apagado */
    CHECK(tacmag_lua_host_inject_motion(&host, 9001, 204));
    tacmag_lua_host_step(&host, 600);
    led_at(&host, 0, 0, 1, 1, &r, &g, &b);
    CHECK(r > 40); /* paso: encendido cálido */
    /* 31 s sin paso, con latido del módulo para que no expire. */
    {
        int i;
        for (i = 0; i < 32; i++) {
            tacmag_lua_host_step(&host, 1000);
            CHECK(tacmag_lua_host_inject_heartbeat(&host, 9001));
        }
    }
    led_at(&host, 0, 0, 1, 1, &r, &g, &b);
    CHECK(r == 0 && g == 0 && b == 0); /* inactividad: apagado */
    tacmag_lua_host_destroy(&host);

    /* Sin módulo presencia degrada a ambiente tenue permanente. */
    grid(&host, 3, 3, 1, 1);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/presencia.lua"));
    tacmag_lua_host_step(&host, 600);
    led_at(&host, 0, 0, 1, 1, &r, &g, &b);
    CHECK(r > 20);
    tacmag_lua_host_destroy(&host);


    /* --- Invaders 3x4: botones, disparo, explosión, fin, reinicio --- */
    grid(&host, 3, 4, 1, 3);
    CHECK(tacmag_lua_host_load_file(&host,
                                    "../../simulator/lua/invaders.lua"));
    tacmag_lua_host_step(&host, 600);
    led_at(&host, 1, 0, 1, 3, &r, &g, &b);
    CHECK(g > 40 && r < g); /* primer invader verde arriba centro */
    touch_at(&host, 0, 3, 1, 3); /* izquierda */
    tacmag_lua_host_step(&host, 300);
    tacmag_lua_host_release(&host, id_at(0, 3));
    tacmag_lua_host_step(&host, 600);
    led_at(&host, 0, 3, 1, 3, &r, &g, &b);
    CHECK(g > 40 && b > 40); /* nave cian a la izquierda */
    touch_at(&host, 2, 3, 1, 3); /* derecha, de vuelta al centro */
    tacmag_lua_host_step(&host, 300);
    tacmag_lua_host_release(&host, id_at(2, 3));
    tacmag_lua_host_step(&host, 600);
    touch_at(&host, 1, 3, 1, 3); /* disparo */
    tacmag_lua_host_step(&host, 300);
    tacmag_lua_host_release(&host, MASTER);
    {
        int i, boom = 0;
        for (i = 0; i < 20 && !boom; i++) {
            tacmag_lua_host_step(&host, 100);
            led_at(&host, 1, 1, 1, 3, &r, &g, &b);
            boom = r > 40 && g > 40 && b > 40;
        }
        CHECK(boom); /* explosión blanca intensa */
    }
    tacmag_lua_host_step(&host, 900);
    led_at(&host, 1, 1, 1, 3, &r, &g, &b);
    CHECK(!(r > 40 && g > 40 && b > 40)); /* explosión acabó */
    /* Sin disparar llega abajo: todo rojo. */
    {
        int i, red = 0;
        for (i = 0; i < 40 && !red; i++) {
            tacmag_lua_host_step(&host, 1000);
            led_at(&host, 0, 0, 1, 3, &r, &g, &b);
            red = r > 40 && g < r / 2;
        }
        CHECK(red);
    }
    tacmag_lua_host_step(&host, 800);
    touch_at(&host, 1, 3, 1, 3); /* reinicio */
    tacmag_lua_host_step(&host, 300);
    tacmag_lua_host_release(&host, MASTER);
    tacmag_lua_host_step(&host, 600);
    led_at(&host, 1, 0, 1, 3, &r, &g, &b);
    CHECK(g > 40 && r < g); /* nueva partida, invader arriba */
    tacmag_lua_host_destroy(&host);

    printf("test_lua_apps: %d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
