/*
 * TacMag — modelo de consumo estimado del esclavo (portable).
 *
 * NO es una medida ni un dato de datasheet: cada constante es un
 * supuesto de orden de magnitud, marcado como tal, para dimensionar
 * fuente/contactos y decidir dónde merece la pena medir en placa
 * (ver docs/historia/validacion-esclavo.md). Sustituir por medidas reales en
 * cuanto haya WeAct + multímetro/fuente de laboratorio.
 *
 * Borde + GND D GND + (un D por lado, pull-up 10 kohm en el lado
 * MCU del aislamiento power-off, serie 1 kohm lado contacto).
 * Raíl de la malla: 5 V; cada píxel regula 3,3 V con LDO (un LDO
 * pasa ~la misma corriente que entrega, así que la corriente a 5 V
 * es la suma de la del MCU a 3,3 V y la del LED a 5 V; si el
 * regulador final es buck, la parte de 3,3 V baja ~x0,66-0,75).
 * El WS2812B va directo a 5 V.
 *
 * No se enlaza en el firmware del esclavo (no consume flash): es la
 * calculadora que usan los tests y la documentación. Si el mensaje
 * POWER llega a estimar consumo en el nodo, se enlaza tal cual.
 */
#ifndef TACMAG_POWER_H
#define TACMAG_POWER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Supuestos nominales en µA. MCU: datasheet CH32V203 V3.0,
 * tabla 4-7-1 Sleep con todos los periféricos (HSE): 16 MHz
 * 1,64 mA, 24 MHz 1,93, 48 MHz 2,9, 144 MHz 7,37. Activo eco
 * estimado ~3 mA (ráfagas cortas entre WFI). LED: WS2812B-V6
 * 12 mA/canal, reposo <1 µA (docs/actual/leds.md; margen 10 µA). */
#define TACMAG_POWER_MCU_ACTIVE_UA 3000u  /* ráfaga a 16 MHz eco */
#define TACMAG_POWER_MCU_SLEEP_UA 1640u   /* WFI a 16 MHz, datasheet */
#define TACMAG_POWER_LED_QUIESCENT_UA 10u /* WS2812B-V6 apagado */
#define TACMAG_POWER_LED_CHANNEL_UA 12000u /* por canal a valor 255 */
#define TACMAG_POWER_PULLUP_LOW_UA 330u    /* 3,3 V / 10 kΩ, línea en bajo */
#define TACMAG_POWER_REGULATOR_UA 50u      /* reposo del LDO de 3,3 V */
/* Defensa anti-phantom (docs/historia/comunicacion-electrica.md): bleed de
 * 22 kΩ en el raíl 3,3 V (150 µA) + divisor ADC 47k/47k del bus
 * (53 µA) + supervisor/aislamiento (~7 µA supuestos). Es el precio
 * en reposo de garantizar «sin energía = apagado»: ~0,21 mA. */
#define TACMAG_POWER_PHANTOM_GUARD_UA 210u

typedef enum {
    TACMAG_POWER_CPU_ACTIVE = 0, /* bucle ocupado sin dormir */
    TACMAG_POWER_CPU_SLEEP,      /* WFI eco 16 MHz entre eventos */
    TACMAG_POWER_CPU_OFF         /* sin energía: regla de producto, 0 */
} tacmag_power_cpu_t;

typedef struct {
    tacmag_power_cpu_t cpu;
    /* En SLEEP, fracción del tiempo despierto en tanto por mil
     * (trabajo por tick de 1 ms). Ignorado en ACTIVE/OFF. */
    uint16_t awake_permille;
    uint8_t led_r, led_g, led_b; /* valores ya con brillo aplicado */
    uint8_t links_low;           /* enlaces con la línea en bajo (0-4) */
} tacmag_power_state_t;

/* Corriente estimada que el píxel toma del raíl de 5 V, en µA.
 * En OFF devuelve 0: sin maestro/USB/batería el fragmento no tiene
 * energía. La realimentación por datos (phantom) queda bloqueada
 * por el aislamiento power-off: en el modelo eléctrico el raíl sin
 * energía queda a ~0,03 V típico / 0,28 V peor caso (sim/potencia.py),
 * y la guarda de raíl del nodo impide arrancar sin bus válido. */
uint32_t tacmag_power_estimate_ua(const tacmag_power_state_t *state);
/* Solo el LED (reposo + canales), en µA a 5 V. */
uint32_t tacmag_power_led_ua(uint8_t r, uint8_t g, uint8_t b);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_POWER_H */
