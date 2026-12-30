#include "tacmag_light.h"

/* Escala un canal 0-255 por brillo 0-255. */
static uint8_t scale(uint8_t channel, uint8_t brightness)
{
    return (uint8_t)(((uint16_t)channel * brightness) / 255u);
}

static uint8_t effective_brightness(const tacmag_light_t *light)
{
    return light->brightness < light->brightness_limit
               ? light->brightness
               : light->brightness_limit;
}

void tacmag_light_init(tacmag_light_t *light)
{
    light->mode = TACMAG_LIGHT_OFF;
    light->r = light->g = light->b = 0;
    light->brightness = 0;
    light->brightness_limit = TACMAG_BRIGHTNESS_DEFAULT_LIMIT;
    light->period_ms = 0;
    light->start_ms = 0;
    light->pattern = TACMAG_PATTERN_NONE;
    light->out_r = light->out_g = light->out_b = 0;
    light->dirty = true;
}

void tacmag_light_off(tacmag_light_t *light)
{
    light->mode = TACMAG_LIGHT_OFF;
    light->dirty = true;
}

void tacmag_light_fixed(tacmag_light_t *light, uint8_t r, uint8_t g, uint8_t b,
                        uint8_t brightness)
{
    light->mode = TACMAG_LIGHT_FIXED;
    light->r = r; light->g = g; light->b = b;
    light->brightness = brightness;
    light->dirty = true;
}

void tacmag_light_timed(tacmag_light_t *light, bool breathe,
                        uint8_t r, uint8_t g, uint8_t b, uint8_t brightness,
                        uint16_t period_ms, uint16_t phase_ms, uint32_t now_ms)
{
    light->mode = breathe ? TACMAG_LIGHT_BREATHE : TACMAG_LIGHT_BLINK;
    light->r = r; light->g = g; light->b = b;
    light->brightness = brightness;
    /* 0 = defecto 1000; mínimo 2: breathe divide por period/2. */
    light->period_ms = period_ms == 0u ? 1000u
                       : period_ms < 2u ? 2u : period_ms;
    /* La fase desplaza el origen para sincronizar píxeles entre sí. */
    light->start_ms = now_ms - phase_ms;
    light->dirty = true;
}

void tacmag_light_pattern(tacmag_light_t *light, uint8_t pattern,
                          uint8_t brightness, uint32_t now_ms)
{
    light->mode = TACMAG_LIGHT_PATTERN;
    light->pattern = pattern;
    light->brightness = brightness;
    light->start_ms = now_ms;
    light->dirty = true;
}

void tacmag_light_set_limit(tacmag_light_t *light, uint8_t limit)
{
    light->brightness_limit = limit;
    light->dirty = true;
}

/* SOS en Morse: punto 200 ms, raya 600 ms, hueco 200 ms, pausa 1400 ms. */
static bool sos_on(uint32_t t_ms)
{
    static const uint16_t segments[] = {
        200, 200, 200, 200, 200, 600,   /* S + hueco de letra */
        600, 200, 600, 200, 600, 600,   /* O + hueco de letra */
        200, 200, 200, 200, 200, 1400   /* S + pausa final */
    };
    uint32_t total = 0;
    size_t i;
    for (i = 0; i < sizeof(segments) / sizeof(segments[0]); i++)
        total += segments[i];
    t_ms %= total;
    for (i = 0; i < sizeof(segments) / sizeof(segments[0]); i++) {
        if (t_ms < segments[i])
            return (i % 2u) == 0u; /* segmentos pares = encendido */
        t_ms -= segments[i];
    }
    return false;
}

bool tacmag_light_render(tacmag_light_t *light, uint32_t now_ms,
                         uint8_t *r, uint8_t *g, uint8_t *b)
{
    uint8_t cr = 0, cg = 0, cb = 0;
    uint8_t br = effective_brightness(light);
    uint32_t elapsed = now_ms - light->start_ms;

    switch (light->mode) {
    case TACMAG_LIGHT_OFF:
        break;
    case TACMAG_LIGHT_FIXED:
        cr = scale(light->r, br); cg = scale(light->g, br); cb = scale(light->b, br);
        break;
    case TACMAG_LIGHT_BLINK: {
        uint32_t phase = elapsed % light->period_ms;
        if (phase < (uint32_t)light->period_ms / 2u) {
            cr = scale(light->r, br); cg = scale(light->g, br); cb = scale(light->b, br);
        }
        break;
    }
    case TACMAG_LIGHT_BREATHE: {
        /* Triángulo 0->255->0 en un periodo (sin floats ni tabla seno). */
        uint32_t phase = elapsed % light->period_ms;
        /* period_ms puede ser 1 (payload hostil o error de la app):
         * half debe ser >= 1 o la división de abajo es por cero. */
        uint32_t half = (uint32_t)light->period_ms / 2u;
        if (half == 0)
            half = 1;
        uint32_t level = phase < half ? (phase * 255u) / half
                                      : ((light->period_ms - phase) * 255u) / half;
        uint8_t scaled = (uint8_t)((br * level) / 255u);
        cr = scale(light->r, scaled); cg = scale(light->g, scaled); cb = scale(light->b, scaled);
        break;
    }
    case TACMAG_LIGHT_PATTERN:
        if (light->pattern == TACMAG_PATTERN_SOS) {
            if (sos_on(elapsed)) {
                cr = scale(255, br); cg = scale(180, br); cb = 0;
            }
        } else if (light->pattern == TACMAG_PATTERN_TRAFFIC) {
            uint32_t phase = elapsed % 3000u;
            if (phase < 1000u)      { cr = scale(255, br); }
            else if (phase < 2000u) { cr = scale(255, br); cg = scale(170, br); }
            else                    { cg = scale(255, br); }
        } else if (light->pattern == TACMAG_PATTERN_WARM) {
            cr = scale(255, br); cg = scale(190, br); cb = scale(120, br);
        }
        break;
    }

    *r = cr; *g = cg; *b = cb;
    if (light->dirty || cr != light->out_r || cg != light->out_g || cb != light->out_b) {
        light->out_r = cr; light->out_g = cg; light->out_b = cb;
        light->dirty = false;
        return true;
    }
    return false;
}
