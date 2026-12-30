/*
 * Configuración del nodo TacMag para ESP32-C3 SuperMini (prototipo).
 *
 * Antes de grabar cada placa hay que ajustar TACMAG_ROLE: una placa hace de
 * maestro (alimenta por USB y coordina) y el resto de esclavos. El id del
 * nodo se deriva de la MAC eFuse, así que no hay que asignarlo a mano.
 *
 * Mapa de pines y motivos: docs/actual/prototipo-fisico.md. Resumen:
 *  - Se evitan GPIO2/8/9 (strapping), GPIO18/19 (USB nativo, no salen en
 *    la SuperMini) y GPIO20/21 (UART0 de depuración/grabación).
 *  - GPIO4-7 son JTAG: se usan porque la depuración se hará por USB
 *    Serial/JTAG; si algún día hace falta JTAG externo habrá que moverlos.
 */
#ifndef TACMAG_CONFIG_H
#define TACMAG_CONFIG_H

/* 1 = maestro (USB + coordinador), 0 = esclavo. */
#ifndef TACMAG_IS_MASTER
#define TACMAG_IS_MASTER 0
#endif

/* LED RGB WS2812B: entrada de datos (con resistencia serie de ~330 ohm). */
#define TACMAG_PIN_LED 10

/*
 * Toque: salida digital de un módulo capacitivo externo tipo TTP223
 * alimentado a 3,3 V (¡nunca a 5 V: su salida seguiría a la alimentación
 * y metería 5 V en el GPIO). El ESP32-C3 no tiene periférico táctil
 * capacitivo propio, a diferencia del ESP32 clásico/S2/S3.
 */
#define TACMAG_PIN_TOUCH 3
#define TACMAG_TOUCH_ACTIVE_HIGH 1

/*
 * Datos de vecino por lado (N, E, S, O). Cada línea es semidúplex
 * open-drain con pull-up externo de 4,7 k a 3,3 V y resistencia serie de
 * 100-220 ohm hacia el contacto. Reposo en alto.
 */
#define TACMAG_PIN_NEIGHBOR_NORTH 6
#define TACMAG_PIN_NEIGHBOR_EAST 7
#define TACMAG_PIN_NEIGHBOR_SOUTH 0
#define TACMAG_PIN_NEIGHBOR_WEST 1

/* Medida opcional de tensión del raíl 5 V con divisor (ADC1). */
#define TACMAG_PIN_RAIL_SENSE 4

/* Velocidad del enlace entre vecinos. Prudente para bit-banging con
 * interrupciones en 4 lados; subir solo tras medir errores en hardware. */
#define TACMAG_LINK_BAUD 19200u

/* Latido por enlace y tiempo sin latido para dar un vecino por perdido. */
#define TACMAG_HEARTBEAT_MS 1000u
#define TACMAG_NEIGHBOR_TIMEOUT_MS 3500u

/* ACK de enlace: espera y reintentos para mensajes con ACK_REQUESTED. */
#define TACMAG_ACK_TIMEOUT_MS 120u
#define TACMAG_ACK_RETRIES 3u

/* Límite de brillo por defecto (0-255): protege corriente y ojos. */
#define TACMAG_DEFAULT_BRIGHTNESS_LIMIT 96u

#endif /* TACMAG_CONFIG_H */
