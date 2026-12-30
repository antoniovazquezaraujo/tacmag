/* Tests del codec TacMag v0. Compilar y ejecutar:
 *   cc -std=c99 -Wall -Wextra -Werror -I../common \
 *      test_protocol.c ../common/tacmag_protocol.c -o test_protocol
 *   ./test_protocol
 */
#include "tacmag_protocol.h"

#include <stdio.h>
#include <string.h>

static int failures = 0;
static int checks = 0;

#define CHECK(cond, msg)                                        \
    do {                                                        \
        checks++;                                               \
        if (!(cond)) {                                          \
            failures++;                                         \
            printf("FALLO %s:%d: %s\n", __FILE__, __LINE__, msg); \
        }                                                       \
    } while (0)

static tacmag_frame_t sample_frame(void)
{
    tacmag_frame_t f;
    memset(&f, 0, sizeof(f));
    f.flags = TACMAG_FLAG_ACK_REQUESTED;
    f.type = TACMAG_MSG_TOUCH;
    f.src = 0xAABBCCDDu;
    f.dst = 0x11223344u;
    f.seq = 0xBEEFu;
    f.ttl = TACMAG_TTL_DEFAULT;
    f.payload_len = (uint8_t)tacmag_payload_touch(f.payload, true, 250, 1);
    return f;
}

static void test_crc_known_vector(void)
{
    /* Vector clásico CRC-16/CCITT-FALSE de "123456789" = 0x29B1. */
    CHECK(tacmag_crc16((const uint8_t *)"123456789", 9) == 0x29B1u,
          "CRC vector conocido");
    CHECK(tacmag_crc16(NULL, 0) == 0xFFFFu, "CRC vacío");
}

static void test_roundtrip(void)
{
    tacmag_frame_t in = sample_frame();
    tacmag_frame_t out;
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t wire_len = 0;
    size_t i;
    bool inner_zero = false;

    CHECK(tacmag_encode(&in, wire, sizeof(wire), &wire_len) == TACMAG_OK,
          "encode ok");
    CHECK(wire_len > 0 && wire[wire_len - 1] == 0, "terminador 0x00");
    for (i = 0; i + 1 < wire_len; i++) {
        if (wire[i] == 0) {
            inner_zero = true;
        }
    }
    CHECK(!inner_zero, "COBS: sin ceros internos");

    CHECK(tacmag_decode(wire, wire_len, &out) == TACMAG_OK, "decode ok");
    CHECK(out.flags == in.flags && out.type == in.type && out.src == in.src &&
              out.dst == in.dst && out.seq == in.seq && out.ttl == in.ttl &&
              out.payload_len == in.payload_len &&
              memcmp(out.payload, in.payload, in.payload_len) == 0,
          "roundtrip conserva campos");

    /* Sin terminador también debe decodificar. */
    CHECK(tacmag_decode(wire, wire_len - 1, &out) == TACMAG_OK,
          "decode sin terminador");
}

static void test_payload_with_zeros(void)
{
    tacmag_frame_t in;
    tacmag_frame_t out;
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t wire_len = 0;
    size_t i;

    memset(&in, 0, sizeof(in));
    in.type = TACMAG_MSG_LIGHT;
    in.src = 1;
    in.dst = TACMAG_ID_BROADCAST;
    in.seq = 0;
    in.ttl = 1;
    in.payload_len = TACMAG_MAX_PAYLOAD;
    for (i = 0; i < TACMAG_MAX_PAYLOAD; i++) {
        in.payload[i] = (uint8_t)(i % 3 == 0 ? 0 : i); /* muchos ceros */
    }
    CHECK(tacmag_encode(&in, wire, sizeof(wire), &wire_len) == TACMAG_OK,
          "encode payload máximo con ceros");
    CHECK(tacmag_decode(wire, wire_len, &out) == TACMAG_OK &&
              out.payload_len == TACMAG_MAX_PAYLOAD &&
              memcmp(out.payload, in.payload, TACMAG_MAX_PAYLOAD) == 0,
          "roundtrip payload máximo con ceros");
}

static void test_corruption_detected(void)
{
    tacmag_frame_t in = sample_frame();
    tacmag_frame_t out;
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t wire_len = 0;

    CHECK(tacmag_encode(&in, wire, sizeof(wire), &wire_len) == TACMAG_OK,
          "encode para corrupción");
    wire[3] ^= 0x40u; /* voltear un bit en mitad de la trama */
    CHECK(tacmag_decode(wire, wire_len, &out) != TACMAG_OK,
          "bit volteado rechazado");

    CHECK(tacmag_decode(wire, 4, &out) != TACMAG_OK, "trama truncada rechazada");
    CHECK(tacmag_decode(NULL, 0, &out) == TACMAG_ERR_NULL, "NULL rechazado");
}

static void test_encode_limits(void)
{
    tacmag_frame_t in = sample_frame();
    uint8_t wire[TACMAG_MAX_WIRE];
    size_t wire_len = 0;

    in.payload_len = TACMAG_MAX_PAYLOAD + 1;
    CHECK(tacmag_encode(&in, wire, sizeof(wire), &wire_len) == TACMAG_ERR_TOO_BIG,
          "payload demasiado grande");
    in = sample_frame();
    CHECK(tacmag_encode(&in, wire, 4, &wire_len) == TACMAG_ERR_TOO_BIG,
          "buffer de salida pequeño");
}

static void test_parser_stream(void)
{
    tacmag_frame_t a = sample_frame();
    tacmag_frame_t b = sample_frame();
    tacmag_frame_t got;
    tacmag_parser_t parser;
    uint8_t wire_a[TACMAG_MAX_WIRE];
    uint8_t wire_b[TACMAG_MAX_WIRE];
    size_t len_a = 0;
    size_t len_b = 0;
    size_t i;
    int frames = 0;

    b.seq = (uint16_t)(a.seq + 1);
    b.type = TACMAG_MSG_HEARTBEAT;
    b.payload_len = (uint8_t)tacmag_payload_heartbeat(b.payload, 12345, 0x05);
    tacmag_encode(&a, wire_a, sizeof(wire_a), &len_a);
    tacmag_encode(&b, wire_b, sizeof(wire_b), &len_b);

    tacmag_parser_init(&parser);
    /* Ruido antes de la primera trama: debe resincronizar. */
    tacmag_parser_feed(&parser, 0x55, &got);
    tacmag_parser_feed(&parser, 0x00, &got);
    for (i = 0; i < len_a; i++) {
        if (tacmag_parser_feed(&parser, wire_a[i], &got)) {
            frames++;
            CHECK(got.seq == a.seq && got.type == TACMAG_MSG_TOUCH,
                  "parser primera trama");
        }
    }
    for (i = 0; i < len_b; i++) {
        if (tacmag_parser_feed(&parser, wire_b[i], &got)) {
            frames++;
            CHECK(got.seq == b.seq && got.type == TACMAG_MSG_HEARTBEAT,
                  "parser segunda trama");
        }
    }
    CHECK(frames == 2, "parser entrega dos tramas");
    CHECK(parser.frames_ok == 2 && parser.frames_bad == 1,
          "parser cuenta ok/malas");

    /* Una trama corrupta no debe entregar nada ni atascar el parser. */
    wire_a[2] ^= 0xFFu;
    frames = 0;
    for (i = 0; i < len_a; i++) {
        if (tacmag_parser_feed(&parser, wire_a[i], &got)) {
            frames++;
        }
    }
    CHECK(frames == 0, "parser descarta corrupta");
}

static void test_dedup(void)
{
    tacmag_dedup_t dedup;
    int i;

    tacmag_dedup_init(&dedup);
    CHECK(!tacmag_dedup_seen(&dedup, 7, 100), "dedup primera vez");
    CHECK(tacmag_dedup_seen(&dedup, 7, 100), "dedup repetido");
    CHECK(!tacmag_dedup_seen(&dedup, 7, 101), "dedup otra secuencia");
    CHECK(!tacmag_dedup_seen(&dedup, 8, 100), "dedup otro origen");

    /* Al llenar la caché, las entradas viejas se olvidan (anillo). */
    for (i = 0; i < (int)TACMAG_DEDUP_ENTRIES + 4; i++) {
        tacmag_dedup_seen(&dedup, 99, (uint16_t)i);
    }
    CHECK(!tacmag_dedup_seen(&dedup, 7, 100), "dedup olvida lo viejo");
}

static void test_payload_builders(void)
{
    uint8_t buf[TACMAG_MAX_PAYLOAD];

    CHECK(tacmag_payload_hello(buf, TACMAG_ROLE_MASTER, 0, 1, 0x0F) == 4 &&
              buf[0] == TACMAG_ROLE_MASTER && buf[3] == 0x0F,
          "payload hello");
    CHECK(tacmag_payload_light(buf, 255, 128, 0, 64) == 4 && buf[0] == 255 &&
              buf[3] == 64,
          "payload light");
    CHECK(tacmag_payload_timed(buf, 0, 255, 0, 128, 900, 450) == 8 &&
              buf[4] == (900 & 0xFF) && buf[5] == (900 >> 8),
          "payload timed LE");
    CHECK(tacmag_payload_ack(buf, 0x1234, 0xDEADBEEFu) == 6 &&
              buf[0] == 0x34 && buf[2] == 0xEF,
          "payload ack LE");
    CHECK(tacmag_payload_neighbor(buf, TACMAG_SIDE_EAST, true, 42) == 6 &&
              buf[0] == TACMAG_SIDE_EAST && buf[1] == 1 && buf[2] == 42,
          "payload neighbor");
    CHECK(tacmag_payload_power(buf, 5000, 255) == 3 && buf[2] == 255,
          "payload power");
}

int main(void)
{
    test_crc_known_vector();
    test_roundtrip();
    test_payload_with_zeros();
    test_corruption_detected();
    test_encode_limits();
    test_parser_stream();
    test_dedup();
    test_payload_builders();

    printf("%d comprobaciones, %d fallos\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
