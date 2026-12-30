/* Política de sueño (tacmag_idle.c): niveles y cotas. */
#include <stdio.h>

#include "tacmag_idle.h"

static int failures;
static int checks;
#define CHECK(cond) do { checks++; if (!(cond)) { \
    printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static tacmag_idle_input_t base(uint32_t now, uint32_t last)
{
    tacmag_idle_input_t in = {0};
    in.now_ms = now;
    in.last_activity_ms = last;
    return in;
}

int main(void)
{
    tacmag_idle_input_t in;
    tacmag_idle_plan_t p;

    /* Recién activo: ECO, WFI acotado al tick, toque fino. */
    in = base(5000, 4000);
    p = tacmag_idle_plan(&in);
    CHECK(p.level == TACMAG_IDLE_ECO && p.max_sleep_ms == 1);
    CHECK(p.touch_sample_ms == 10 && p.rail_sample_ms == 25);

    /* Inactividad larga: DEEP tickless, toque/raíl espaciados. */
    in = base(60000, 1000);
    p = tacmag_idle_plan(&in);
    CHECK(p.level == TACMAG_IDLE_DEEP && p.max_sleep_ms == 50);
    CHECK(p.touch_sample_ms == 50 && p.rail_sample_ms == 100);
    CHECK(p.heartbeat_suppress_if_traffic);

    /* Un plazo próximo acota el sueño tickless. */
    in.next_deadline_in_ms = 12;
    p = tacmag_idle_plan(&in);
    CHECK(p.level == TACMAG_IDLE_DEEP && p.max_sleep_ms == 12);

    /* Trabajo, animación, dedo o raíl inestable: no dormir. */
    in = base(60000, 1000); in.work_pending = true;
    CHECK(tacmag_idle_plan(&in).level == TACMAG_IDLE_RUN);
    in = base(60000, 1000); in.animating = true;
    CHECK(tacmag_idle_plan(&in).level == TACMAG_IDLE_RUN);
    in = base(60000, 1000); in.touch_active = true;
    CHECK(tacmag_idle_plan(&in).level == TACMAG_IDLE_RUN);
    in = base(60000, 1000); in.rail_unstable = true;
    p = tacmag_idle_plan(&in);
    CHECK(p.level == TACMAG_IDLE_RUN && p.rail_sample_ms == 5);

    /* Wrap de reloj de 32 bits: la resta sin signo sigue valiendo. */
    in = base(100, 0xFFFFFF00u);
    p = tacmag_idle_plan(&in);
    CHECK(p.level == TACMAG_IDLE_ECO);

    printf("%d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
