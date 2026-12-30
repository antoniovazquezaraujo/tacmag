/*
 * TacMag — motor de luz local del esclavo (portable, sin HAL de chip).
 *
 * El maestro envía órdenes (color fijo, parpadeo, respiración, patrón,
 * apagado) y el esclavo las ejecuta localmente con su reloj: no hay
 * fotogramas por el cable. El brillo efectivo es el mínimo entre el de
 * la orden y el límite local/global (protección de corriente).
 */
#ifndef TACMAG_LIGHT_H
#define TACMAG_LIGHT_H

#include <stdbool.h>
#include <stdint.h>

#include "tacmag_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TACMAG_BRIGHTNESS_DEFAULT_LIMIT 96u

typedef enum {
    TACMAG_LIGHT_OFF = 0,
    TACMAG_LIGHT_FIXED,
    TACMAG_LIGHT_BLINK,
    TACMAG_LIGHT_BREATHE,
    TACMAG_LIGHT_PATTERN
} tacmag_light_mode_t;

typedef struct {
    tacmag_light_mode_t mode;
    uint8_t r, g, b;
    uint8_t brightness;       /* brillo pedido por la orden */
    uint8_t brightness_limit; /* techo local/global, 0-255 */
    uint16_t period_ms;       /* blink/breathe */
    uint32_t start_ms;        /* inicio de la orden (con fase aplicada) */
    uint8_t pattern;          /* tacmag_pattern_t si mode == PATTERN */
    uint8_t out_r, out_g, out_b; /* último RGB emitido */
    bool dirty;               /* hay que reemitir al LED */
} tacmag_light_t;

void tacmag_light_init(tacmag_light_t *light);
void tacmag_light_off(tacmag_light_t *light);
void tacmag_light_fixed(tacmag_light_t *light, uint8_t r, uint8_t g, uint8_t b,
                        uint8_t brightness);
void tacmag_light_timed(tacmag_light_t *light, bool breathe,
                        uint8_t r, uint8_t g, uint8_t b, uint8_t brightness,
                        uint16_t period_ms, uint16_t phase_ms, uint32_t now_ms);
void tacmag_light_pattern(tacmag_light_t *light, uint8_t pattern,
                          uint8_t brightness, uint32_t now_ms);
void tacmag_light_set_limit(tacmag_light_t *light, uint8_t limit);
/* Calcula el RGB en now_ms; devuelve true si cambió respecto al último. */
bool tacmag_light_render(tacmag_light_t *light, uint32_t now_ms,
                         uint8_t *r, uint8_t *g, uint8_t *b);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_LIGHT_H */
