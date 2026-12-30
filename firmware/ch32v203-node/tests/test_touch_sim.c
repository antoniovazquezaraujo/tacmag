/* Simulación de calibración TouchKey sobre el filtro portable real
 * (tacmag_touch.c): ruido, deriva, humedad, falsos toques, dedo al
 * arrancar, aproximación lenta y toque atascado.
 *
 * Modelo: base nominal 1000 cuentas, muestra cada 10 ms. Ruido
 * gaussiano aproximado (suma de uniformes) con PRNG determinista:
 * los números impresos son reproducibles. Esto valida el filtro,
 * no el electrodo: la desviación real tras el difusor, su signo y
 * la escala de cuentas solo se saben en hardware.
 * Ver docs/historia/validacion-esclavo.md. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "tacmag_touch.h"

static int failures;
static int checks;
#define CHECK(cond) do { checks++; if (!(cond)) { \
    printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

/* xorshift32 determinista + gaussiana aprox. (Irwin-Hall, 12 uniformes). */
static uint32_t rng_state = 0x12345678u;
static double uniform01(void)
{
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return (rng_state >> 8) / 16777216.0;
}
static double gauss(double sigma)
{
    double s = 0;
    int i;
    for (i = 0; i < 12; i++)
        s += uniform01();
    return (s - 6.0) * sigma; /* varianza 1 */
}

typedef struct {
    tacmag_touch_t t;
    uint32_t now_ms;
    int presses, releases;
    uint32_t last_press_ms, last_release_ms;
    uint16_t last_held_ms;
} sim_t;

static void sim_init(sim_t *s, int8_t sign)
{
    tacmag_touch_init(&s->t, sign, TACMAG_TOUCH_MAX_PRESS_MS);
    s->now_ms = 0;
    s->presses = s->releases = 0;
    s->last_press_ms = s->last_release_ms = 0;
    s->last_held_ms = 0;
}

/* Alimenta n muestras de valor base + offset (con ruido sigma). */
static void feed(sim_t *s, double value, double sigma, int samples)
{
    int i;
    for (i = 0; i < samples; i++) {
        double v = value + (sigma > 0 ? gauss(sigma) : 0);
        uint16_t held = 0;
        tacmag_touch_event_t ev;
        if (v < 0) v = 0;
        if (v > 65535) v = 65535;
        ev = tacmag_touch_sample(&s->t, (uint16_t)(v + 0.5), s->now_ms, &held);
        if (ev == TACMAG_TOUCH_EVENT_PRESSED) {
            s->presses++;
            s->last_press_ms = s->now_ms;
        } else if (ev == TACMAG_TOUCH_EVENT_RELEASED) {
            s->releases++;
            s->last_release_ms = s->now_ms;
            s->last_held_ms = held;
        }
        s->now_ms += TACMAG_TOUCH_SAMPLE_MS;
    }
}

/* Rampa lineal de `from` a `to` en `samples` muestras. */
static void feed_ramp(sim_t *s, double from, double to, double sigma,
                      int samples)
{
    int i;
    for (i = 0; i < samples; i++)
        feed(s, from + (to - from) * (i + 1) / samples, sigma, 1);
}

int main(void)
{
    sim_t s;
    int k;

    /* Umbrales: 12,5 % + 8 al pulsar, 5/8 al soltar. Con base baja
     * el +8 domina (base 100 -> 20 cuentas = 20 %). */
    CHECK(tacmag_touch_threshold_on(1000) == 133);
    CHECK(tacmag_touch_threshold_off(1000) == 83);
    CHECK(tacmag_touch_threshold_on(100) == 20);
    CHECK(tacmag_touch_threshold_on(4000) == 508);

    /* Calibración: 16 muestras, sin eventos, base = media pese a ruido. */
    rng_state = 42;
    sim_init(&s, 0);
    feed(&s, 1000, 30, 16);
    CHECK(s.presses == 0 && labs(tacmag_touch_baseline(&s.t) - 1000) < 25);

    /* Ruido solo, 1 hora simulada (360 000 muestras) por sigma.
     * Umbral 133: hasta sigma 3 % de la base no debe haber falsos. */
    {
        static const double sigmas[] = {5, 10, 20, 30, 50};
        for (k = 0; k < 5; k++) {
            rng_state = 1000 + (uint32_t)k;
            sim_init(&s, 0);
            feed(&s, 1000, sigmas[k], 16);
            feed(&s, 1000, sigmas[k], 360000);
            printf("ruido sigma=%.0f (%.1f%% base): %d falsos/h\n",
                   sigmas[k], sigmas[k] / 10.0, s.presses);
            if (sigmas[k] <= 30)
                CHECK(s.presses == 0);
        }
    }

    /* Ráfagas de interferencia +20 %: 20 ms se rechaza (debounce),
     * 50 ms ya es indistinguible de un toque: falso inevitable. */
    sim_init(&s, 0);
    feed(&s, 1000, 0, 100);
    feed(&s, 1200, 0, 2);
    feed(&s, 1000, 0, 100);
    CHECK(s.presses == 0);
    feed(&s, 1200, 0, 5);
    feed(&s, 1000, 0, 100);
    CHECK(s.presses == 1 && s.releases == 1);

    /* Toque genuino: latencia 20 ms desde la primera muestra alta
     * (evento en la 3ª), duración medida con error <= 1 muestra. */
    sim_init(&s, 0);
    feed(&s, 1000, 5, 100);
    {
        uint32_t onset = s.now_ms;
        feed(&s, 1300, 5, 50); /* +30 %, 500 ms */
        CHECK(s.presses == 1 && s.last_press_ms - onset == 20);
        feed(&s, 1000, 5, 100);
        CHECK(s.releases == 1 && s.last_held_ms >= 480 &&
              s.last_held_ms <= 520);
    }
    /* Desviación mínima detectable: +14 % sí, +12 % no (umbral 13,3 %). */
    sim_init(&s, 0);
    feed(&s, 1000, 0, 100);
    feed(&s, 1120, 0, 100);
    CHECK(s.presses == 0);
    /* La excursión sub-umbral subió la base (desensibilización
     * transitoria): hacen falta ~10 s para volver a ~1000. */
    feed(&s, 1000, 0, 1000);
    feed(&s, 1140, 0, 100);
    CHECK(s.presses == 1);
    /* Signo contrario también detecta en modo absoluto. */
    sim_init(&s, 0);
    feed(&s, 1000, 0, 100);
    feed(&s, 750, 0, 50);
    CHECK(s.presses == 1);

    /* Pulso corto: 20 ms se pierde, 40 ms se detecta. */
    sim_init(&s, 0);
    feed(&s, 1000, 0, 100);
    feed(&s, 1300, 0, 2);
    feed(&s, 1000, 0, 100);
    CHECK(s.presses == 0);
    feed(&s, 1300, 0, 4);
    feed(&s, 1000, 0, 100);
    CHECK(s.presses == 1);

    /* Deriva lenta (humedad/temperatura): rampas de 60 s.
     * La base (tau ~2,6 s) sigue hasta ~5 %/s sin falso toque. */
    {
        static const double rates[] = {0.1, 1.0, 3.0}; /* %/s */
        for (k = 0; k < 3; k++) {
            double end = 1000 * (1 + rates[k] * 60 / 100);
            sim_init(&s, 0);
            feed(&s, 1000, 5, 100);
            feed_ramp(&s, 1000, end, 5, 6000);
            printf("deriva %.1f%%/s x60s: %d falsos, base=%ld (fin %.0f)\n",
                   rates[k], s.presses,
                   (long)tacmag_touch_baseline(&s.t), end);
            CHECK(s.presses == 0);
        }
    }

    /* Escalón de humedad instantáneo: +10 % se absorbe sin falso;
     * +20 % dispara un falso pero la recuperación de atascado lo
     * suelta a los 20 s y recalibra (antes quedaba pulsado siempre). */
    sim_init(&s, 0);
    feed(&s, 1000, 0, 100);
    feed(&s, 1100, 0, 2000); /* 20 s a +10 % */
    CHECK(s.presses == 0);
    CHECK(labs(tacmag_touch_baseline(&s.t) - 1100) < 5);
    sim_init(&s, 0);
    feed(&s, 1000, 0, 100);
    feed(&s, 1200, 0, 3000); /* 30 s a +20 % */
    CHECK(s.presses == 1 && s.releases == 1);
    CHECK(s.last_held_ms == TACMAG_TOUCH_MAX_PRESS_MS);
    CHECK(labs(tacmag_touch_baseline(&s.t) - 1200) < 5);
    CHECK(!tacmag_touch_pressed(&s.t));

    /* Aproximación lenta del dedo hasta +30 %: llega en 1-2 s se
     * detecta; en 10 s la deriva lo absorbe y no hay toque. */
    {
        static const int secs[] = {1, 2, 5, 10};
        for (k = 0; k < 4; k++) {
            sim_init(&s, 0);
            feed(&s, 1000, 0, 100);
            feed_ramp(&s, 1000, 1300, 0, secs[k] * 100);
            feed(&s, 1300, 0, 100);
            printf("aproximacion +%d%% en %ds: presses=%d\n", 30, secs[k],
                   s.presses);
            if (secs[k] <= 2)
                CHECK(s.presses == 1);
            if (secs[k] == 10)
                CHECK(s.presses == 0);
        }
    }

    /* Chatter junto al umbral con histéresis: una sola pulsación
     * aunque la señal baile entre +10 % y +16 % (soltar exige <8,3 %). */
    sim_init(&s, 0);
    feed(&s, 1000, 0, 100);
    for (k = 0; k < 50; k++) {
        feed(&s, 1160, 0, 5);
        feed(&s, 1100, 0, 5);
    }
    CHECK(s.presses == 1 && s.releases == 0);
    feed(&s, 1000, 0, 100);
    CHECK(s.releases == 1);

    /* Dedo encima al arrancar (+30 % en calibración) y luego suelta:
     * en modo absoluto, soltar parece un toque (falso); con el signo
     * medido (+1) no. Es el argumento para fijar TACMAG_TOUCH_SIGN
     * en cuanto haya hardware. */
    sim_init(&s, 0);
    feed(&s, 1300, 0, 200);
    feed(&s, 1000, 0, 200);
    CHECK(s.presses == 1); /* falso conocido del modo absoluto */
    sim_init(&s, +1);
    feed(&s, 1300, 0, 200);
    feed(&s, 1000, 0, 500);
    CHECK(s.presses == 0);
    feed(&s, 1300, 0, 50); /* toque real sobre la base ya recuperada */
    CHECK(s.presses == 1);

    /* Pulsación genuina muy larga: se corta a los 20 s (precio de la
     * recuperación de atascado) y no se redispara mientras se mantiene. */
    sim_init(&s, 0);
    feed(&s, 1000, 0, 100);
    feed(&s, 1300, 0, 2500); /* 25 s */
    CHECK(s.presses == 1 && s.releases == 1 &&
          s.last_held_ms == TACMAG_TOUCH_MAX_PRESS_MS);

    /* Interferencia sinusoidal 50 Hz muestreada a 100 Hz: alias a
     * offset casi constante según fase; amplitud 10 % no dispara. */
    {
        int i;
        sim_init(&s, 0);
        feed(&s, 1000, 0, 100);
        for (i = 0; i < 6000; i++) {
            double v = 1000 + 100 * sin(2 * 3.14159265358979 * 50 *
                                        (s.now_ms / 1000.0) + 0.7);
            feed(&s, v, 0, 1);
        }
        CHECK(s.presses == 0);
    }

    printf("%d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
