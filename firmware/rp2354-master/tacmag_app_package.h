/*
 * TacMag — paquete de aplicación instalable por USB (formato v1).
 *
 * Portable y sin Lua: el mismo código valida paquetes en el
 * arnés host y, mañana, en el maestro RP2354 al recibirlos por
 * USB CDC y guardarlos en flash. La persistencia (slots) vive
 * fuera: aquí solo hay formato, manifiesto y hash.
 *
 * Formato (texto + payload, pensado para depurar con un editor):
 *
 *   TACMAG-APP 1\n
 *   manifest-length: <n>\n
 *   payload-length: <m>\n
 *   sha256: <64 hex de manifiesto||payload>\n
 *   \n
 *   <manifiesto: líneas clave=valor, n bytes>
 *   <payload: fuente Lua de entry, m bytes>
 *
 * Manifiesto v1 (claves obligatorias salvo name/capabilities):
 *   id=tres-en-raya        slug [a-z0-9-], 1..31
 *   name=Tres en raya      libre, 0..47, sin saltos
 *   version=1.2.3          tres enteros 0..9999
 *   api=1                  versión de la API tacmag que espera
 *   entry=main.lua         v1: un solo fichero, siempre main.lua
 *   capabilities=sound,radio,battery,presence   subconjunto, puede faltar
 *
 * El SHA-256 da integridad (corrupción en tránsito/almacenamiento
 * se detecta siempre), NO autenticidad: cualquiera con acceso
 * físico USB puede fabricar un paquete válido. La firma
 * (p. ej. Ed25519) queda para cuando haya catálogo público; el
 * sandbox Lua es la barrera mientras tanto.
 */
#ifndef TACMAG_APP_PACKAGE_H
#define TACMAG_APP_PACKAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TACMAG_APP_API_VERSION   1u
#define TACMAG_APP_MAX_MANIFEST  1024u
#define TACMAG_APP_MAX_PAYLOAD   (64u * 1024u)
#define TACMAG_APP_MAX_PACKAGE   (TACMAG_APP_MAX_MANIFEST + \
                                  TACMAG_APP_MAX_PAYLOAD + 256u)
#define TACMAG_APP_ID_MAX        31u
#define TACMAG_APP_NAME_MAX      47u

/* Mismos bits que TACMAG_APP_CAP_* de tacmag_lua.h. */
enum {
    TACMAG_PKG_CAP_BATTERY = 1u << 0,
    TACMAG_PKG_CAP_SOUND   = 1u << 1,
    TACMAG_PKG_CAP_RADIO   = 1u << 2,
    TACMAG_PKG_CAP_PRESENCE = 1u << 3
};

typedef struct {
    char id[TACMAG_APP_ID_MAX + 1];
    char name[TACMAG_APP_NAME_MAX + 1];
    uint16_t version[3];
    uint16_t api;
    uint16_t capabilities;
    char entry[16];
} tacmag_app_manifest_t;

typedef enum {
    TACMAG_PKG_OK = 0,
    TACMAG_PKG_ERR_FORMAT,      /* cabecera/manifiesto ilegible */
    TACMAG_PKG_ERR_TOO_BIG,     /* supera los topes v1 */
    TACMAG_PKG_ERR_HASH,        /* sha256 no coincide: corrupto */
    TACMAG_PKG_ERR_API,         /* api no soportada por este firmware */
    TACMAG_PKG_ERR_MANIFEST     /* campo inválido o desconocido */
} tacmag_pkg_status_t;

const char *tacmag_pkg_status_name(tacmag_pkg_status_t status);

/* SHA-256 (FIPS 180-4), implementación portable sin dependencias. */
void tacmag_sha256(const uint8_t *data, size_t len, uint8_t out[32]);
void tacmag_sha256_hex(const uint8_t *data, size_t len, char out[65]);

/* Construye un paquete v1. payload es la fuente Lua (texto).
 * Devuelve el estado y, si OK, *out_len. */
tacmag_pkg_status_t tacmag_app_package_build(
    const tacmag_app_manifest_t *manifest,
    const char *payload, size_t payload_len,
    uint8_t *out, size_t out_cap, size_t *out_len);

/* Valida y trocea un paquete sin copiar: *payload apunta dentro
 * de buf. Rechaza hash erróneo, longitudes incoherentes, campos
 * desconocidos/duplicados y api no soportada. */
tacmag_pkg_status_t tacmag_app_package_parse(
    const uint8_t *buf, size_t len,
    tacmag_app_manifest_t *manifest_out,
    const uint8_t **payload_out, size_t *payload_len_out);

/* <0, 0, >0 como strcmp, sobre version[3]. */
int tacmag_app_version_compare(const uint16_t a[3], const uint16_t b[3]);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_APP_PACKAGE_H */
