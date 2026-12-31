/* Paquete de aplicación v1: ver tacmag_app_package.h. */
#include "tacmag_app_package.h"

#include <stdio.h>
#include <string.h>

/* --- SHA-256 (FIPS 180-4) --------------------------------------- */

typedef struct {
    uint32_t h[8];
    uint64_t total_len;
    uint8_t block[64];
    size_t block_len;
} sha256_ctx_t;

static const uint32_t SHA_K[64] = {
    0x428a2f98u,0x71374491u,0xb5c0fbcfu,0xe9b5dba5u,0x3956c25bu,
    0x59f111f1u,0x923f82a4u,0xab1c5ed5u,0xd807aa98u,0x12835b01u,
    0x243185beu,0x550c7dc3u,0x72be5d74u,0x80deb1feu,0x9bdc06a7u,
    0xc19bf174u,0xe49b69c1u,0xefbe4786u,0x0fc19dc6u,0x240ca1ccu,
    0x2de92c6fu,0x4a7484aau,0x5cb0a9dcu,0x76f988dau,0x983e5152u,
    0xa831c66du,0xb00327c8u,0xbf597fc7u,0xc6e00bf3u,0xd5a79147u,
    0x06ca6351u,0x14292967u,0x27b70a85u,0x2e1b2138u,0x4d2c6dfcu,
    0x53380d13u,0x650a7354u,0x766a0abbu,0x81c2c92eu,0x92722c85u,
    0xa2bfe8a1u,0xa81a664bu,0xc24b8b70u,0xc76c51a3u,0xd192e819u,
    0xd6990624u,0xf40e3585u,0x106aa070u,0x19a4c116u,0x1e376c08u,
    0x2748774cu,0x34b0bcb5u,0x391c0cb3u,0x4ed8aa4au,0x5b9cca4fu,
    0x682e6ff3u,0x748f82eeu,0x78a5636fu,0x84c87814u,0x8cc70208u,
    0x90befffau,0xa4506cebu,0xbef9a3f7u,0xc67178f2u
};

#define ROTR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha256_block(sha256_ctx_t *ctx, const uint8_t *p)
{
    uint32_t w[64];
    uint32_t a, b, c, d, e, f, g, h;
    int i;
    for (i = 0; i < 16; i++)
        w[i] = ((uint32_t)p[i * 4] << 24) | ((uint32_t)p[i * 4 + 1] << 16) |
               ((uint32_t)p[i * 4 + 2] << 8) | (uint32_t)p[i * 4 + 3];
    for (i = 16; i < 64; i++) {
        uint32_t s0 = ROTR(w[i - 15], 7) ^ ROTR(w[i - 15], 18) ^
                      (w[i - 15] >> 3);
        uint32_t s1 = ROTR(w[i - 2], 17) ^ ROTR(w[i - 2], 19) ^
                      (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = ctx->h[0]; b = ctx->h[1]; c = ctx->h[2]; d = ctx->h[3];
    e = ctx->h[4]; f = ctx->h[5]; g = ctx->h[6]; h = ctx->h[7];
    for (i = 0; i < 64; i++) {
        uint32_t s1 = ROTR(e, 6) ^ ROTR(e, 11) ^ ROTR(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = h + s1 + ch + SHA_K[i] + w[i];
        uint32_t s0 = ROTR(a, 2) ^ ROTR(a, 13) ^ ROTR(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = s0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    ctx->h[0] += a; ctx->h[1] += b; ctx->h[2] += c; ctx->h[3] += d;
    ctx->h[4] += e; ctx->h[5] += f; ctx->h[6] += g; ctx->h[7] += h;
}

static void sha256_init(sha256_ctx_t *ctx)
{
    static const uint32_t h0[8] = {
        0x6a09e667u,0xbb67ae85u,0x3c6ef372u,0xa54ff53au,
        0x510e527fu,0x9b05688cu,0x1f83d9abu,0x5be0cd19u
    };
    memcpy(ctx->h, h0, sizeof(h0));
    ctx->total_len = 0;
    ctx->block_len = 0;
}

static void sha256_update(sha256_ctx_t *ctx, const uint8_t *data, size_t len)
{
    ctx->total_len += len;
    while (len) {
        size_t take = 64 - ctx->block_len;
        if (take > len) take = len;
        memcpy(ctx->block + ctx->block_len, data, take);
        ctx->block_len += take;
        data += take;
        len -= take;
        if (ctx->block_len == 64) {
            sha256_block(ctx, ctx->block);
            ctx->block_len = 0;
        }
    }
}

static void sha256_final(sha256_ctx_t *ctx, uint8_t out[32])
{
    uint64_t bits = ctx->total_len * 8u;
    uint8_t pad = 0x80;
    int i;
    sha256_update(ctx, &pad, 1);
    pad = 0;
    while (ctx->block_len != 56)
        sha256_update(ctx, &pad, 1);
    /* Longitud en bits, big-endian, sin contar el relleno: se
     * escribe a mano porque update ya sumó el padding a total. */
    for (i = 7; i >= 0; i--)
        ctx->block[ctx->block_len++] = (uint8_t)(bits >> (i * 8));
    sha256_block(ctx, ctx->block);
    for (i = 0; i < 8; i++) {
        out[i * 4]     = (uint8_t)(ctx->h[i] >> 24);
        out[i * 4 + 1] = (uint8_t)(ctx->h[i] >> 16);
        out[i * 4 + 2] = (uint8_t)(ctx->h[i] >> 8);
        out[i * 4 + 3] = (uint8_t)(ctx->h[i]);
    }
}

void tacmag_sha256(const uint8_t *data, size_t len, uint8_t out[32])
{
    sha256_ctx_t ctx;
    sha256_init(&ctx);
    if (len)
        sha256_update(&ctx, data, len);
    sha256_final(&ctx, out);
}

void tacmag_sha256_hex(const uint8_t *data, size_t len, char out[65])
{
    static const char hex[] = "0123456789abcdef";
    uint8_t digest[32];
    int i;
    tacmag_sha256(data, len, digest);
    for (i = 0; i < 32; i++) {
        out[i * 2] = hex[digest[i] >> 4];
        out[i * 2 + 1] = hex[digest[i] & 0xF];
    }
    out[64] = '\0';
}

/* Hash de manifiesto||payload sin copiarlos a un buffer común. */
static void hash_two(const uint8_t *a, size_t a_len,
                     const uint8_t *b, size_t b_len, char out[65])
{
    static const char hex[] = "0123456789abcdef";
    sha256_ctx_t ctx;
    uint8_t digest[32];
    int i;
    sha256_init(&ctx);
    sha256_update(&ctx, a, a_len);
    sha256_update(&ctx, b, b_len);
    sha256_final(&ctx, digest);
    for (i = 0; i < 32; i++) {
        out[i * 2] = hex[digest[i] >> 4];
        out[i * 2 + 1] = hex[digest[i] & 0xF];
    }
    out[64] = '\0';
}

/* --- Manifiesto -------------------------------------------------- */

const char *tacmag_pkg_status_name(tacmag_pkg_status_t status)
{
    switch (status) {
    case TACMAG_PKG_OK: return "ok";
    case TACMAG_PKG_ERR_FORMAT: return "formato inválido";
    case TACMAG_PKG_ERR_TOO_BIG: return "paquete demasiado grande";
    case TACMAG_PKG_ERR_HASH: return "hash no coincide (corrupto)";
    case TACMAG_PKG_ERR_API: return "api no soportada";
    case TACMAG_PKG_ERR_MANIFEST: return "manifiesto inválido";
    }
    return "error desconocido";
}

int tacmag_app_version_compare(const uint16_t a[3], const uint16_t b[3])
{
    int i;
    for (i = 0; i < 3; i++) {
        if (a[i] != b[i])
            return a[i] < b[i] ? -1 : 1;
    }
    return 0;
}

static bool valid_id(const char *id)
{
    size_t len = strlen(id), i;
    if (len == 0 || len > TACMAG_APP_ID_MAX)
        return false;
    if (id[0] == '-' || id[len - 1] == '-')
        return false;
    for (i = 0; i < len; i++) {
        char c = id[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
              c == '-'))
            return false;
    }
    return true;
}

static bool manifest_sane(const tacmag_app_manifest_t *m)
{
    int i;
    if (!valid_id(m->id))
        return false;
    if (strlen(m->name) > TACMAG_APP_NAME_MAX)
        return false;
    for (i = 0; m->name[i]; i++)
        if (m->name[i] == '\n' || m->name[i] == '\r' || m->name[i] == '=')
            return false;
    for (i = 0; i < 3; i++)
        if (m->version[i] > 9999u)
            return false;
    if (strcmp(m->entry, "main.lua") != 0)
        return false;
    if (m->capabilities & ~(TACMAG_PKG_CAP_BATTERY | TACMAG_PKG_CAP_SOUND |
                            TACMAG_PKG_CAP_RADIO | TACMAG_PKG_CAP_PRESENCE))
        return false;
    return true;
}

static int format_manifest(const tacmag_app_manifest_t *m,
                           char *out, size_t cap)
{
    char caps[48];
    int n;
    caps[0] = '\0';
    if (m->capabilities & TACMAG_PKG_CAP_BATTERY)
        strcat(caps, "battery");
    if (m->capabilities & TACMAG_PKG_CAP_SOUND) {
        if (caps[0]) strcat(caps, ",");
        strcat(caps, "sound");
    }
    if (m->capabilities & TACMAG_PKG_CAP_RADIO) {
        if (caps[0]) strcat(caps, ",");
        strcat(caps, "radio");
    }
    if (m->capabilities & TACMAG_PKG_CAP_PRESENCE) {
        if (caps[0]) strcat(caps, ",");
        strcat(caps, "presence");
    }
    n = snprintf(out, cap,
                 "id=%s\nname=%s\nversion=%u.%u.%u\napi=%u\n"
                 "entry=%s\ncapabilities=%s\n",
                 m->id, m->name, m->version[0], m->version[1],
                 m->version[2], m->api, m->entry, caps);
    if (n < 0 || (size_t)n >= cap)
        return -1;
    return n;
}

tacmag_pkg_status_t tacmag_app_package_build(
    const tacmag_app_manifest_t *manifest,
    const char *payload, size_t payload_len,
    uint8_t *out, size_t out_cap, size_t *out_len)
{
    char manifest_text[TACMAG_APP_MAX_MANIFEST];
    char hash[65];
    int manifest_len, header_len;
    if (!manifest || !payload || !out)
        return TACMAG_PKG_ERR_FORMAT;
    if (!manifest_sane(manifest))
        return TACMAG_PKG_ERR_MANIFEST;
    if (manifest->api != TACMAG_APP_API_VERSION)
        return TACMAG_PKG_ERR_API;
    if (payload_len == 0 || payload_len > TACMAG_APP_MAX_PAYLOAD)
        return TACMAG_PKG_ERR_TOO_BIG;
    manifest_len = format_manifest(manifest, manifest_text,
                                   sizeof(manifest_text));
    if (manifest_len < 0)
        return TACMAG_PKG_ERR_TOO_BIG;
    hash_two((const uint8_t *)manifest_text, (size_t)manifest_len,
             (const uint8_t *)payload, payload_len, hash);
    header_len = snprintf((char *)out, out_cap,
                          "TACMAG-APP 1\nmanifest-length: %d\n"
                          "payload-length: %u\nsha256: %s\n\n",
                          manifest_len, (unsigned)payload_len, hash);
    if (header_len < 0 ||
        (size_t)header_len + (size_t)manifest_len + payload_len > out_cap)
        return TACMAG_PKG_ERR_TOO_BIG;
    memcpy(out + header_len, manifest_text, (size_t)manifest_len);
    memcpy(out + header_len + manifest_len, payload, payload_len);
    if (out_len)
        *out_len = (size_t)header_len + (size_t)manifest_len + payload_len;
    return TACMAG_PKG_OK;
}

/* Lee una línea "clave: valor" de la cabecera; avanza *pos. */
static bool header_line(const uint8_t *buf, size_t len, size_t *pos,
                        const char *key, char *value, size_t value_cap)
{
    size_t key_len = strlen(key), start, i, value_len;
    if (*pos + key_len + 2 > len ||
        memcmp(buf + *pos, key, key_len) != 0 ||
        buf[*pos + key_len] != ':' || buf[*pos + key_len + 1] != ' ')
        return false;
    start = *pos + key_len + 2;
    i = start;
    while (i < len && buf[i] != '\n')
        i++;
    if (i >= len)
        return false;
    value_len = i - start;
    if (value_len == 0 || value_len >= value_cap)
        return false;
    memcpy(value, buf + start, value_len);
    value[value_len] = '\0';
    *pos = i + 1;
    return true;
}

static bool parse_uint(const char *text, unsigned *out)
{
    unsigned value = 0;
    size_t i;
    if (!text[0])
        return false;
    for (i = 0; text[i]; i++) {
        if (text[i] < '0' || text[i] > '9')
            return false;
        value = value * 10u + (unsigned)(text[i] - '0');
        if (value > 100000000u)
            return false;
    }
    *out = value;
    return true;
}

static bool parse_version(const char *text, uint16_t version[3])
{
    int part = 0;
    unsigned value = 0;
    bool any = false;
    size_t i;
    for (i = 0;; i++) {
        char c = text[i];
        if (c >= '0' && c <= '9') {
            value = value * 10u + (unsigned)(c - '0');
            if (value > 9999u)
                return false;
            any = true;
        } else if (c == '.' || c == '\0') {
            if (!any || part > 2)
                return false;
            version[part++] = (uint16_t)value;
            value = 0;
            any = false;
            if (c == '\0')
                break;
        } else {
            return false;
        }
    }
    return part == 3;
}

static bool parse_capabilities(const char *text, uint16_t *out)
{
    *out = 0;
    if (!text[0])
        return true;
    for (;;) {
        const char *comma = strchr(text, ',');
        size_t len = comma ? (size_t)(comma - text) : strlen(text);
        uint16_t bit;
        if (len == 7 && memcmp(text, "battery", 7) == 0)
            bit = TACMAG_PKG_CAP_BATTERY;
        else if (len == 5 && memcmp(text, "sound", 5) == 0)
            bit = TACMAG_PKG_CAP_SOUND;
        else if (len == 5 && memcmp(text, "radio", 5) == 0)
            bit = TACMAG_PKG_CAP_RADIO;
        else if (len == 8 && memcmp(text, "presence", 8) == 0)
            bit = TACMAG_PKG_CAP_PRESENCE;
        else
            return false;
        if (*out & bit)
            return false; /* duplicada */
        *out |= bit;
        if (!comma)
            return true;
        text = comma + 1;
        if (!text[0])
            return false;
    }
}

static tacmag_pkg_status_t parse_manifest(const uint8_t *buf, size_t len,
                                          tacmag_app_manifest_t *m)
{
    bool seen_id = false, seen_name = false, seen_version = false,
         seen_api = false, seen_entry = false, seen_caps = false;
    size_t pos = 0;
    memset(m, 0, sizeof(*m));
    while (pos < len) {
        size_t line_end = pos, eq, key_len, value_len;
        char value[64];
        while (line_end < len && buf[line_end] != '\n')
            line_end++;
        if (line_end >= len)
            return TACMAG_PKG_ERR_MANIFEST; /* sin \n final */
        eq = pos;
        while (eq < line_end && buf[eq] != '=')
            eq++;
        if (eq >= line_end)
            return TACMAG_PKG_ERR_MANIFEST;
        key_len = eq - pos;
        value_len = line_end - eq - 1;
        if (value_len >= sizeof(value))
            return TACMAG_PKG_ERR_MANIFEST;
        memcpy(value, buf + eq + 1, value_len);
        value[value_len] = '\0';
        if (key_len == 2 && memcmp(buf + pos, "id", 2) == 0) {
            if (seen_id || value_len > TACMAG_APP_ID_MAX)
                return TACMAG_PKG_ERR_MANIFEST;
            seen_id = true;
            memcpy(m->id, value, value_len + 1);
        } else if (key_len == 4 && memcmp(buf + pos, "name", 4) == 0) {
            if (seen_name || value_len > TACMAG_APP_NAME_MAX)
                return TACMAG_PKG_ERR_MANIFEST;
            seen_name = true;
            memcpy(m->name, value, value_len + 1);
        } else if (key_len == 7 && memcmp(buf + pos, "version", 7) == 0) {
            if (seen_version || !parse_version(value, m->version))
                return TACMAG_PKG_ERR_MANIFEST;
            seen_version = true;
        } else if (key_len == 3 && memcmp(buf + pos, "api", 3) == 0) {
            unsigned api;
            if (seen_api || !parse_uint(value, &api) || api > 9999u)
                return TACMAG_PKG_ERR_MANIFEST;
            seen_api = true;
            m->api = (uint16_t)api;
        } else if (key_len == 5 && memcmp(buf + pos, "entry", 5) == 0) {
            if (seen_entry || value_len >= sizeof(m->entry))
                return TACMAG_PKG_ERR_MANIFEST;
            seen_entry = true;
            memcpy(m->entry, value, value_len + 1);
        } else if (key_len == 12 &&
                   memcmp(buf + pos, "capabilities", 12) == 0) {
            if (seen_caps || !parse_capabilities(value, &m->capabilities))
                return TACMAG_PKG_ERR_MANIFEST;
            seen_caps = true;
        } else {
            return TACMAG_PKG_ERR_MANIFEST; /* clave desconocida v1 */
        }
        pos = line_end + 1;
    }
    if (!seen_id || !seen_version || !seen_api || !seen_entry)
        return TACMAG_PKG_ERR_MANIFEST;
    if (!manifest_sane(m))
        return TACMAG_PKG_ERR_MANIFEST;
    if (m->api != TACMAG_APP_API_VERSION)
        return TACMAG_PKG_ERR_API;
    return TACMAG_PKG_OK;
}

tacmag_pkg_status_t tacmag_app_package_parse(
    const uint8_t *buf, size_t len,
    tacmag_app_manifest_t *manifest_out,
    const uint8_t **payload_out, size_t *payload_len_out)
{
    static const char magic[] = "TACMAG-APP 1\n";
    char value[80], expected_hash[65], actual_hash[65];
    unsigned manifest_len, payload_len;
    size_t pos = sizeof(magic) - 1;
    tacmag_pkg_status_t status;
    if (!buf || len < pos || memcmp(buf, magic, pos) != 0)
        return TACMAG_PKG_ERR_FORMAT;
    if (!header_line(buf, len, &pos, "manifest-length",
                     value, sizeof(value)) ||
        !parse_uint(value, &manifest_len))
        return TACMAG_PKG_ERR_FORMAT;
    if (!header_line(buf, len, &pos, "payload-length",
                     value, sizeof(value)) ||
        !parse_uint(value, &payload_len))
        return TACMAG_PKG_ERR_FORMAT;
    if (!header_line(buf, len, &pos, "sha256",
                     expected_hash, sizeof(expected_hash)) ||
        strlen(expected_hash) != 64)
        return TACMAG_PKG_ERR_FORMAT;
    if (pos >= len || buf[pos] != '\n')
        return TACMAG_PKG_ERR_FORMAT;
    pos++;
    if (manifest_len == 0 || manifest_len > TACMAG_APP_MAX_MANIFEST ||
        payload_len == 0 || payload_len > TACMAG_APP_MAX_PAYLOAD)
        return TACMAG_PKG_ERR_TOO_BIG;
    if (pos + manifest_len + payload_len != len)
        return TACMAG_PKG_ERR_FORMAT; /* truncado o con cola extra */
    hash_two(buf + pos, manifest_len,
             buf + pos + manifest_len, payload_len, actual_hash);
    if (strcmp(actual_hash, expected_hash) != 0)
        return TACMAG_PKG_ERR_HASH;
    status = parse_manifest(buf + pos, manifest_len, manifest_out);
    if (status != TACMAG_PKG_OK)
        return status;
    if (payload_out)
        *payload_out = buf + pos + manifest_len;
    if (payload_len_out)
        *payload_len_out = payload_len;
    return TACMAG_PKG_OK;
}
