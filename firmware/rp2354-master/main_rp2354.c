/*
 * TacMag maestro — esqueleto de arranque RP2354/Pico 2.
 *
 * NO compila tal cual: falta el Pico SDK, el programa PIO de los
 * enlaces, el tacto por software y Lua vendorizado. Este archivo
 * fija el orden de arranque y el bucle principal para que la
 * lógica portable (tacmag_master.c) y el binding (tacmag_lua.c)
 * encajen sin reescribirlos.
 */
#ifdef TACMAG_RP2354_SDK

#include <string.h>

#include "board_config.h"
#include "tacmag_lua.h"
#include "tacmag_master.h"

/* TODO(SDK): pico/stdlib.h, hardware/pio.h, hardware/adc.h,
 * pico/unique_id.h, tusb o stdio USB. */

/* HAL del chip: rellenar con PIO/timers/LED reales. */
static void chip_tx(void *ctx, tacmag_side_t side,
                    const uint8_t *bytes, size_t len);
static uint32_t chip_now_ms(void *ctx);
static void chip_local_light(void *ctx, uint8_t type,
                             const uint8_t *payload, uint8_t payload_len);
static void chip_log(void *ctx, const char *message);

static tacmag_master_t master;
static tacmag_lua_app_t *app;

int main(void)
{
    tacmag_master_hal_t hal;
    /* TODO(SDK): stdio_init_all(), reloj, PIO de enlaces con ISR
     * por lado que llame a tacmag_master_rx_byte, ADC de tacto,
     * LED local, id desde unique_id de la flash. */
    memset(&hal, 0, sizeof(hal));
    hal.ctx = NULL;
    hal.tx = chip_tx;
    hal.now_ms = chip_now_ms;
    hal.local_light = chip_local_light;
    hal.log = chip_log;
    tacmag_master_init(&master, &hal, 0 /* TODO: id único real */);

    /* Lua en sandbox + aplicación instalada por USB. Sin app
     * instalada: IntelliLamp de fábrica para que un solo píxel
     * maestro ya sirva de lamparita/interruptor. */
    app = tacmag_lua_app_create(&master);
    /* TODO: cargar script desde flash/USB con luaL_loadbuffer y
     * lua_pcall; límite de memoria e instrucciones por evento. */

    for (;;) {
        /* TODO(SDK): dormir hasta próximo evento (1 ms basta). */
        tacmag_master_tick(&master);
        if (app)
            tacmag_lua_app_tick(app, chip_now_ms(NULL));
        /* TODO: muestrear tacto local -> tacmag_master_local_touch;
         * detectar USB -> tacmag_master_set_usb_powered. */
    }
}

#endif /* TACMAG_RP2354_SDK */
