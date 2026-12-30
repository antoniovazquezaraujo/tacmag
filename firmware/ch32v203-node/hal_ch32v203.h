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

/* Inicializa SysTick 1 ms, GPIO, TouchKey, LED y los 4 USART/UART
 * half-duplex; rellena el HAL. Las ISR solo encolan bytes; el
 * trabajo del nodo se hace en tacmag_hal_ch32v203_poll() desde el
 * bucle principal (sin reentradas en interrupción). */
void tacmag_hal_ch32v203_init(tacmag_hal_t *hal, tacmag_node_t *node);
/* Drenar RX hacia el nodo, transmitir colas TX escuchando antes de
 * hablar, muestrear TouchKey (10 ms) y raíl ADC. Llamar en bucle. */
void tacmag_hal_ch32v203_poll(void);
/* Id único del nodo derivado del UID de fábrica del chip (!= 0). */
uint32_t tacmag_hal_ch32v203_node_id(void);
/* Última lectura cruda del ADC de raíl (PA4), para diagnóstico. */
uint16_t tacmag_hal_ch32v203_rail_raw(void);

#endif /* TACMAG_HAL_CH32V203_H */
