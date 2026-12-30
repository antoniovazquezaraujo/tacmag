/*
 * TacMag — almacén de apps simulado + recepción USB simulada.
 *
 * Simula lo que en placa será flash + USB CDC:
 *  - 8 slots de paquete (uno siempre libre como colchón para
 *    actualizar sin perder la versión anterior si la escritura
 *    se corta a mitad: catálogo máximo 7 apps);
 *  - el catálogo se deriva escaneando slots y validando cada
 *    paquete (hash incluido): un slot a medio escribir o
 *    corrupto simplemente no aparece, no hay índice que romper;
 *  - la app activa se guarda en dos registros meta alternos con
 *    generación + hash: si uno se corrompe, manda el otro;
 *  - backend en memoria o en fichero (persistencia entre
 *    reinicios del arnés = reinicio del maestro simulado);
 *  - sesión de recepción por trozos estilo CDC: begin/feed/
 *    commit/abort, con tope de tamaño; nada se instala hasta
 *    commit con paquete válido completo.
 */
#ifndef TACMAG_APP_STORE_H
#define TACMAG_APP_STORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tacmag_app_package.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TACMAG_STORE_SLOTS     8u
#define TACMAG_STORE_MAX_APPS  (TACMAG_STORE_SLOTS - 1u)
#define TACMAG_STORE_SLOT_SIZE (TACMAG_APP_MAX_PACKAGE + 64u)

typedef struct {
    tacmag_app_manifest_t manifest;
    unsigned slot;
    size_t package_len;
    bool active;
} tacmag_store_entry_t;

typedef enum {
    TACMAG_STORE_OK = 0,
    TACMAG_STORE_ERR_PACKAGE,   /* paquete inválido (ver pkg_status) */
    TACMAG_STORE_ERR_FULL,      /* catálogo lleno */
    TACMAG_STORE_ERR_DOWNGRADE, /* versión menor sin force */
    TACMAG_STORE_ERR_NOT_FOUND,
    TACMAG_STORE_ERR_IO,
    TACMAG_STORE_ERR_STATE      /* sesión USB en mal estado */
} tacmag_store_status_t;

typedef struct tacmag_app_store {
    /* Imagen completa de la "flash" simulada; en backend fichero
     * se vuelca entera tras cada cambio (es un simulador). */
    uint8_t *image;
    size_t image_len;
    char path[256];            /* vacío = solo memoria */
    uint32_t meta_generation;
    /* Sesión de recepción USB simulada. */
    uint8_t *rx_buf;
    size_t rx_len, rx_expected;
    bool rx_active;
} tacmag_app_store_t;

bool tacmag_app_store_init_memory(tacmag_app_store_t *store);
bool tacmag_app_store_init_file(tacmag_app_store_t *store,
                                const char *path);
void tacmag_app_store_close(tacmag_app_store_t *store);

/* Instala o actualiza. Misma id con versión mayor sustituye
 * (escribiendo primero en slot libre y borrando el viejo
 * después); versión menor se rechaza salvo force. No cambia la
 * app activa. */
tacmag_store_status_t tacmag_app_store_install(
    tacmag_app_store_t *store, const uint8_t *package, size_t len,
    bool force, tacmag_pkg_status_t *pkg_status);

unsigned tacmag_app_store_catalog(tacmag_app_store_t *store,
                                  tacmag_store_entry_t *entries,
                                  unsigned max_entries);
bool tacmag_app_store_find(tacmag_app_store_t *store, const char *id,
                           tacmag_store_entry_t *entry_out);
/* Copia el paquete completo de una app (para cargarla). */
bool tacmag_app_store_read(tacmag_app_store_t *store, const char *id,
                           uint8_t *out, size_t out_cap, size_t *out_len);
tacmag_store_status_t tacmag_app_store_remove(tacmag_app_store_t *store,
                                              const char *id);
tacmag_store_status_t tacmag_app_store_set_active(
    tacmag_app_store_t *store, const char *id); /* NULL = ninguna */
bool tacmag_app_store_active_id(tacmag_app_store_t *store,
                                char *out, size_t out_cap);

/* Recepción USB simulada por trozos (CDC): */
tacmag_store_status_t tacmag_app_store_usb_begin(
    tacmag_app_store_t *store, size_t total_len);
tacmag_store_status_t tacmag_app_store_usb_feed(
    tacmag_app_store_t *store, const uint8_t *chunk, size_t len);
/* Valida e instala lo recibido; la sesión se cierra siempre. */
tacmag_store_status_t tacmag_app_store_usb_commit(
    tacmag_app_store_t *store, bool force,
    tacmag_pkg_status_t *pkg_status, char *id_out, size_t id_cap);
void tacmag_app_store_usb_abort(tacmag_app_store_t *store);

/* Solo para tests: corrompe un byte de la imagen persistida. */
void tacmag_app_store_test_corrupt(tacmag_app_store_t *store,
                                   size_t offset);

#ifdef __cplusplus
}
#endif

#endif /* TACMAG_APP_STORE_H */
