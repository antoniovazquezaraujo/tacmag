/*
 * TacMag — main del nodo esclavo CH32V203 (esqueleto).
 *
 * Flujo previsto en placa: HAL -> nodo -> energía -> bucle de tick.
 * Sin energía el chip ni arranca; set_power(true) es el boot.
 */
#include "hal_ch32v203.h"

int main(void)
{
    tacmag_hal_t hal;
    tacmag_node_t node;

    tacmag_hal_ch32v203_init(&hal, &node);
    tacmag_node_init(&node, &hal, tacmag_hal_ch32v203_node_id());
    tacmag_node_set_power(&node, true);

    for (;;) {
        tacmag_node_tick(&node);
        /* TODO(chip): dormir hasta la siguiente IRQ (USART/TouchKey/
         * tick) para bajar consumo; watchdog. */
    }
    return 0;
}
