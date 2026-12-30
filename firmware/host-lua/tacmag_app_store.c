/* Almacén de apps simulado: ver tacmag_app_store.h. */
#include "tacmag_app_store.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define META_SIZE   128u
#define META_COUNT  2u
#define SLOT_HEADER 16u
static const char SLOT_MAGIC[8] = {'T','M','A','P','P','1','\0','\0'};
static const char META_MAGIC[8] = {'T','M','M','E','T','A','1','\0'};

static size_t image_size(void)
{
    return META_SIZE * META_COUNT +
           TACMAG_STORE_SLOTS * TACMAG_STORE_SLOT_SIZE;
}

static uint8_t *slot_ptr(tacmag_app_store_t *store, unsigned slot)
{
    return store->image + META_SIZE * META_COUNT +
           slot * TACMAG_STORE_SLOT_SIZE;
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool persist(tacmag_app_store_t *store)
{
    FILE *f;
    bool ok;
    if (!store->path[0])
        return true;
    f = fopen(store->path, "wb");
    if (!f)
        return false;
    ok = fwrite(store->image, 1, store->image_len, f) == store->image_len;
    if (fclose(f) != 0)
        ok = false;
    return ok;
}

/* --- Meta (app activa) ------------------------------------------- */

static bool meta_read(tacmag_app_store_t *store, unsigned idx,
                      uint32_t *generation, char *id, size_t id_cap)
{
    const uint8_t *meta = store->image + idx * META_SIZE;
    uint8_t digest[32];
    if (memcmp(meta, META_MAGIC, 8) != 0)
        return false;
    tacmag_sha256(meta, 44, digest);
    if (memcmp(meta + 44, digest, 16) != 0)
        return false; /* corrupto: manda el otro registro */
    *generation = get_u32(meta + 8);
    if (id && id_cap) {
        snprintf(id, id_cap, "%s", (const char *)meta + 12);
    }
    return true;
}

static bool meta_write(tacmag_app_store_t *store, const char *id)
{
    uint32_t generation = store->meta_generation + 1;
    uint8_t *meta = store->image + (generation % META_COUNT) * META_SIZE;
    uint8_t digest[32];
    memset(meta, 0, META_SIZE);
    memcpy(meta, META_MAGIC, 8);
    put_u32(meta + 8, generation);
    if (id)
        snprintf((char *)meta + 12, 32, "%s", id);
    tacmag_sha256(meta, 44, digest);
    memcpy(meta + 44, digest, 16);
    store->meta_generation = generation;
    return persist(store);
}

bool tacmag_app_store_active_id(tacmag_app_store_t *store,
                                char *out, size_t out_cap)
{
    unsigned i;
    uint32_t best_gen = 0;
    char best_id[32] = "";
    bool found = false;
    for (i = 0; i < META_COUNT; i++) {
        uint32_t gen;
        char id[32];
        if (meta_read(store, i, &gen, id, sizeof(id)) &&
            (!found || gen > best_gen)) {
            found = true;
            best_gen = gen;
            snprintf(best_id, sizeof(best_id), "%s", id);
        }
    }
    if (!found || !best_id[0])
        return false;
    if (out && out_cap)
        snprintf(out, out_cap, "%s", best_id);
    return true;
}

tacmag_store_status_t tacmag_app_store_set_active(
    tacmag_app_store_t *store, const char *id)
{
    if (id && !tacmag_app_store_find(store, id, NULL))
        return TACMAG_STORE_ERR_NOT_FOUND;
    return meta_write(store, id) ? TACMAG_STORE_OK : TACMAG_STORE_ERR_IO;
}

/* --- Init --------------------------------------------------------- */

static bool store_alloc(tacmag_app_store_t *store)
{
    memset(store, 0, sizeof(*store));
    store->image_len = image_size();
    store->image = (uint8_t *)calloc(1, store->image_len);
    store->rx_buf = (uint8_t *)malloc(TACMAG_APP_MAX_PACKAGE);
    if (!store->image || !store->rx_buf) {
        tacmag_app_store_close(store);
        return false;
    }
    return true;
}

static void recover_generation(tacmag_app_store_t *store)
{
    unsigned i;
    store->meta_generation = 0;
    for (i = 0; i < META_COUNT; i++) {
        uint32_t gen;
        if (meta_read(store, i, &gen, NULL, 0) &&
            gen > store->meta_generation)
            store->meta_generation = gen;
    }
}

bool tacmag_app_store_init_memory(tacmag_app_store_t *store)
{
    return store_alloc(store);
}

bool tacmag_app_store_init_file(tacmag_app_store_t *store,
                                const char *path)
{
    FILE *f;
    if (!store_alloc(store))
        return false;
    snprintf(store->path, sizeof(store->path), "%s", path);
    f = fopen(path, "rb");
    if (!f)
        return persist(store); /* primera vez: flash vacía */
    if (fread(store->image, 1, store->image_len, f) != store->image_len ||
        fgetc(f) != EOF) {
        /* Tamaño inesperado: no borrar un catálogo a ciegas. */
        fclose(f);
        tacmag_app_store_close(store);
        return false;
    }
    fclose(f);
    recover_generation(store);
    return true;
}

void tacmag_app_store_close(tacmag_app_store_t *store)
{
    free(store->image);
    free(store->rx_buf);
    memset(store, 0, sizeof(*store));
}

/* --- Slots y catálogo ---------------------------------------------- */

static bool slot_entry(tacmag_app_store_t *store, unsigned slot,
                       tacmag_store_entry_t *entry)
{
    uint8_t *ptr = slot_ptr(store, slot);
    uint32_t len;
    if (memcmp(ptr, SLOT_MAGIC, 8) != 0)
        return false;
    len = get_u32(ptr + 8);
    if (len == 0 || len > TACMAG_APP_MAX_PACKAGE)
        return false;
    if (tacmag_app_package_parse(ptr + SLOT_HEADER, len,
                                 &entry->manifest, NULL, NULL) !=
        TACMAG_PKG_OK)
        return false; /* a medio escribir o corrupto: invisible */
    entry->slot = slot;
    entry->package_len = len;
    entry->active = false;
    return true;
}

unsigned tacmag_app_store_catalog(tacmag_app_store_t *store,
                                  tacmag_store_entry_t *entries,
                                  unsigned max_entries)
{
    unsigned slot, count = 0, i;
    char active[32] = "";
    bool has_active = tacmag_app_store_active_id(store, active,
                                                 sizeof(active));
    for (slot = 0; slot < TACMAG_STORE_SLOTS; slot++) {
        tacmag_store_entry_t entry;
        bool duplicate = false;
        if (!slot_entry(store, slot, &entry))
            continue;
        /* Duplicado transitorio de una actualización cortada:
         * manda la versión mayor. */
        for (i = 0; i < count; i++) {
            if (strcmp(entries[i].manifest.id, entry.manifest.id) == 0) {
                if (tacmag_app_version_compare(entry.manifest.version,
                                               entries[i].manifest.version) > 0)
                    entries[i] = entry;
                duplicate = true;
                break;
            }
        }
        if (!duplicate && count < max_entries)
            entries[count++] = entry;
    }
    for (i = 0; i < count; i++)
        entries[i].active = has_active &&
            strcmp(entries[i].manifest.id, active) == 0;
    return count;
}

bool tacmag_app_store_find(tacmag_app_store_t *store, const char *id,
                           tacmag_store_entry_t *entry_out)
{
    tacmag_store_entry_t entries[TACMAG_STORE_SLOTS];
    unsigned count = tacmag_app_store_catalog(store, entries,
                                              TACMAG_STORE_SLOTS);
    unsigned i;
    for (i = 0; i < count; i++) {
        if (strcmp(entries[i].manifest.id, id) == 0) {
            if (entry_out)
                *entry_out = entries[i];
            return true;
        }
    }
    return false;
}

bool tacmag_app_store_read(tacmag_app_store_t *store, const char *id,
                           uint8_t *out, size_t out_cap, size_t *out_len)
{
    tacmag_store_entry_t entry;
    if (!tacmag_app_store_find(store, id, &entry) ||
        entry.package_len > out_cap)
        return false;
    memcpy(out, slot_ptr(store, entry.slot) + SLOT_HEADER,
           entry.package_len);
    if (out_len)
        *out_len = entry.package_len;
    return true;
}

tacmag_store_status_t tacmag_app_store_install(
    tacmag_app_store_t *store, const uint8_t *package, size_t len,
    bool force, tacmag_pkg_status_t *pkg_status)
{
    tacmag_app_manifest_t manifest;
    tacmag_pkg_status_t status;
    tacmag_store_entry_t existing;
    bool has_existing;
    unsigned slot;
    int free_slot = -1;
    status = tacmag_app_package_parse(package, len, &manifest, NULL, NULL);
    if (pkg_status)
        *pkg_status = status;
    if (status != TACMAG_PKG_OK)
        return TACMAG_STORE_ERR_PACKAGE;
    has_existing = tacmag_app_store_find(store, manifest.id, &existing);
    if (has_existing && !force &&
        tacmag_app_version_compare(manifest.version,
                                   existing.manifest.version) < 0)
        return TACMAG_STORE_ERR_DOWNGRADE;
    if (!has_existing) {
        tacmag_store_entry_t entries[TACMAG_STORE_SLOTS];
        if (tacmag_app_store_catalog(store, entries,
                                     TACMAG_STORE_SLOTS) >=
            TACMAG_STORE_MAX_APPS)
            return TACMAG_STORE_ERR_FULL;
    }
    for (slot = 0; slot < TACMAG_STORE_SLOTS; slot++) {
        tacmag_store_entry_t entry;
        if (!slot_entry(store, slot, &entry)) {
            free_slot = (int)slot;
            break;
        }
    }
    if (free_slot < 0)
        return TACMAG_STORE_ERR_FULL;
    /* Escribir el nuevo entero antes de borrar el viejo: si la
     * escritura se corta, el catálogo sigue viendo el anterior. */
    {
        uint8_t *ptr = slot_ptr(store, (unsigned)free_slot);
        memset(ptr, 0, SLOT_HEADER);
        memcpy(ptr, SLOT_MAGIC, 8);
        put_u32(ptr + 8, (uint32_t)len);
        memcpy(ptr + SLOT_HEADER, package, len);
    }
    if (!persist(store))
        return TACMAG_STORE_ERR_IO;
    if (has_existing && existing.slot != (unsigned)free_slot) {
        memset(slot_ptr(store, existing.slot), 0, SLOT_HEADER);
        if (!persist(store))
            return TACMAG_STORE_ERR_IO;
    }
    return TACMAG_STORE_OK;
}

tacmag_store_status_t tacmag_app_store_remove(tacmag_app_store_t *store,
                                              const char *id)
{
    unsigned slot;
    bool removed = false;
    char active[32] = "";
    for (slot = 0; slot < TACMAG_STORE_SLOTS; slot++) {
        tacmag_store_entry_t entry;
        if (slot_entry(store, slot, &entry) &&
            strcmp(entry.manifest.id, id) == 0) {
            memset(slot_ptr(store, slot), 0, SLOT_HEADER);
            removed = true;
        }
    }
    if (!removed)
        return TACMAG_STORE_ERR_NOT_FOUND;
    if (!persist(store))
        return TACMAG_STORE_ERR_IO;
    if (tacmag_app_store_active_id(store, active, sizeof(active)) &&
        strcmp(active, id) == 0)
        meta_write(store, NULL);
    return TACMAG_STORE_OK;
}

/* --- Recepción USB simulada ---------------------------------------- */

tacmag_store_status_t tacmag_app_store_usb_begin(
    tacmag_app_store_t *store, size_t total_len)
{
    if (store->rx_active)
        return TACMAG_STORE_ERR_STATE;
    if (total_len == 0 || total_len > TACMAG_APP_MAX_PACKAGE)
        return TACMAG_STORE_ERR_PACKAGE;
    store->rx_active = true;
    store->rx_len = 0;
    store->rx_expected = total_len;
    return TACMAG_STORE_OK;
}

tacmag_store_status_t tacmag_app_store_usb_feed(
    tacmag_app_store_t *store, const uint8_t *chunk, size_t len)
{
    if (!store->rx_active)
        return TACMAG_STORE_ERR_STATE;
    if (store->rx_len + len > store->rx_expected) {
        tacmag_app_store_usb_abort(store);
        return TACMAG_STORE_ERR_STATE; /* más de lo anunciado */
    }
    memcpy(store->rx_buf + store->rx_len, chunk, len);
    store->rx_len += len;
    return TACMAG_STORE_OK;
}

tacmag_store_status_t tacmag_app_store_usb_commit(
    tacmag_app_store_t *store, bool force,
    tacmag_pkg_status_t *pkg_status, char *id_out, size_t id_cap)
{
    tacmag_app_manifest_t manifest;
    tacmag_store_status_t status;
    if (!store->rx_active)
        return TACMAG_STORE_ERR_STATE;
    if (store->rx_len != store->rx_expected) {
        tacmag_app_store_usb_abort(store);
        return TACMAG_STORE_ERR_STATE; /* transferencia incompleta */
    }
    if (id_out && id_cap &&
        tacmag_app_package_parse(store->rx_buf, store->rx_len,
                                 &manifest, NULL, NULL) == TACMAG_PKG_OK)
        snprintf(id_out, id_cap, "%s", manifest.id);
    status = tacmag_app_store_install(store, store->rx_buf,
                                      store->rx_len, force, pkg_status);
    tacmag_app_store_usb_abort(store);
    return status;
}

void tacmag_app_store_usb_abort(tacmag_app_store_t *store)
{
    store->rx_active = false;
    store->rx_len = 0;
    store->rx_expected = 0;
}

void tacmag_app_store_test_corrupt(tacmag_app_store_t *store, size_t offset)
{
    if (offset < store->image_len)
        store->image[offset] ^= 0xFFu;
    persist(store);
}
