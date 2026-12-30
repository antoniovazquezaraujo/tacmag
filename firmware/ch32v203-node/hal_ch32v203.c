/*
 * Esqueleto HAL CH32V203 — NO compila para el chip todavía.
 *
 * Sin toolchain WCH (MounRiver/gcc RISC-V), sin SDK/periféricos de WCH
 * y sin placa no se puede escribir ni verificar el acceso a registros
 * de TouchKey/USART/timers. Este archivo deja la estructura y los TODO
 * concretos; compilarlo en escritorio solo comprueba sintaxis C99.
 * La lógica real y testeada vive en tacmag_node.c / tacmag_light.c.
 */
#include "hal_ch32v203.h"
#include "board_config.h"

#ifdef TACMAG_TARGET_CH32V203
/* TODO(chip): incluir cabeceras del SDK WCH (ch32v20x.h o similar) y
 * configurar: reloj 144 MHz, SysTick 1 ms, GPIO, USART1-4 half-duplex
 * open-drain a TACMAG_BAUD con IRQ de recepción, TouchKey con
 * calibración, LED por timer+DMA/PWM, ADC de raíl, watchdog. */
#endif

static void ch32_tx(void *ctx, tacmag_side_t side, const uint8_t *bytes, size_t len)
{
    (void)ctx; (void)side; (void)bytes; (void)len;
    /* TODO(chip): escuchar línea (si está baja, esperar + backoff
     * 0-1,5 ms), transmitir por el USART del lado en open-drain,
     * detectar colisión si al soltar para un 1 la línea sigue baja. */
}

static void ch32_led(void *ctx, uint8_t r, uint8_t g, uint8_t b)
{
    (void)ctx; (void)r; (void)g; (void)b;
    /* TODO(chip): WS2812B por timer+DMA o RGB PWM; no bloquear la
     * recepción USART (el WS2812B es sensible a tiempos). */
}

static uint32_t ch32_now_ms(void *ctx)
{
    (void)ctx;
    /* TODO(chip): contador de ms de SysTick/timer. */
    return 0;
}

void tacmag_hal_ch32v203_init(tacmag_hal_t *hal, tacmag_node_t *node)
{
    (void)node;
    /* TODO(chip): periféricos + ISR -> tacmag_node_rx_byte (USART),
     * tacmag_node_touch (TouchKey con debounce/calibración),
     * tacmag_node_tick (cada 1 ms) y tacmag_node_set_power (raíl ok). */
    hal->ctx = 0;
    hal->tx = ch32_tx;
    hal->led_set = ch32_led;
    hal->now_ms = ch32_now_ms;
}

uint32_t tacmag_hal_ch32v203_node_id(void)
{
    /* TODO(chip): derivar de UID de fábrica (hash a 32 bits, != 0). */
    return 0;
}
