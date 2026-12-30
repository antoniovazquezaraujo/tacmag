/*
 * TacMag — HAL del CH32V203C8T6 (esqueleto, sin compilar para el chip).
 *
 * Implementación pendiente con el SDK de WCH (MounRiver/gcc RISC-V):
 * TouchKey, LED, 4 USART half-duplex y energía. Aquí solo se declara
 * la frontera para que tacmag_node.c no dependa del chip.
 */
#ifndef TACMAG_HAL_CH32V203_H
#define TACMAG_HAL_CH32V203_H

#include "tacmag_hal.h"
#include "tacmag_node.h"

/* Inicializa relojes, GPIO, TouchKey, LED y los 4 USART; rellena el
 * HAL y conecta las ISR con tacmag_node_rx_byte/touch/tick. */
void tacmag_hal_ch32v203_init(tacmag_hal_t *hal, tacmag_node_t *node);
/* Id único del nodo derivado del UID de fábrica del chip. */
uint32_t tacmag_hal_ch32v203_node_id(void);

#endif /* TACMAG_HAL_CH32V203_H */
