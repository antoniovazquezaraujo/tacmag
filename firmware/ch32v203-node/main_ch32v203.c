/*
 * TacMag — main del nodo esclavo CH32V203C8T6.
 *
 * Sin energía el chip ni arranca; set_power(true) es el boot.
 * El bucle drena el HAL (RX/TX/TouchKey) y avanza el nodo; el tick
 * de 1 ms lo marca SysTick dentro del HAL (now_ms).
 */
#include "hal_ch32v203.h"

#ifdef TACMAG_TARGET_CH32V203
#include "ch32v20x.h"
#endif

int main(void)
{
    tacmag_hal_t hal;
    tacmag_node_t node;

#ifdef TACMAG_TARGET_CH32V203
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
    SystemCoreClockUpdate();
#endif
    tacmag_hal_ch32v203_init(&hal, &node);
    tacmag_node_init(&node, &hal, tacmag_hal_ch32v203_node_id());
    tacmag_node_set_power(&node, true);

    for (;;) {
        tacmag_hal_ch32v203_poll();
        tacmag_node_tick(&node);
        /* TODO(placa): dormir (WFI) entre IRQ para bajar consumo y
         * watchdog IWDG; validar que no se pierde RX a 19200. */
    }
    return 0;
}
