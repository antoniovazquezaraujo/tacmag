#ifndef TACMAG_FILES_H
#define TACMAG_FILES_H

#include "tacmag_master.h"
#include "tacmag_app_package.h"

/* Dos directorios y cuatro ranuras, una siempre libre para actualizar. */
#define TM_SECTOR 4096u
#define TM_SLOT (17u * TM_SECTOR)
#define TM_APPS 3u
#define TM_STORAGE (2u * TM_SECTOR + (TM_APPS + 1u) * TM_SLOT)
#define TM_NONE 255u
#define TM_FILE_TIMEOUT 15000u

typedef enum {
    TM_OK,
    TM_BAD,
    TM_BUSY,
    TM_OFFSET,
    TM_HASH,
    TM_PACKAGE,
    TM_FULL,
    TM_IO,
    TM_MISSING,
    TM_RUNTIME
} tm_status_t;

typedef struct {
    const uint8_t *base;
    void *ctx;
    /* Sustituye sectores completos. Los datos se leen después por base. */
    bool (*write)(void *, unsigned offset, const uint8_t *, size_t);
    bool (*launch)(void *, const uint8_t *, size_t);
    void (*stop)(void *);
} tm_files_hal_t;

typedef struct {
    tm_files_hal_t hal;
    unsigned generation, count, active;
    bool recovery; /* hay datos pero ningún directorio válido */
    unsigned slot[TM_APPS], length[TM_APPS];
    tacmag_app_manifest_t app[TM_APPS];
    uint32_t owner, session, last, expected, received;
    uint8_t digest[32], buffer[TACMAG_APP_MAX_PACKAGE];
    uint32_t done_owner, done_session;
    uint8_t done_type;
} tm_files_t;

bool tm_files_init(tm_files_t *, tacmag_master_t *, const tm_files_hal_t *);
bool tm_files_boot(tm_files_t *);
void tm_files_poll(tm_files_t *, uint32_t now, bool coordinator);
#endif
