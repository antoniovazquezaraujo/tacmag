#include "tacmag_touch.h"

#include <string.h>

int32_t tacmag_touch_threshold_on(int32_t baseline)
{
    return baseline / 8 + 8;
}

int32_t tacmag_touch_threshold_off(int32_t baseline)
{
    return tacmag_touch_threshold_on(baseline) * 5 / 8;
}

void tacmag_touch_init(tacmag_touch_t *t, int8_t sign, uint32_t max_press_ms)
{
    memset(t, 0, sizeof(*t));
    t->sign = sign;
    t->max_press_ms = max_press_ms;
}

int32_t tacmag_touch_baseline(const tacmag_touch_t *t)
{
    if (t->calib_count < TACMAG_TOUCH_CAL_SAMPLES)
        return 0;
    return t->baseline_x256 >> 8;
}

bool tacmag_touch_pressed(const tacmag_touch_t *t)
{
    return t->pressed;
}

/* Desviación en el sentido del toque (o absoluta si sign == 0). */
static int32_t deviation(const tacmag_touch_t *t, int32_t raw, int32_t baseline)
{
    int32_t dev = raw - baseline;
    if (t->sign > 0)
        return dev;
    if (t->sign < 0)
        return -dev;
    return dev < 0 ? -dev : dev;
}

tacmag_touch_event_t tacmag_touch_sample(tacmag_touch_t *t, uint16_t raw,
                                         uint32_t now_ms, uint16_t *held_ms)
{
    int32_t baseline, dev;
    bool candidate;

    if (held_ms)
        *held_ms = 0;

    /* Calibración: media de las primeras muestras, sin eventos. */
    if (t->calib_count < TACMAG_TOUCH_CAL_SAMPLES) {
        t->calib_sum += raw;
        t->calib_count++;
        if (t->calib_count == TACMAG_TOUCH_CAL_SAMPLES)
            t->baseline_x256 =
                (int32_t)((t->calib_sum / TACMAG_TOUCH_CAL_SAMPLES) << 8);
        return TACMAG_TOUCH_EVENT_NONE;
    }

    baseline = t->baseline_x256 >> 8;
    dev = deviation(t, raw, baseline);

    /* Toque atascado (escalón de humedad, dedo al arrancar...):
     * soltar y recalibrar al valor actual. */
    if (t->pressed && t->max_press_ms &&
        now_ms - t->press_start_ms >= t->max_press_ms) {
        uint32_t held = now_ms - t->press_start_ms;
        t->pressed = false;
        t->stable = 0;
        t->baseline_x256 = (int32_t)raw << 8;
        if (held_ms)
            *held_ms = held > 65535u ? 65535u : (uint16_t)held;
        return TACMAG_TOUCH_EVENT_RELEASED;
    }

    candidate = t->pressed
                    ? dev > tacmag_touch_threshold_off(baseline)
                    : dev > tacmag_touch_threshold_on(baseline);

    /* Deriva lenta solo en reposo confirmado: ni pulsado ni
     * candidato. En punto fijo para no tener la banda muerta de
     * +-15 cuentas del filtro entero original ((v-base)/16 == 0). */
    if (!t->pressed && !candidate) {
        int32_t target = (int32_t)raw << 8;
        t->baseline_x256 +=
            (target - t->baseline_x256) >> TACMAG_TOUCH_ADAPT_SHIFT;
    }

    if (candidate == t->pressed) {
        t->stable = 0;
        return TACMAG_TOUCH_EVENT_NONE;
    }
    if (++t->stable < TACMAG_TOUCH_DEBOUNCE_SAMPLES)
        return TACMAG_TOUCH_EVENT_NONE;
    t->stable = 0;
    t->pressed = candidate;
    if (candidate) {
        t->press_start_ms = now_ms;
        return TACMAG_TOUCH_EVENT_PRESSED;
    }
    if (held_ms) {
        uint32_t held = now_ms - t->press_start_ms;
        *held_ms = held > 65535u ? 65535u : (uint16_t)held;
    }
    return TACMAG_TOUCH_EVENT_RELEASED;
}
