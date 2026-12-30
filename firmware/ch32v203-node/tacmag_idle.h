/*
 * TacMag — política de sueño del esclavo (portable, testeable).
 *
 * Técnica aprobada 2026-12-30: dormir el MCU entre eventos.
 * El CH32V203 en Sleep (WFI, periféricos con reloj) consume según
 * datasheet V3.0 tabla 4-7-1 (todos los periféricos, HSE):
 * 144 MHz 7,37 mA · 72 MHz 4,0 · 48 MHz 2,9 · 24 MHz 1,93 ·
 * 16 MHz 1,64 · 8 MHz 0,94. A 96 MHz (reloj anterior) el sueño
 * rondaría ~5 mA: el reloj manda más que el WFI. Por eso el
 * esclavo corre en reloj eco permanente de 16 MHz (PLL HSE x2;
 * UART 19200 y TouchKey sobran, WS2812 bit-bang reescalado y a
 * validar con osciloscopio) y duerme en WFI entre eventos.
 *
 * Niveles:
 *  RUN   hay trabajo (RX/TX/ACK/animación/raíl inestable): no dormir.
 *  ECO   WFI hasta la próxima IRQ, tick de 1 ms: toque cada 10 ms,
 *        raíl cada 25 ms (estable) — despierta UART/SysTick.
 *  DEEP  tickless: SysTick reprogramado hasta max_sleep_ms
 *        (<=50 ms, cota del escaneo táctil), toque cada 50 ms,
 *        raíl cada 100 ms. Despierta cualquier RX de USART
 *        (el byte queda en el anillo ISR) o el temporizador.
 * STOP/STANDBY no se usan: paran USART y se perderían bytes.
 *
 * Heartbeat adaptativo POR LADO: el periodo de protocolo se
 * mantiene en 1 s (timeout de vecino 3,5 s), pero por cada lado
 * se suprime si por ese lado hubo tráfico de enlace local
 * (HELLO/ACK/latido) hace <700 ms, porque ese tráfico ya marca
 * liveness en ese vecino. La supresión global causaba falsas
 * desconexiones en los demás lados (docs/protocolo-v0.md).
 */
#ifndef TACMAG_IDLE_H
#define TACMAG_IDLE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TACMAG_ECO_CLOCK_MHZ 16u
#define TACMAG_IDLE_DEEP_AFTER_MS 10000u /* inactividad para DEEP */
#define TACMAG_IDLE_TOUCH_ECO_MS 10u
#define TACMAG_IDLE_TOUCH_DEEP_MS 50u
#define TACMAG_IDLE_RAIL_ECO_MS 25u
#define TACMAG_IDLE_RAIL_DEEP_MS 100u
#define TACMAG_IDLE_RAIL_UNSTABLE_MS 5u
#define TACMAG_IDLE_MAX_SLEEP_MS 50u
#define TACMAG_HEARTBEAT_SUPPRESS_MS 700u

typedef enum {
    TACMAG_IDLE_RUN = 0,
    TACMAG_IDLE_ECO,
    TACMAG_IDLE_DEEP
} tacmag_idle_level_t;

typedef struct {
    uint32_t now_ms;
    uint32_t last_activity_ms; /* última actividad de usuario/aplicación:
                               * toque u orden, NO mantenimiento
                               * HELLO/HEARTBEAT/ACK (si contara,
                               * DEEP nunca se activaría) */
    bool work_pending;         /* RX encolado, TX en curso o ACK */
    bool animating;            /* blink/breathe/patrón en marcha */
    bool touch_active;         /* dedo presente o muestreo fino */
    bool rail_unstable;        /* guarda de raíl en transición */
    uint32_t next_deadline_in_ms; /* 0 = sin plazo conocido */
} tacmag_idle_input_t;

typedef struct {
    tacmag_idle_level_t level;
    uint32_t max_sleep_ms;     /* 0 en RUN; cota del WFI tickless */
    uint32_t touch_sample_ms;
    uint32_t rail_sample_ms;
    bool heartbeat_suppress_if_traffic;
} tacmag_idle_plan_t;

tacmag_idle_plan_t tacmag_idle_plan(const tacmag_idle_input_t *in);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_IDLE_H */
