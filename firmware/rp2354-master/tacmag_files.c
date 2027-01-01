#include "tacmag_files.h"
#include <string.h>

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static void put32(uint8_t *p, uint32_t n)
{
    for (unsigned i = 0; i < 4; i++)
        p[i] = (uint8_t)(n >> (8 * i));
}

static unsigned address(unsigned slot)
{
    return 2 * TM_SECTOR + slot * TM_SLOT;
}

static const uint8_t *package(const tm_files_t *s, unsigned i)
{
    return s->hal.base + address(s->slot[i]);
}

/* Directorio de 256 bytes. Cada registro referencia datos ya verificados.
 * La copia anterior sigue siendo la única válida durante una escritura. */
static bool recover(tm_files_t *s, unsigned bank)
{
    const uint8_t *p = s->hal.base + bank * TM_SECTOR;
    uint8_t digest[32];
    unsigned count = p[8], active = p[9], generation = get32(p + 4);
    if (memcmp(p, "TMF1", 4) || count > TM_APPS || !generation ||
        (generation & 1u) != bank || (active != TM_NONE && active >= count))
        return false;
    tacmag_sha256(p, 224, digest);
    if (memcmp(p + 224, digest, 32))
        return false;
    for (unsigned i = 0; i < count; i++) {
        const uint8_t *entry = p + 16 + 40 * i;
        unsigned slot = entry[0], len = get32(entry + 4);
        if (slot > TM_APPS || !len || len > TACMAG_APP_MAX_PACKAGE)
            return false;
        const uint8_t *data = s->hal.base + address(slot);
        tacmag_sha256(data, len, digest);
        if (memcmp(entry + 8, digest, 32) ||
            tacmag_app_package_parse(data, len, &s->app[i], NULL, NULL) !=
                TACMAG_PKG_OK)
            return false;
        s->slot[i] = slot;
        s->length[i] = len;
    }
    s->generation = generation;
    s->count = count;
    s->active = active;
    return true;
}

static bool publish(tm_files_t *s, unsigned active)
{
    uint8_t page[256] = {0};
    unsigned gen = s->generation + 1, offset = (gen & 1u) * TM_SECTOR;
    memcpy(page, "TMF1", 4);
    put32(page + 4, gen);
    page[8] = (uint8_t)s->count;
    page[9] = (uint8_t)active;
    for (unsigned i = 0; i < s->count; i++) {
        uint8_t *entry = page + 16 + 40 * i;
        entry[0] = (uint8_t)s->slot[i];
        put32(entry + 4, s->length[i]);
        tacmag_sha256(package(s, i), s->length[i], entry + 8);
    }
    tacmag_sha256(page, 224, page + 224);
    if (!gen || !s->hal.write(s->hal.ctx, offset, page, sizeof(page)) ||
        memcmp(s->hal.base + offset, page, sizeof(page)))
        return false;
    s->recovery = false;
    s->generation = gen;
    s->active = active;
    return true;
}

bool tm_files_boot(tm_files_t *s)
{
    if (s->active < s->count &&
        s->hal.launch(s->hal.ctx, package(s, s->active), s->length[s->active]))
        return true;
    /* La candidata ya pudo arrancar antes de fallar la publicación. */
    if (s->hal.stop)
        s->hal.stop(s->hal.ctx);
    return false;
}

static unsigned find(const tm_files_t *s, const char *id)
{
    for (unsigned i = 0; i < s->count; i++)
        if (!strcmp(id, s->app[i].id))
            return i;
    return s->count;
}

static tm_status_t install(tm_files_t *s)
{
    tacmag_app_manifest_t app;
    uint8_t digest[32];
    tacmag_sha256(s->buffer, s->expected, digest);
    if (memcmp(digest, s->digest, 32))
        return TM_HASH;
    if (tacmag_app_package_parse(s->buffer, s->expected, &app, NULL, NULL) !=
        TACMAG_PKG_OK)
        return TM_PACKAGE;
    unsigned i = find(s, app.id);
    if (i >= TM_APPS)
        return TM_FULL;
    if (i < s->count && s->length[i] == s->expected &&
        !memcmp(package(s, i), s->buffer, s->expected))
        return TM_OK;
    if (i < s->count &&
        tacmag_app_version_compare(app.version, s->app[i].version) < 0)
        return TM_PACKAGE;
    unsigned used = 0, slot = 0;
    for (unsigned j = 0; j < s->count; j++)
        used |= 1u << s->slot[j];
    while (used & (1u << slot))
        slot++;
    unsigned offset = address(slot);
    if (!s->hal.write(s->hal.ctx, offset, s->buffer, s->expected) ||
        memcmp(s->hal.base + offset, s->buffer, s->expected))
        return TM_IO;

    /* Actualizar la app activa obliga a cargarla antes de cambiar el índice. */
    if (s->active == i && !s->hal.launch(s->hal.ctx, s->buffer, s->expected)) {
        tm_files_boot(s);
        return TM_RUNTIME;
    }
    unsigned old_slot = s->slot[i], old_len = s->length[i],
             old_count = s->count;
    if (i == s->count)
        s->count++;
    s->slot[i] = slot;
    s->length[i] = s->expected;
    if (!publish(s, s->active)) {
        s->count = old_count;
        s->slot[i] = old_slot;
        s->length[i] = old_len;
        if (i == s->active)
            tm_files_boot(s);
        return TM_IO;
    }
    s->app[i] = app;
    return TM_OK;
}

void tm_files_poll(tm_files_t *s, uint32_t now, bool coordinator)
{
    if (!coordinator || now - s->last >= TM_FILE_TIMEOUT)
        s->owner = 0;
}

/* Una petición por respuesta. El PC reintenta con secuencia de enlace nueva,
 * mismo origen, sesión y offset. La cabecera de respuesta ocupa seis bytes. */
static uint8_t request(void *ctx, const tacmag_frame_t *f, uint32_t now,
                       uint8_t *out)
{
    tm_files_t *s = ctx;
    const uint8_t *p = f->payload;
    unsigned n = f->payload_len;
    if (n < 4 || !(get32(p)))
        return 0;
    uint32_t sid = get32(p);
    memcpy(out, p, 4);
    out[4] = f->type;
    out[5] = TM_BAD;
    tm_files_poll(s, now, true);
    bool mine = s->owner == f->src && s->session == sid;
    if (s->owner && !mine) {
        out[5] = TM_BUSY;
        return 6;
    }
    if (s->done_owner == f->src && s->done_session == sid) {
        if (s->done_type == f->type)
            out[5] = TM_OK;
        return 6;
    }
    if (f->type == TACMAG_MSG_FILE_BEGIN && n == 40) {
        unsigned size = get32(p + 4);
        if (!size || size > sizeof(s->buffer))
            return 6;
        if (mine && (size != s->expected || memcmp(p + 8, s->digest, 32)))
            return 6;
        if (!mine) {
            s->owner = f->src;
            s->session = sid;
            s->expected = size;
            s->received = 0;
            memcpy(s->digest, p + 8, 32);
        }
    } else if (f->type == TACMAG_MSG_FILE_DATA && mine && n > 8) {
        uint32_t pos = get32(p + 4), bytes = n - 8;
        if (pos > s->received || bytes > s->expected - pos ||
            (pos < s->received && (bytes > s->received - pos ||
                                   memcmp(s->buffer + pos, p + 8, bytes)))) {
            out[5] = TM_OFFSET;
            put32(out + 6, s->received);
            return 10;
        }
        if (pos == s->received) {
            memcpy(s->buffer + pos, p + 8, bytes);
            s->received += bytes;
        }
    } else if (f->type == TACMAG_MSG_FILE_END && mine && n == 4) {
        if (s->received != s->expected) {
            out[5] = TM_OFFSET;
            return 6;
        }
        out[5] = install(s);
        s->owner = 0;
    } else if (f->type == TACMAG_MSG_FILE_CANCEL && mine && n == 4) {
        s->owner = 0;
        out[5] = TM_OK;
    } else if (f->type == TACMAG_MSG_FILE_LIST && n == 5) {
        unsigned i = p[4];
        if (i >= s->count) {
            out[5] = TM_MISSING;
            return 6;
        }
        out[5] = TM_OK;
        out[6] = s->active == i;
        put32(out + 7, s->length[i]);
        for (unsigned k = 0; k < 3; k++) {
            out[11 + 2 * k] = (uint8_t)s->app[i].version[k];
            out[12 + 2 * k] = (uint8_t)(s->app[i].version[k] >> 8);
        }
        size_t len = strlen(s->app[i].id);
        memcpy(out + 17, s->app[i].id, len);
        return (uint8_t)(17 + len);
    } else if (f->type == TACMAG_MSG_FILE_GET && n == 9) {
        unsigned i = p[4], pos = get32(p + 5);
        if (i >= s->count) {
            out[5] = TM_MISSING;
            return 6;
        }
        if (pos == UINT32_MAX) {
            out[5] = TM_OK;
            put32(out + 6, s->length[i]);
            tacmag_sha256(package(s, i), s->length[i], out + 10);
            return 42;
        }
        if (pos >= s->length[i])
            return 6;
        unsigned bytes = s->length[i] - pos;
        if (bytes > 38)
            bytes = 38;
        out[5] = TM_OK;
        put32(out + 6, pos);
        memcpy(out + 10, package(s, i) + pos, bytes);
        return (uint8_t)(10 + bytes);
    } else if (f->type == TACMAG_MSG_FILE_ACTIVATE && !s->owner && n > 4 &&
               n <= 4 + TACMAG_APP_ID_MAX && !memchr(p + 4, 0, n - 4)) {
        char id[TACMAG_APP_ID_MAX + 1] = {0};
        memcpy(id, p + 4, n - 4);
        unsigned i = find(s, id);
        if (i >= s->count) {
            out[5] = TM_MISSING;
            return 6;
        }
        if (!s->hal.launch(s->hal.ctx, package(s, i), s->length[i]))
            out[5] = TM_RUNTIME;
        else if (!publish(s, i))
            out[5] = TM_IO;
        else
            out[5] = TM_OK;
        if (out[5] != TM_OK)
            tm_files_boot(s);
    } else
        return 6;
    s->last = now;
    if (s->owner) {
        out[5] = TM_OK;
        put32(out + 6, s->received);
        return 10;
    }
    if (out[5] == TM_OK) {
        s->done_owner = f->src;
        s->done_session = sid;
        s->done_type = f->type;
    }
    return 6;
}

bool tm_files_init(tm_files_t *s, tacmag_master_t *master,
                   const tm_files_hal_t *hal)
{
    if (!hal || !hal->base || !hal->write || !hal->launch || !hal->stop)
        return false;
    memset(s, 0, sizeof(*s));
    s->hal = *hal;
    s->active = TM_NONE;
    unsigned first = get32(hal->base + TM_SECTOR + 4) > get32(hal->base + 4);
    if (!recover(s, first) && !recover(s, 1 - first)) {
        for (unsigned i = 0; i < TM_STORAGE; i++) {
            if (hal->base[i] != 0xff) {
                s->recovery = true;
                break;
            }
        }
    }
    master->file_ctx = s;
    master->file_request = request;
    return true;
}
