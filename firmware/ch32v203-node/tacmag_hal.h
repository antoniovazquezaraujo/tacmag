/*
 * TacMag — interfaz HAL del nodo esclavo.
 *
 * La lógica portable (tacmag_node.c, tacmag_light.c) no toca registros:
 * todo lo que depende del chip entra/sale por esta interfaz. En el
 * CH32V203 la implementará hal_ch32v203.c (TouchKey, LED, 4 USART,
 * energía); en escritorio la implementan los tests con un HAL falso.
 */
#ifndef TACMAG_HAL_H
#define TACMAG_HAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tacmag_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void *ctx;
    /* Transmitir bytes ya codificados (COBS+0x00) por un lado físico.
     * En el chip: USART half-duplex open-drain de ese lado, 19200 8N1,
     * escuchar antes de transmitir y backoff (docs/actual/protocolo-v0.md). */
    void (*tx)(void *ctx, tacmag_side_t side, const uint8_t *bytes, size_t len);
    /* Fijar el LED RGB ya con brillo aplicado (0-255 por canal).
     * En el chip: WS2812B por timer/DMA o RGB por PWM, a decidir. */
    void (*led_set)(void *ctx, uint8_t r, uint8_t g, uint8_t b);
    /* Reloj monótono en ms. En el chip: SysTick/timer de 1 ms. */
    uint32_t (*now_ms)(void *ctx);
} tacmag_hal_t;

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_HAL_H */
