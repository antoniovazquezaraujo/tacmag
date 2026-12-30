/*
 * TacMag — pinmux para CH32V203C8T6 (LQFP-48), contrastado el
 * 2026-12-30 con el datasheet CH32V203 V3.0 (tablas 2-1 y 3-2) y con
 * el pinout de cabeceras de la WeAct BluePill Plus CH32V203.
 *
 * Corrección importante: PC10/PC11 (UART4 por defecto) solo existen
 * en el encapsulado LQFP64M, no en el C8T6 LQFP-48 ni en la WeAct.
 * En el C8T6 el UART4 sale remapeado (_1) por PB0/PB1, que sí están
 * en las cabeceras de la WeAct. Con eso los 4 enlaces de vecino +
 * toque + LED + USB + depuración caben a la vez sobre el papel.
 *
 * Sigue sin verificar en hardware: modo single-wire/open-drain de
 * cada USART/UART (en especial UART4), canal TouchKey concreto y
 * sensibilidad tras el difusor, y timer/DMA del LED. Ver README.md.
 */
#ifndef TACMAG_BOARD_CONFIG_H
#define TACMAG_BOARD_CONFIG_H

#define TACMAG_BAUD 19200u

/* Vecinos: un USART por lado, half-duplex 1 hilo open-drain con
 * pull-up externo 4,7 kΩ a 3,3 V y resistencia serie (protocolo v0).
 * Si el USART no soporta single-wire/open-drain en ese pin, unir TX+RX
 * con resistencia y gestionar eco por software. A VALIDAR. */
#define TACMAG_PIN_NEIGHBOR_NORTH "USART1 TX/RX PA9/PA10 (alt PB6/PB7)"
#define TACMAG_PIN_NEIGHBOR_EAST  "USART2 TX/RX PA2/PA3"
#define TACMAG_PIN_NEIGHBOR_SOUTH "USART3 TX/RX PB10/PB11"
#define TACMAG_PIN_NEIGHBOR_WEST  "UART4 TX/RX PB0/PB1 (remapeo _1; PC10/PC11 no existen en LQFP-48)"

/* Toque: PA1 (ADC_IN1) queda libre tras los 4 enlaces y sale en la
 * WeAct; PA0 se evita porque en la WeAct lleva el botón KEY.
 * Confirmar en el manual de referencia que PA1 es canal TouchKey. */
#define TACMAG_PIN_TOUCH "PA1 (ADC_IN1, candidato TouchKey) — confirmar canal TKey"

/* LED: PA8 (TIM1_CH1) queda libre y sale en la WeAct. WS2812B por
 * timer+DMA (preferido, no bloquea USART) o RGB PWM. Evitar pines que
 * compartan timer con la base de tiempos de 1 ms. */
#define TACMAG_PIN_LED "PA8 (TIM1_CH1) — a validar en placa"

/* Energía: ADC para tensión de raíl (mensaje POWER) y detección de
 * alimentación válida; sin energía el nodo ni arranca (regla de
 * producto), esto es solo medida/aviso. */
#define TACMAG_PIN_RAIL_ADC "PA4 (ADC) — a asignar"

/* Reservados: USB PA11/PA12 (actualización/depuración), SWD-like WCH
 * PA13/PA14 para WCH-LinkE. No robarlos para vecinos. */
#define TACMAG_PIN_USB "PA11/PA12"
#define TACMAG_PIN_DEBUG "PA13/PA14 (WCH-LinkE)"

#endif /* TACMAG_BOARD_CONFIG_H */
