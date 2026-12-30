/*
 * TacMag maestro RP2354/Pico 2 — asignación de pines PROPUESTA.
 *
 * Sin verificar contra el datasheet ni contra una Pico 2 real:
 * hay que confirmar funciones alternativas/PIO, strapping, USB y
 * que el tacto por software (GPIO+ADC) convive con los 4 enlaces.
 * En la Pico 2 de prototipo sobran pines; en la PCB 2x2 del
 * RP2354A habrá que reasignar.
 */
#ifndef TACMAG_MASTER_BOARD_CONFIG_H
#define TACMAG_MASTER_BOARD_CONFIG_H

/* Enlaces serie half-duplex open-drain a vecinos (uno por lado).
 * En RP2354: PIO con un programa UART por lado, o UART hardware
 * donde alcance; a decidir con el SDK delante. */
#define TACMAG_MASTER_PIN_LINK_NORTH 2
#define TACMAG_MASTER_PIN_LINK_EAST  3
#define TACMAG_MASTER_PIN_LINK_SOUTH 4
#define TACMAG_MASTER_PIN_LINK_WEST  5

/* LED RGB del propio píxel maestro: WS2812B por PIO o PWM. */
#define TACMAG_MASTER_PIN_LED 6

/* Electrodo táctil del maestro: el RP2354 no tiene periférico
 * capacitivo; tacto por software GPIO+ADC (carga del electrodo)
 * o TTP223 externo solo en el maestro si no funciona. */
#define TACMAG_MASTER_PIN_TOUCH_ADC 26 /* ADC0 en Pico 2 */

/* USB nativo del RP2354: alimentación, instalación de apps y
 * consola. Sin pines GPIO: va al conector USB-C de la placa. */

#endif /* TACMAG_MASTER_BOARD_CONFIG_H */
