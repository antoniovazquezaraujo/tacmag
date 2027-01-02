/*
 * TacMag protocolo binario v0 — codec portable C99.
 *
 * Sin dependencias de plataforma: el mismo código sirve en el firmware
 * ESP32-C3, en tests de escritorio y (si hiciera falta) en otro MCU.
 * Ver docs/actual/protocolo-v0.md para la especificación completa.
 *
 * Formato en el cable (antes de COBS):
 *   [0]      versión(4 bits altos) | flags(4 bits bajos)
 *   [1]      tipo de mensaje
 *   [2..5]   origen  (uint32, little-endian; 0 = sin asignar)
 *   [6..9]   destino (uint32, little-endian; 0 = broadcast)
 *   [10..11] secuencia (uint16, little-endian, por origen)
 *   [12]     TTL (saltos restantes)
 *   [13]     longitud del payload (0..TACMAG_MAX_PAYLOAD)
 *   [14..]   payload
 *   [últimos 2] CRC-16/CCITT-FALSE (big-endian) sobre todo lo anterior
 *
 * En el cable la trama va codificada con COBS y terminada en 0x00, de modo
 * que un receptor puede resincronizarse tras ruido o un microcorte de
 * contacto buscando el siguiente 0x00.
 */
#ifndef TACMAG_PROTOCOL_H
#define TACMAG_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TACMAG_PROTOCOL_VERSION 0u
#define TACMAG_MAX_PAYLOAD 48u
#define TACMAG_HEADER_SIZE 14u
#define TACMAG_CRC_SIZE 2u
#define TACMAG_MAX_FRAME (TACMAG_HEADER_SIZE + TACMAG_MAX_PAYLOAD + TACMAG_CRC_SIZE)
/* COBS añade como mucho 1 byte por cada 254 + el terminador 0x00. */
#define TACMAG_MAX_WIRE (TACMAG_MAX_FRAME + 2u)

#define TACMAG_ID_BROADCAST 0u
#define TACMAG_ID_UNASSIGNED 0u
/* 128 saltos: cubre el diámetro de cualquier malla que el maestro
 * admite (TACMAG_MASTER_MAX_NODES = 128; una tira 1x100 o la
 * diagonal de un 10x10, 18 saltos, ya no cabían en 16). La ruta por
 * origen empaquetada a 2 bits/salto cabe en el payload de 48 B
 * hasta ~156 saltos en la orden más ancha (BLINK/BREATHE). */
#define TACMAG_TTL_DEFAULT 128u
#define TACMAG_TTL_LINK_LOCAL 1u

/* Flags (4 bits bajos del byte 0). */
#define TACMAG_FLAG_ACK_REQUESTED 0x01u
#define TACMAG_FLAG_IS_ACK 0x02u
/* La trama ya fue reenviada por un nodo intermedio: su src es el
 * origen, no el vecino físico por el que llega. Sin este flag, un
 * anuncio del coordinador reenviado se confundiría con el maestro
 * pegado a ese lado. */
#define TACMAG_FLAG_FORWARDED 0x04u
/* 0x08 reservado: debe enviarse a 0 en v0. */

/* Tipos de mensaje. Rangos: 0x01-0x1F enlace/sistema, 0x20-0x3F eventos
 * hacia el maestro, 0x40-0x5F órdenes hacia el píxel. */
typedef enum {
    TACMAG_MSG_HELLO = 0x01,        /* anuncio al arrancar / al ver vecino */
    TACMAG_MSG_HEARTBEAT = 0x02,    /* latido periódico de enlace */
    TACMAG_MSG_ACK = 0x03,          /* confirmación de enlace (payload: seq) */
    TACMAG_MSG_NEIGHBOR = 0x04,     /* vecino conectado/desconectado en un lado */
    TACMAG_MSG_ERROR = 0x05,        /* error local (código + detalle) */
    TACMAG_MSG_POWER = 0x06,        /* energía: tensión, batería, límite */
    TACMAG_MSG_CLOCK_SYNC = 0x07,   /* sincronizar reloj del coordinador */

    TACMAG_MSG_TOUCH = 0x20,        /* toque: pulsado/soltado */
    TACMAG_MSG_SHAPE = 0x21,        /* resumen de forma (reservado) */

    TACMAG_MSG_LIGHT = 0x40,        /* color fijo */
    TACMAG_MSG_BLINK = 0x41,        /* parpadeo temporizado local */
    TACMAG_MSG_BREATHE = 0x42,      /* respiración temporizada local */
    TACMAG_MSG_PATTERN = 0x43,      /* patrón con nombre (SOS, semáforo...) */
    TACMAG_MSG_OFF = 0x44,          /* apagar LED */
    TACMAG_MSG_BRIGHTNESS_LIMIT = 0x45,
    TACMAG_MSG_FRAME_MAP = 0x46,     /* asignación id -> índice */
    TACMAG_MSG_FRAME_DATA = 0x47,    /* prepara un fragmento RGB */
    TACMAG_MSG_FRAME_PRESENT = 0x48, /* presenta el fotograma preparado */

    TACMAG_MSG_FILE_BEGIN = 0x60,
    TACMAG_MSG_FILE_DATA,
    TACMAG_MSG_FILE_END,
    TACMAG_MSG_FILE_CANCEL,
    TACMAG_MSG_FILE_LIST,
    TACMAG_MSG_FILE_GET,
    TACMAG_MSG_FILE_ACTIVATE,
    TACMAG_MSG_FILE_RESULT
} tacmag_msg_type_t;

/* Lados físicos. El orden importa: el lado opuesto es (side + 2) % 4. */
typedef enum {
    TACMAG_SIDE_NORTH = 0,
    TACMAG_SIDE_EAST = 1,
    TACMAG_SIDE_SOUTH = 2,
    TACMAG_SIDE_WEST = 3
} tacmag_side_t;

/* Roles anunciados en HELLO. */
typedef enum {
    TACMAG_ROLE_SLAVE = 0,
    TACMAG_ROLE_MASTER = 1,
    TACMAG_ROLE_USB = 2
} tacmag_role_t;

/* Patrones primitivos que el esclavo ejecuta localmente. */
typedef enum {
    TACMAG_PATTERN_NONE = 0,
    TACMAG_PATTERN_SOS = 1,
    TACMAG_PATTERN_TRAFFIC = 2,
    TACMAG_PATTERN_WARM = 3
} tacmag_pattern_t;

typedef struct {
    uint8_t flags;
    uint8_t type;
    uint32_t src;
    uint32_t dst;
    uint16_t seq;
    uint8_t ttl;
    uint8_t payload_len;
    uint8_t payload[TACMAG_MAX_PAYLOAD];
} tacmag_frame_t;

/* Un estado por flujo de potencia. src == 0 indica que aún está vacío.
 * No compartir con otras órdenes ni con la caché de duplicados. */
#define TACMAG_POWER_WINDOW_MS 4500u
typedef struct {
    uint32_t src, accepted_ms;
    uint16_t seq;
} tacmag_power_order_t;

bool tacmag_accept_power(tacmag_power_order_t *order, const tacmag_frame_t *frame,
                         uint32_t now);

/* Fotogramas: IDs solo en el mapa, datos indexados y presentación separada. */
#define TACMAG_DISPLAY_SLOTS 128u
typedef struct {
    tacmag_power_order_t mapping_order, ordinary_order;
    uint16_t generation, pending_frame, presented_frame;
    uint8_t slot, pending_rgba[4];
    bool mapped, pending, presented_valid;
} tacmag_display_receiver_t;

/* true únicamente al presentar un color preparado para este ID.
 * Un fotograma perdido deja el color anterior; nunca borra primero. */
bool tacmag_display_receive(tacmag_display_receiver_t *display, uint32_t id,
                            const tacmag_frame_t *frame, uint32_t now,
                            uint8_t rgba[4]);
void tacmag_display_ordinary(tacmag_display_receiver_t *display,
                             const tacmag_frame_t *frame, uint32_t now);
/* Construye el siguiente fragmento, RGB directo o paleta 1/2/4.
 * Devuelve cantidad de índices empaquetados; len <= MAX_PAYLOAD. */
uint8_t tacmag_display_encode(uint8_t out[TACMAG_MAX_PAYLOAD],
                              uint16_t generation, uint16_t picture,
                              uint8_t first, uint8_t count, uint8_t brightness,
                              const uint8_t rgb[][3], uint8_t *len);

/* Longitud sin ruta, o -1 si no es una orden de luz. */
int tacmag_light_payload_base(uint8_t type);
/* Consume un salto de la ruta empaquetada. Sin ruta válida devuelve -1. */
int tacmag_consume_source_route(tacmag_frame_t *frame);

/* Señal de vida del dedo: el esclavo repite el TOUCH pulsado
 * cada 200 ms sin ACK durante el primer segundo. El maestro
 * exige refresco fresco (<350 ms) para derivar el toque largo
 * de 600 ms: retirar el píxel pulsado lo deja sin energía, corta
 * la repetición y no hay toque largo fantasma (p. ej. borrado
 * accidental), aunque tarde segundos en notar la desaparición
 * por timeout de vecino. Pasado ese segundo el toque largo ya
 * disparó o no va a disparar, y repetir solo congestionaría. */
#define TACMAG_TOUCH_REPEAT_MS 200u
#define TACMAG_TOUCH_REPEAT_WINDOW_MS 1000u

typedef enum {
    TACMAG_OK = 0,
    TACMAG_ERR_NULL,
    TACMAG_ERR_TOO_BIG,
    TACMAG_ERR_TOO_SMALL,
    TACMAG_ERR_VERSION,
    TACMAG_ERR_CRC,
    TACMAG_ERR_COBS,
    TACMAG_ERR_LENGTH
} tacmag_status_t;

/* CRC-16/CCITT-FALSE (polinomio 0x1021, init 0xFFFF). */
uint16_t tacmag_crc16(const uint8_t *data, size_t len);

/*
 * Serializa una trama y la deja lista para el cable (COBS + 0x00).
 * Devuelve TACMAG_OK y escribe en *out_len los bytes a transmitir.
 */
tacmag_status_t tacmag_encode(const tacmag_frame_t *frame,
                              uint8_t *out, size_t out_cap, size_t *out_len);

/*
 * Decodifica una trama del cable. `wire` debe incluir el terminador 0x00
 * final o no; ambos casos se aceptan. Valida COBS, longitud, versión y CRC.
 */
tacmag_status_t tacmag_decode(const uint8_t *wire, size_t wire_len,
                              tacmag_frame_t *out_frame);

/*
 * Parser de flujo byte a byte para el receptor serie: se le alimenta con
 * cada byte recibido y devuelve true cuando una trama completa y válida
 * queda en *out_frame. Las tramas corruptas se descartan en silencio y el
 * parser se resincroniza en el siguiente 0x00.
 */
typedef struct {
    uint8_t buf[TACMAG_MAX_WIRE];
    size_t len;
    bool overflow;
    uint32_t frames_ok;
    uint32_t frames_bad;
} tacmag_parser_t;

void tacmag_parser_init(tacmag_parser_t *parser);
bool tacmag_parser_feed(tacmag_parser_t *parser, uint8_t byte,
                        tacmag_frame_t *out_frame);

/*
 * Caché de deduplicación por (origen, secuencia). Un nodo reenvía un
 * mensaje solo la primera vez que lo ve; así los bucles de la malla se
 * cortan aunque el TTL aún no se haya agotado. 128 entradas: con 32,
 * el descubrimiento de una malla densa (panel 11x5 en host-lua)
 * expulsaba entradas y las tramas volvían a circular en bucle.
 * Las entradas caducan a los TACMAG_DEDUP_EXPIRY_MS: sin caducidad,
 * un nodo que reinicia y reutiliza secuencias quedaba mudo en una
 * malla tranquila hasta que 128 tramas ajenas expulsaran su entrada
 * (medido en firmware/robustez: toque tras boot 0/20). Los bucles de
 * reenvío viven milisegundos, así que 10 s sobra para cortarlos.
 * Cuesta ~1,25 KB de RAM por nodo; asumible en el CH32V203 (20 KB).
 */
#define TACMAG_DEDUP_ENTRIES 128u
#define TACMAG_DEDUP_EXPIRY_MS 10000u

typedef struct {
    uint32_t src[TACMAG_DEDUP_ENTRIES];
    uint16_t seq[TACMAG_DEDUP_ENTRIES];
    uint32_t seen_ms[TACMAG_DEDUP_ENTRIES];
    uint8_t next;
    uint8_t used;
} tacmag_dedup_t;

void tacmag_dedup_init(tacmag_dedup_t *dedup);
/* true si ya se había visto (y no ha caducado); si no, lo registra
 * con el instante dado y devuelve false. */
bool tacmag_dedup_seen_at(tacmag_dedup_t *dedup, uint32_t src, uint16_t seq,
                          uint32_t now_ms);
/* Variante sin reloj (tests): nunca caduca. El firmware usa _at. */
bool tacmag_dedup_seen(tacmag_dedup_t *dedup, uint32_t src, uint16_t seq);

/* --- Constructores de payloads frecuentes (devuelven longitud) --- */

/* HELLO: rol, versión de firmware (mayor, menor), lados con vecino (bitmask) */
size_t tacmag_payload_hello(uint8_t *out, uint8_t role,
                            uint8_t fw_major, uint8_t fw_minor,
                            uint8_t neighbor_mask);
/* HEARTBEAT: uptime en segundos (uint32 LE), máscara de vecinos */
size_t tacmag_payload_heartbeat(uint8_t *out, uint32_t uptime_s,
                                uint8_t neighbor_mask);
/* ACK: secuencia confirmada (uint16 LE) y origen confirmado (uint32 LE) */
size_t tacmag_payload_ack(uint8_t *out, uint16_t acked_seq, uint32_t acked_src);
/* NEIGHBOR: lado, conectado (0/1), id del vecino (uint32 LE) */
size_t tacmag_payload_neighbor(uint8_t *out, uint8_t side, bool connected,
                               uint32_t neighbor_id);
/* TOUCH: pulsado (0/1), duración previa en ms (uint16 LE, 0 si no aplica) */
/* TOUCH: pulsado, duración ms (12 bits, tope 4095) y época de
 * arranque del esclavo (4 bits altos de la duración). La época
 * cambia en cada boot: el maestro ignora tramas TOUCH de épocas
 * anteriores (reordenadas tras un reinicio). */
size_t tacmag_payload_touch(uint8_t *out, bool pressed, uint16_t held_ms,
                            uint8_t boot_epoch);
/* LIGHT: r, g, b, brillo 0-255 */
size_t tacmag_payload_light(uint8_t *out, uint8_t r, uint8_t g, uint8_t b,
                            uint8_t brightness);
/* BLINK/BREATHE: r, g, b, brillo, periodo ms (uint16 LE), fase ms (uint16 LE) */
size_t tacmag_payload_timed(uint8_t *out, uint8_t r, uint8_t g, uint8_t b,
                            uint8_t brightness, uint16_t period_ms,
                            uint16_t phase_ms);
/* PATTERN: id de patrón, brillo */
size_t tacmag_payload_pattern(uint8_t *out, uint8_t pattern, uint8_t brightness);
/* ERROR: código, detalle (uint16 LE) */
size_t tacmag_payload_error(uint8_t *out, uint8_t code, uint16_t detail);
/* POWER: tensión del raíl en mV (uint16 LE), batería % (0-100, 255 = n/a) */
size_t tacmag_payload_power(uint8_t *out, uint16_t rail_mv, uint8_t battery_pct);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_PROTOCOL_H */
