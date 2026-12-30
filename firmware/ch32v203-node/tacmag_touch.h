/*
 * TacMag — filtro TouchKey portable (sin registros del chip).
 *
 * El HAL muestrea el electrodo cada TACMAG_TOUCH_SAMPLE_MS y pasa la
 * cuenta cruda a tacmag_touch_sample(); el filtro calibra la línea
 * base, la sigue con deriva lenta, aplica umbral con histéresis y
 * debounce, y emite eventos pulsado/soltado. La misma lógica corre
 * en el CH32V203 y en la simulación de escritorio
 * (tests/test_touch_sim.c, ver docs/historia/validacion-esclavo.md).
 *
 * Parámetros (a reajustar con el electrodo real tras el difusor):
 *  - Umbral de pulsación: base/8 + 8 cuentas (~12,5 % de la base).
 *    Si el toque real desvía menos, no se detecta; si el ruido o la
 *    humedad desvían más durante >= 30 ms, hay falso toque.
 *  - Umbral de soltado: 5/8 del de pulsación (histéresis).
 *  - Debounce: 3 muestras consecutivas (30 ms a 10 ms/muestra).
 *    Pulsos < 30 ms se ignoran; la latencia de detección es 20-30 ms.
 *  - Deriva: la base sigue al valor con alpha = 1/256 por muestra
 *    (tau ~2,6 s) solo cuando no hay toque ni candidato. Sigue
 *    humedad/temperatura (<< 1 %/s) sin absorber un dedo que llega
 *    en < ~2 s; una aproximación de 5 s o más se absorbe (simulado).
 *  - Calibración inicial: media de las primeras 16 muestras
 *    (160 ms), sin eventos. Si hay un dedo encima al arrancar, la
 *    base queda "tocada" (ver signo).
 *  - Toque atascado: si el estado pulsado dura más de
 *    TACMAG_TOUCH_MAX_PRESS_MS se fuerza soltado y se recalibra la
 *    base al valor actual. Sin esto, un escalón de humedad mayor
 *    que el umbral dejaba el píxel pulsado para siempre (la base
 *    no se adapta durante la pulsación). Precio: una pulsación
 *    genuina más larga que ese tiempo se corta (ojo si un píxel
 *    actúa como nota sostenida de instrumento).
 *  - Signo: 0 = desviación absoluta (defecto, aún no se sabe si el
 *    toque sube o baja las cuentas en el hardware real). Cuando se
 *    mida, fijar +1 (el toque sube) o -1 (baja) en board_config.h:
 *    con signo, soltar tras calibrar/recuperar con el dedo encima
 *    ya no genera un falso toque en sentido contrario.
 */
#ifndef TACMAG_TOUCH_H
#define TACMAG_TOUCH_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TACMAG_TOUCH_SAMPLE_MS 10u
#define TACMAG_TOUCH_CAL_SAMPLES 16u
#define TACMAG_TOUCH_DEBOUNCE_SAMPLES 3u
#define TACMAG_TOUCH_ADAPT_SHIFT 8u /* alpha = 1/256 por muestra */
#define TACMAG_TOUCH_MAX_PRESS_MS 20000u

typedef enum {
    TACMAG_TOUCH_EVENT_NONE = 0,
    TACMAG_TOUCH_EVENT_PRESSED,
    TACMAG_TOUCH_EVENT_RELEASED
} tacmag_touch_event_t;

typedef struct {
    int8_t sign; /* 0 = absoluto, +1 toque sube, -1 toque baja */
    uint32_t max_press_ms; /* 0 = sin recuperación de atascado */
    /* Estado interno */
    int32_t baseline_x256; /* línea base en punto fijo x256 */
    uint32_t calib_sum;
    uint16_t calib_count;
    bool pressed;
    uint8_t stable; /* muestras consecutivas en el estado contrario */
    uint32_t press_start_ms;
} tacmag_touch_t;

void tacmag_touch_init(tacmag_touch_t *t, int8_t sign, uint32_t max_press_ms);
/* Una muestra cruda en now_ms. Si hay evento, devuelve cuál y, en
 * RELEASED, deja la duración de la pulsación en *held_ms (si no es
 * NULL), saturada a 65535. */
tacmag_touch_event_t tacmag_touch_sample(tacmag_touch_t *t, uint16_t raw,
                                         uint32_t now_ms, uint16_t *held_ms);
/* Línea base actual en cuentas (0 si aún calibrando). Diagnóstico. */
int32_t tacmag_touch_baseline(const tacmag_touch_t *t);
bool tacmag_touch_pressed(const tacmag_touch_t *t);
/* Umbrales vigentes en cuentas para una base dada (diagnóstico/tests). */
int32_t tacmag_touch_threshold_on(int32_t baseline);
int32_t tacmag_touch_threshold_off(int32_t baseline);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_TOUCH_H */
