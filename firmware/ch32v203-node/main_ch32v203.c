/*
 * TacMag — main del nodo esclavo CH32V203C8T6.
 *
 * Sin energía el chip ni arranca (aislamiento power-off en los D +
 * supervisor de 2,93 V mantienen el apagado en acople parcial,
 * ver docs/historia/comunicacion-electrica.md). set_power(true) pide el
 * boot, pero la guarda de raíl solo lo ejecuta con bus de 5 V
 * válido (>= 4,00 V estable 20 ms) y apaga de forma segura si el
 * bus cae bajo 3,70 V. El bucle drena el HAL (RX/TX/TouchKey/
 * raíl) y avanza el nodo; el tick de 1 ms lo marca SysTick.
 */
#include "board_config.h"
#include "hal_ch32v203.h"

#ifdef TACMAG_TARGET_CH32V203
#include "ch32v20x.h"
#endif

#ifdef TACMAG_USB_GATEWAY
void usb_init(tacmag_node_t *);
void usb_poll(tacmag_node_t *);
#endif

int main(void)
{
    tacmag_hal_t hal;
    static tacmag_node_t node;

#ifdef TACMAG_TARGET_CH32V203
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
    SystemCoreClockUpdate();
#endif
    tacmag_hal_ch32v203_init(&hal, &node);
    tacmag_node_init(&node, &hal, tacmag_hal_ch32v203_node_id());
#ifdef TACMAG_USB_GATEWAY
    usb_init(&node);
#endif
#if TACMAG_RAIL_GUARD_ENABLE
    /* Primer reporte antes de pedir boot: raíl no válido hasta
     * demostrar bus sano (phantom/acople parcial = silencio). */
    tacmag_node_set_rail_mv(&node, tacmag_hal_ch32v203_rail_mv());
#endif
    tacmag_node_set_power(&node, true);

    for (;;) {
        tacmag_hal_ch32v203_poll();
#if TACMAG_RAIL_GUARD_ENABLE
        tacmag_node_set_rail_mv(&node, tacmag_hal_ch32v203_rail_mv());
#endif
        tacmag_node_tick(&node);
#ifdef TACMAG_USB_GATEWAY
        usb_poll(&node);
#endif
        /* Solo tras completar poll+tick: si algo se cuelga, el IWDG
         * (~2 s) resetea el píxel y vuelve con HELLO. */
        tacmag_hal_ch32v203_watchdog_feed();
        /* WFI eco/tickless entre eventos (tacmag_idle.h). */
        tacmag_hal_ch32v203_idle();
    }
    return 0;
}
