#include "tacmag_power.h"

uint32_t tacmag_power_led_ua(uint8_t r, uint8_t g, uint8_t b)
{
    uint32_t sum = (uint32_t)r + g + b;
    return TACMAG_POWER_LED_QUIESCENT_UA +
           sum * TACMAG_POWER_LED_CHANNEL_UA / 255u;
}

uint32_t tacmag_power_estimate_ua(const tacmag_power_state_t *state)
{
    uint32_t mcu_ua;

    if (state->cpu == TACMAG_POWER_CPU_OFF)
        return 0;
    if (state->cpu == TACMAG_POWER_CPU_ACTIVE) {
        mcu_ua = TACMAG_POWER_MCU_ACTIVE_UA;
    } else {
        uint32_t awake = state->awake_permille > 1000u
                             ? 1000u
                             : state->awake_permille;
        mcu_ua = TACMAG_POWER_MCU_SLEEP_UA +
                 (TACMAG_POWER_MCU_ACTIVE_UA - TACMAG_POWER_MCU_SLEEP_UA) *
                     awake / 1000u;
    }
    return mcu_ua + TACMAG_POWER_REGULATOR_UA +
           TACMAG_POWER_PHANTOM_GUARD_UA +
           tacmag_power_led_ua(state->led_r, state->led_g, state->led_b) +
           (uint32_t)state->links_low * TACMAG_POWER_PULLUP_LOW_UA;
}
