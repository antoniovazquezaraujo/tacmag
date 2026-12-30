/* Modelo de consumo estimado (tacmag_power.c): aritmética y
 * escenarios para dimensionar fuente y contactos. Las constantes
 * son supuestos documentados, no medidas: ver
 * docs/validacion-esclavo.md. */
#include <stdio.h>

#include "tacmag_power.h"

static int failures;
static int checks;
#define CHECK(cond) do { checks++; if (!(cond)) { \
    printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static uint32_t scenario(tacmag_power_cpu_t cpu, uint16_t awake_permille,
                         uint8_t r, uint8_t g, uint8_t b, uint8_t links_low)
{
    tacmag_power_state_t st;
    st.cpu = cpu;
    st.awake_permille = awake_permille;
    st.led_r = r; st.led_g = g; st.led_b = b;
    st.links_low = links_low;
    return tacmag_power_estimate_ua(&st);
}

int main(void)
{
    uint32_t idle_busy, idle_sleep, white96, white255, red96;

    /* Sin energía = 0 (regla de producto). */
    CHECK(scenario(TACMAG_POWER_CPU_OFF, 0, 255, 255, 255, 4) == 0);

    /* LED: reposo 0,8 mA; canal a 255 = 20 mA; blanco 255 = 60,8. */
    CHECK(tacmag_power_led_ua(0, 0, 0) == 800);
    CHECK(tacmag_power_led_ua(255, 0, 0) == 20800);
    CHECK(tacmag_power_led_ua(255, 255, 255) == 60800);
    /* Con el límite de brillo defecto (96) el blanco baja a 23,4 mA. */
    CHECK(tacmag_power_led_ua(96, 96, 96) == 800 + 288 * 20000 / 255);

    /* Reposo con LED apagado: dormir entre IRQ (despierto ~3 % del
     * tiempo: trabajo por tick de 1 ms) casi parte el consumo del
     * MCU frente al bucle ocupado. */
    idle_busy = scenario(TACMAG_POWER_CPU_ACTIVE, 1000, 0, 0, 0, 0);
    idle_sleep = scenario(TACMAG_POWER_CPU_SLEEP, 30, 0, 0, 0, 0);
    printf("reposo LED off: ocupado %.1f mA, WFI %.1f mA\n",
           idle_busy / 1000.0, idle_sleep / 1000.0);
    /* +210 µA de defensa anti-phantom (bleed+divisor+supervisor). */
    CHECK(idle_busy == 18000 + 50 + 210 + 800);
    CHECK(idle_sleep == 9000 + 9000 * 30 / 1000 + 50 + 210 + 800);
    CHECK(idle_sleep * 2 < idle_busy + 2000);

    /* Escenarios con luz (CPU en WFI entre ticks). */
    white96 = scenario(TACMAG_POWER_CPU_SLEEP, 30, 96, 96, 96, 0);
    white255 = scenario(TACMAG_POWER_CPU_SLEEP, 30, 255, 255, 255, 0);
    red96 = scenario(TACMAG_POWER_CPU_SLEEP, 30, 96, 0, 0, 0);
    printf("blanco limite96 %.1f mA, blanco255 %.1f mA, rojo96 %.1f mA\n",
           white96 / 1000.0, white255 / 1000.0, red96 / 1000.0);
    CHECK(white255 - white96 == 60800 - (800 + 288 * 20000 / 255));

    /* Pull-ups: cada línea en bajo suma 3,3 V/10 kΩ = 0,33 mA
     * (valor adoptado con el aislamiento power-off; antes 4,7 kΩ);
     * en reposo las líneas están en alto y no consumen. */
    CHECK(scenario(TACMAG_POWER_CPU_SLEEP, 30, 0, 0, 0, 4) -
              idle_sleep == 4 * 330);

    /* Malla: 64 píxeles en blanco al límite 96 superan una fuente
     * USB de 5 V/2 A solo en LED+MCU; a 16 píxeles sobra margen.
     * Es el límite que manda el presupuesto de brillo global. */
    printf("64 px blanco96: %.2f A; 16 px: %.2f A (fuente 2 A)\n",
           white96 * 64 / 1e6, white96 * 16 / 1e6);
    CHECK(white96 * 64 > 2000000);
    CHECK(white96 * 16 < 1000000);

    /* Animaciones (media): blink 50 % y breathe triángulo ~50 % del
     * pico; SOS encendido 44 % del ciclo en ámbar (96,67,0). */
    {
        uint32_t blink_avg = (white96 + idle_sleep) / 2;
        uint32_t sos_peak = scenario(TACMAG_POWER_CPU_SLEEP, 30, 96, 67, 0, 0);
        uint32_t sos_avg = idle_sleep + (sos_peak - idle_sleep) * 44 / 100;
        printf("blink blanco96 media %.1f mA, SOS media %.1f mA\n",
               blink_avg / 1000.0, sos_avg / 1000.0);
        CHECK(blink_avg < white96 && sos_avg < sos_peak);
    }

    printf("%d checks, %d fallos\n", checks, failures);
    return failures ? 1 : 0;
}
