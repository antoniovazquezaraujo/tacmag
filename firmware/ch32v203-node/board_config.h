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

/* Vecinos: borde + GND D GND + (un D central por lado), un USART
 * por lado, half-duplex 1 hilo open-drain. Por línea D, de fuera
 * adentro: contacto -> serie 1 kΩ -> aislamiento power-off
 * (interruptor bilateral cuádruple con Ioff, OE = power-good con
 * pull-down 100 kΩ) -> pin, con pull-up 10 kΩ a 3,3 V en el lado
 * MCU del aislamiento (si el pull-up quedara lado contacto,
 * inyectaría phantom saltándose el aislamiento). Supervisor de
 * 2,93 V sobre el raíl 3,3 V: NRST + OE. Ver
 * docs/historia/comunicacion-electrica.md (phantom power).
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

/* Energía: ADC de tensión del bus de 5 V en PA4, divisor 47 kΩ /
 * 47 kΩ (1 %) + 10 nF a GND en el pin: 5 V -> 2,5 V, 53 µA. La
 * resistencia superior limita a <0,1 mA cualquier inyección por el
 * diodo ESD de PA4 en acople parcial. Alimenta la guarda de raíl
 * del nodo (arranque solo con bus >= 4,00 V estable, apagado
 * seguro bajo 3,70 V) y el mensaje POWER. */
#define TACMAG_PIN_RAIL_ADC "PA4 (ADC, divisor 47k/47k del bus 5 V)"
/* Guarda de raíl en firmware: 1 = el main reporta el bus al nodo
 * y este no arranca sin bus válido. Poner a 0 SOLO en un banco sin
 * divisor montado (p. ej. WeAct pelada): sin divisor PA4 flota y
 * el nodo no arrancaría nunca. En la PCB del píxel va a 1. */
#ifndef TACMAG_RAIL_GUARD_ENABLE
#define TACMAG_RAIL_GUARD_ENABLE 1
#endif

/* Reservados: USB PA11/PA12 (actualización/depuración), SWD-like WCH
 * PA13/PA14 para WCH-LinkE. No robarlos para vecinos. */
#define TACMAG_PIN_USB "PA11/PA12"
/* La pasarela usa USBFS, incompatible con USART1 remapeado. */
#define TACMAG_PIN_GATEWAY_USBFS "PB6/PB7"
#define TACMAG_PIN_DEBUG "PA13/PA14 (WCH-LinkE)"

/* Watchdog independiente (IWDG, LSI ~40 kHz nominal según el ejemplo
 * del SDK: prescaler 32 x 4000 = 3,2 s). Nominal ~2,0 s con
 * prescaler 64 x 1250; con la tolerancia del LSI, del orden de
 * 1,6-2,7 s. Una vez habilitado no se puede apagar hasta reset.
 * Poner a 0 solo para depurar un cuelgue concreto sin resets. */
#ifndef TACMAG_ENABLE_WATCHDOG
#define TACMAG_ENABLE_WATCHDOG 1
#endif

/* Sueño entre eventos (tacmag_idle.h): WFI eco/tickless, despierta
 * RX de USART o temporizador. NO es STOP/STANDBY: pararían USART
 * y se perderían bytes. Poner a 0 para comparar en placa. */
#ifndef TACMAG_ENABLE_SLEEP
#define TACMAG_ENABLE_SLEEP 1
#endif

/* Reloj eco permanente 16 MHz (PLL HSE x2) en vez de 96 MHz: el
 * Sleep del datasheet baja de ~5 mA (96 MHz) a 1,64 mA (16 MHz,
 * periféricos en marcha). UART 19200/TouchKey sobran; WS2812
 * bit-bang reescalado a 16 MHz, VALIDAR con osciloscopio.
 * Poner a 0 para volver a 96 MHz comparando consumo/latencia. */
#ifndef TACMAG_ENABLE_ECO_CLOCK
#define TACMAG_ENABLE_ECO_CLOCK 1
#endif
#define TACMAG_ECO_HCLK_HZ 16000000u

/* Signo del TouchKey: 0 = desviación absoluta (aún sin medir en
 * hardware). Al medir el electrodo real, +1 si el toque sube las
 * cuentas o -1 si las baja (ver tacmag_touch.h). */
#ifndef TACMAG_TOUCH_SIGN
#define TACMAG_TOUCH_SIGN 0
#endif

#endif /* TACMAG_BOARD_CONFIG_H */
