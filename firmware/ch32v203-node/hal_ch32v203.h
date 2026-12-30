/*
 * TacMag — HAL del CH32V203C8T6.
 *
 * Implementación real en hal_ch32v203.c cuando se compila con
 * -DTACMAG_TARGET_CH32V203 y el SDK de WCH (ver ch32/README.md).
 * Sin esa macro quedan stubs para comprobación de sintaxis en host.
 */
#ifndef TACMAG_HAL_CH32V203_H
#define TACMAG_HAL_CH32V203_H

#include <stdbool.h>
#include <stdint.h>

#include "tacmag_hal.h"
#include "tacmag_node.h"

/* Inicializa watchdog IWDG, SysTick 1 ms, GPIO, TouchKey, LED y los
 * 4 USART/UART half-duplex; rellena el HAL. Las ISR solo encolan
 * bytes; el trabajo del nodo se hace en tacmag_hal_ch32v203_poll()
 * desde el bucle principal (sin reentradas en interrupción). */
void tacmag_hal_ch32v203_init(tacmag_hal_t *hal, tacmag_node_t *node);
/* Drenar RX hacia el nodo, transmitir colas TX escuchando antes de
 * hablar, muestrear TouchKey (10 ms) y raíl ADC (cada 5 ms, para
 * la guarda anti-phantom). Llamar en bucle. */
void tacmag_hal_ch32v203_poll(void);
/* Alimentar el watchdog. Llamar en el bucle principal tras poll+tick
 * (nunca desde una ISR: enmascararía un cuelgue del bucle). */
void tacmag_hal_ch32v203_watchdog_feed(void);
/* Dormir en WFI hasta la próxima IRQ si no hay trabajo pendiente
 * (RX encolado o TX en curso lo impiden). Despiertan SysTick (1 ms)
 * y RX de cualquier USART; en el peor caso se duerme 1 ms. */
void tacmag_hal_ch32v203_idle(void);
/* Diagnóstico para la validación en placa. */
bool tacmag_hal_ch32v203_reset_was_watchdog(void);
uint32_t tacmag_hal_ch32v203_sleep_count(void);
uint32_t tacmag_hal_ch32v203_rx_drops(void);
uint32_t tacmag_hal_ch32v203_adc_timeouts(void);
int32_t tacmag_hal_ch32v203_touch_baseline(void);
/* Id único del nodo derivado del UID de fábrica del chip (!= 0). */
uint32_t tacmag_hal_ch32v203_node_id(void);
/* Última lectura cruda del ADC de raíl (PA4), para diagnóstico. */
uint16_t tacmag_hal_ch32v203_rail_raw(void);
/* Tensión del bus de 5 V en mV desde PA4 (divisor 47k/47k, ref.
 * 3,3 V): raw * 6600 / 4095. Ojo: la referencia es el propio raíl
 * 3,3 V; si este se hunde, la medida se corre, pero el supervisor
 * hardware (2,93 V) ya mantiene NRST en esa zona. */
uint16_t tacmag_hal_ch32v203_rail_mv(void);

#endif /* TACMAG_HAL_CH32V203_H */
