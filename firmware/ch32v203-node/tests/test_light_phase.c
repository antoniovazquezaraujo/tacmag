/* Patrones LED y sincronía de fase entre píxeles (tacmag_light.c).
 *
 * Cada esclavo ejecuta la orden con su propio reloj de 1 ms: la fase
 * inicial la fija phase_ms al recibir la orden y después deriva con
 * el error relativo de reloj (ppm). Aquí se mide esa deriva, el
 * efecto de la latencia por salto al propagarse la orden y qué
 * periodo de resincronización (reemitir la orden) mantiene el error
 * bajo una tolerancia dada. Ver docs/historia/validacion-esclavo.md. */
#include <stdio.h>
#include <stdlib.h>

#include "tacmag_light.h"

static int failures;
static int checks;
#define CHECK(cond) do { checks++; if (!(cond)) { \
    printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

/* Renderiza y devuelve el canal rojo (los tests usan rojo puro). */
static int render_r(tacmag_light_t *l, uint32_t now_ms)
{
    uint8_t r, g, b;
    tacmag_light_render(l, now_ms, &r, &g, &b);
    return r;
}

/* Instante (ms locales) del primer flanco de apagado de un blink
 * tras t0, buscando en pasos de 1 ms. -1 si no aparece. */
static long blink_off_edge(tacmag_light_t *l, uint32_t t0, uint32_t span)
{
    uint32_t t;
    int prev = render_r(l, t0);
    for (t = t0 + 1; t < t0 + span; t++) {
        int cur = render_r(l, t);
        if (prev > 0 && cur == 0)
            return (long)t;
        prev = cur;
    }
    return -1;
}

int main(void)
{
    tacmag_light_t a, b;
    uint8_t r, g, bl;
    long edge_a, edge_b;
    int k;

    /* Blink con fase: dos píxeles misma orden, fase 0 y 250 ms en
     * periodo 1000 -> flancos separados exactamente 250 ms. */
    tacmag_light_init(&a);
    tacmag_light_init(&b);
    tacmag_light_timed(&a, false, 255, 0, 0, 255, 1000, 0, 10000);
    tacmag_light_timed(&b, false, 255, 0, 0, 255, 1000, 250, 10000);
    edge_a = blink_off_edge(&a, 10000, 1000);
    edge_b = blink_off_edge(&b, 10000, 1000);
    CHECK(edge_a == 10500 && edge_b == 10250);
    /* Fase mayor que el periodo: equivale a fase % periodo. */
    tacmag_light_timed(&b, false, 255, 0, 0, 255, 1000, 1250, 10000);
    CHECK(blink_off_edge(&b, 10000, 1000) == 10250);

    /* Latencia por salto: la orden llega 8 ms/salto más tarde (trama
     * ~15 B a 19200 = 7,8 ms + poll). Sin compensar en phase_ms, un
     * píxel a 10 saltos arranca 80 ms desfasado; compensando la fase
     * con la latencia estimada, el desfase desaparece. El patrón
     * (PATTERN) no lleva fase: su desfase es la latencia íntegra. */
    tacmag_light_timed(&a, false, 255, 0, 0, 255, 1000, 0, 10000);
    tacmag_light_timed(&b, false, 255, 0, 0, 255, 1000, 0, 10080);
    CHECK(blink_off_edge(&b, 10080, 1000) -
              blink_off_edge(&a, 10000, 1000) == 80);
    tacmag_light_timed(&b, false, 255, 0, 0, 255, 1000, 80, 10080);
    CHECK(blink_off_edge(&b, 10080, 1000) ==
          blink_off_edge(&a, 10000, 1000));
    tacmag_light_pattern(&a, TACMAG_PATTERN_TRAFFIC, 255, 10000);
    tacmag_light_pattern(&b, TACMAG_PATTERN_TRAFFIC, 255, 10080);
    tacmag_light_render(&a, 10999, &r, &g, &bl);
    CHECK(r > 0 && g == 0); /* a: aún rojo */
    tacmag_light_render(&b, 10999, &r, &g, &bl);
    CHECK(r > 0 && g == 0);
    tacmag_light_render(&a, 11000, &r, &g, &bl);
    CHECK(g > 0); /* a pasa a ámbar 80 ms antes que b */
    tacmag_light_render(&b, 11000, &r, &g, &bl);
    CHECK(g == 0);

    /* Deriva por ppm: el reloj de b corre ppm_rel más rápido; su
     * tiempo local en el instante real T es T*(1+ppm/1e6). Se mide
     * el desfase del flanco tras 10 min sin resincronizar. */
    {
        static const int ppms[] = {20, 40, 100, 1000, 10000};
        for (k = 0; k < 5; k++) {
            double ppm = ppms[k];
            uint32_t t_real = 600000; /* 10 min */
            uint32_t b_local =
                (uint32_t)(t_real * (1.0 + ppm / 1e6) + 0.5);
            double drift_ms = t_real * ppm / 1e6;
            /* Tiempo para acumular 50 ms de desfase (perceptible en
             * un blink de 1 s) y para perder un periodo entero. */
            double t_50ms_s = 0.050 / (ppm / 1e6);
            printf("deriva rel %5d ppm: %.0f ms en 10 min, "
                   "50 ms a los %.0f s, periodo 1 s a los %.0f s\n",
                   ppms[k], drift_ms, t_50ms_s, 1.0 / (ppm / 1e6));
            tacmag_light_timed(&a, false, 255, 0, 0, 255, 1000, 0, 0);
            tacmag_light_timed(&b, false, 255, 0, 0, 255, 1000, 0, 0);
            edge_a = blink_off_edge(&a, t_real, 1000);
            edge_b = blink_off_edge(&b, b_local, 1000);
            /* En tiempo local de b el flanco cae desplazado la deriva
             * (módulo periodo): comprobación de coherencia del modelo. */
            CHECK(edge_a - (long)t_real == 500);
            CHECK(edge_b - (long)b_local ==
                  (500 - (long)(drift_ms + 0.5) % 1000 + 1000) % 1000);
        }
    }

    /* Resincronización: reemitir la orden recoloca la fase al
     * instante de llegada. Con resync cada 60 s y 100 ppm relativos,
     * el desfase máximo entre resyncs es 6 ms. */
    CHECK(60 * 100 / 1000 == 6); /* 60 s * 100 ppm = 6 ms */
    tacmag_light_timed(&a, false, 255, 0, 0, 255, 1000, 0, 0);
    tacmag_light_timed(&b, false, 255, 0, 0, 255, 1000, 0, 0);
    /* b deriva 100 ppm: a los 60 s su reloj va 6 ms adelantado. */
    edge_a = blink_off_edge(&a, 60000, 1000);
    edge_b = blink_off_edge(&b, 60006, 1000);
    CHECK((edge_b - 60006) == (edge_a - 60000) - 6);
    /* El maestro reemite con la fase que toca en ese instante
     * (phase = 60 000 % 1000 = 0): b vuelve a alinearse salvo la
     * latencia de llegada de la propia orden de resync. */
    tacmag_light_timed(&b, false, 255, 0, 0, 255, 1000, 0, 60006);
    edge_b = blink_off_edge(&b, 60006, 1000);
    CHECK(edge_b - 60006 == edge_a - 60000);

    /* Patrones: SOS periodo total 6800 ms, encendido 3000 ms (44 %);
     * semáforo 3 x 1000 ms; cálido fijo. */
    {
        int on_ms = 0, t;
        tacmag_light_pattern(&a, TACMAG_PATTERN_SOS, 255, 0);
        for (t = 0; t < 6800; t++)
            if (render_r(&a, (uint32_t)t) > 0)
                on_ms++;
        printf("SOS: periodo 6800 ms, encendido %d ms (%.0f%%)\n",
               on_ms, on_ms * 100.0 / 6800);
        CHECK(on_ms == 3000);
        CHECK(render_r(&a, 6800) == render_r(&a, 0));
    }
    tacmag_light_pattern(&a, TACMAG_PATTERN_TRAFFIC, 255, 0);
    tacmag_light_render(&a, 500, &r, &g, &bl);
    CHECK(r == 96 && g == 0 && bl == 0); /* límite defecto 96 */
    tacmag_light_render(&a, 1500, &r, &g, &bl);
    CHECK(r == 96 && g == 64);
    tacmag_light_render(&a, 2500, &r, &g, &bl);
    CHECK(r == 0 && g == 96);
    tacmag_light_pattern(&a, TACMAG_PATTERN_WARM, 255, 0);
    tacmag_light_render(&a, 123456, &r, &g, &bl);
    CHECK(r == 96 && g == 71 && bl == 45);

    /* Breathe: triángulo, pico a medio periodo, cero en los valles,
     * y periodos degenerados sin división por cero. */
    tacmag_light_timed(&a, true, 255, 0, 0, 255, 2000, 0, 0);
    CHECK(render_r(&a, 0) == 0);
    CHECK(render_r(&a, 1000) == 96);
    CHECK(render_r(&a, 2000) == 0);
    CHECK(render_r(&a, 500) == 47); /* cuantificacion entera */
    tacmag_light_timed(&a, true, 255, 0, 0, 255, 1, 0, 0);
    CHECK(a.period_ms == 2);
    (void)render_r(&a, 1);
    tacmag_light_timed(&a, true, 255, 0, 0, 255, 0, 0, 0);
    CHECK(a.period_ms == 1000);

    /* Cuantificación a brillo bajo: con límite 8, breathe solo
     * produce 9 niveles distintos (sin gamma, el extremo bajo es
     * grueso; documentado, no corregido aquí). */
    {
        int seen[256] = {0}, levels = 0, t;
        tacmag_light_timed(&a, true, 255, 255, 255, 255, 2000, 0, 0);
        tacmag_light_set_limit(&a, 8);
        for (t = 0; t < 2000; t++) {
            int v = render_r(&a, (uint32_t)t);
            if (!seen[v]) { seen[v] = 1; levels++; }
        }
        printf("breathe limite 8: %d niveles distintos\n", levels);
        CHECK(levels == 9);
    }

    /* Desbordamiento del reloj de 32 bits: orden que cruza el wrap
     * sigue parpadeando con la fase correcta. */
    tacmag_light_timed(&a, false, 255, 0, 0, 255, 1000, 0, 0xFFFFFE00u);
    CHECK(render_r(&a, 0xFFFFFE00u + 400u) > 0);  /* cruza a 0 */
    CHECK(render_r(&a, 0xFFFFFE00u + 600u) == 0);

    /* Render solo avisa cuando cambia (el HAL no reenvía WS2812B). */
    tacmag_light_fixed(&a, 255, 0, 0, 255);
    CHECK(tacmag_light_render(&a, 0, &r, &g, &bl));
    CHECK(!tacmag_light_render(&a, 100, &r, &g, &bl));

    printf("%d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
