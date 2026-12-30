#include "tacmag_idle.h"

tacmag_idle_plan_t tacmag_idle_plan(const tacmag_idle_input_t *in)
{
    tacmag_idle_plan_t plan;
    uint32_t idle_ms = in->now_ms - in->last_activity_ms;

    plan.heartbeat_suppress_if_traffic = true;
    if (in->work_pending || in->animating || in->touch_active ||
        in->rail_unstable) {
        plan.level = TACMAG_IDLE_RUN;
        plan.max_sleep_ms = 0;
        plan.touch_sample_ms = TACMAG_IDLE_TOUCH_ECO_MS;
        plan.rail_sample_ms = in->rail_unstable
                                  ? TACMAG_IDLE_RAIL_UNSTABLE_MS
                                  : TACMAG_IDLE_RAIL_ECO_MS;
        return plan;
    }
    if (idle_ms < TACMAG_IDLE_DEEP_AFTER_MS) {
        plan.level = TACMAG_IDLE_ECO;
        plan.max_sleep_ms = 1; /* tick de 1 ms, sin tickless */
        plan.touch_sample_ms = TACMAG_IDLE_TOUCH_ECO_MS;
        plan.rail_sample_ms = TACMAG_IDLE_RAIL_ECO_MS;
        return plan;
    }
    plan.level = TACMAG_IDLE_DEEP;
    plan.max_sleep_ms = TACMAG_IDLE_MAX_SLEEP_MS;
    if (in->next_deadline_in_ms &&
        in->next_deadline_in_ms < plan.max_sleep_ms)
        plan.max_sleep_ms = in->next_deadline_in_ms;
    plan.touch_sample_ms = TACMAG_IDLE_TOUCH_DEEP_MS;
    plan.rail_sample_ms = TACMAG_IDLE_RAIL_DEEP_MS;
    return plan;
}
