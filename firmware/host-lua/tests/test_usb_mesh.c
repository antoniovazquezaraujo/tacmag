#include "tacmag_lua_host.h"
#include "tacmag_files.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static tacmag_lua_host_t host;
static tm_files_t files;
static uint8_t flash[TM_STORAGE];
static int cut;
static tacmag_frame_t response;
static unsigned responses;

static bool write_flash(void *ctx, unsigned offset, const uint8_t *p, size_t n)
{
    (void)ctx;
    assert(offset + n <= sizeof(flash) && !(offset % TM_SECTOR));
    memset(flash + offset, 0xff, ((n + TM_SECTOR - 1) / TM_SECTOR) * TM_SECTOR);
    if (cut && --cut == 0) {
        memcpy(flash + offset, p, n / 3);
        return false;
    }
    memcpy(flash + offset, p, n);
    return true;
}

static void stop_app(void *ctx)
{
    tacmag_lua_host_t *h = ctx;
    tacmag_lua_app_destroy(h->app);
    h->app = NULL;
}

static bool launch(void *ctx, const uint8_t *data, size_t n)
{
    char err[128];
    return tacmag_lua_host_load_package(ctx, data, n, err, sizeof(err));
}

static void receive(void *ctx, const uint8_t *data, size_t n)
{
    (void)ctx;
    assert(tacmag_decode(data, n, &response) == TACMAG_OK);
    responses++;
}

static void put(uint8_t *p, uint32_t v)
{
    for (unsigned i = 0; i < 4; i++)
        p[i] = (uint8_t)(v >> (8 * i));
}

static unsigned exchange_request(unsigned id, tacmag_frame_t *req)
{
    tacmag_node_t *node = &tacmag_sim_find(&host.sim, id)->node;
    for (unsigned attempt = 0; attempt < 3; attempt++) {
        responses = 0;
        assert(tacmag_node_usb_request(node, req));
        tacmag_lua_host_step(&host, 100);
        if (responses) {
            assert(response.dst == id && response.src == 100);
            assert(!memcmp(response.payload, req->payload, 4));
            assert(response.payload[4] == req->type);
            return response.payload[5];
        }
    }
    fprintf(stderr, "sin respuesta para tipo %u\n", req->type);
    return 255;
}

static uint8_t pkg[1024];
static size_t len;
static tacmag_frame_t req;
static void begin(unsigned session)
{
    req.type = TACMAG_MSG_FILE_BEGIN;
    req.payload_len = 40;
    put(req.payload, session);
    put(req.payload + 4, len);
    tacmag_sha256(pkg, len, req.payload + 8);
}

static void upload(bool corrupt)
{
    req.type = TACMAG_MSG_FILE_DATA;
    for (size_t pos = 0; pos < len; pos += 40) {
        size_t bytes = len - pos > 40 ? 40 : len - pos;
        put(req.payload + 4, pos);
        memcpy(req.payload + 8, pkg + pos, bytes);
        req.payload_len = 8 + bytes;
        if (corrupt && !pos)
            req.payload[8] ^= 1;
        assert(exchange_request(3, &req) == TM_OK);
        if (!pos)
            assert(exchange_request(3, &req) == TM_OK);
    }
    req.type = TACMAG_MSG_FILE_END;
    req.payload_len = 4;
}

static tacmag_master_t other;
static uint32_t clock_ms(void *ctx)
{
    (void)ctx;
    return host.sim.now_ms;
}
static void tx(void *ctx, tacmag_side_t side, const uint8_t *p, size_t n)
{
    (void)ctx;
    tacmag_sim_master_tx(&host.sim, 200, side, p, n);
}
static void rx(void *ctx, tacmag_side_t side, uint8_t b)
{
    tacmag_master_rx_byte(ctx, side, b);
}
static void tick(void *ctx) { tacmag_master_tick(ctx); }

static void usb_stdout(void *ctx, const uint8_t *data, size_t n)
{
    (void)ctx;
    fwrite(data, 1, n, stdout);
    fflush(stdout);
}

static void serve(void)
{
    tacmag_node_t *node = &tacmag_sim_find(&host.sim, 3)->node;
    tacmag_node_usb(node, 90, true, NULL, usb_stdout);
    tacmag_parser_t parser;
    tacmag_parser_init(&parser);
    int b;
    while ((b = getchar()) != EOF) {
        tacmag_frame_t frame;
        if (tacmag_parser_feed(&parser, (uint8_t)b, &frame)) {
            tacmag_node_usb_request(node, &frame);
            tacmag_lua_host_step(&host, 200);
        }
    }
}

int main(int argc, char **argv)
{
    const tm_files_hal_t hal = {flash, &host, write_flash, launch, stop_app};
    const char code[] = "tacmag.log('por la malla')";
    tacmag_app_manifest_t app = {.id = "demo",
                                 .name = "Demo",
                                 .version = {1},
                                 .api = 1,
                                 .entry = "main.lua"};
    memset(flash, 0xff, sizeof(flash));
    tacmag_lua_host_init(&host);
    assert(tacmag_lua_host_add_master(&host, 0, 0, 100));
    tacmag_master_set_usb_powered(&host.master, false);
    assert(tm_files_init(&files, &host.master, &hal));
    assert(!files.recovery && !tm_files_boot(&files));
    /* Dos directorios dañados. La instalación posterior debe recuperarse. */
    flash[0] = flash[TM_SECTOR] = 0;
    assert(tm_files_init(&files, &host.master, &hal));
    assert(files.recovery && !tm_files_boot(&files) && !host.app);
    for (int i = 1; i <= 3; i++)
        assert(tacmag_lua_host_add_slave(&host, i, 0, i));
    assert(tacmag_sim_add_master(&host.sim, 1, 1, 200) >= 0);
    tacmag_master_hal_t second = {.tx = tx, .now_ms = clock_ms};
    tacmag_master_init(&other, &second, 200);
    tacmag_master_set_usb_powered(&other, false);
    tacmag_sim_set_external_master(&host.sim, 200, &other, rx, tick);
    assert(tacmag_lua_host_add_slave(&host, 1, 2, 4));
    for (int i = 3; i <= 4; i++) {
        tacmag_node_t *node = &tacmag_sim_find(&host.sim, i)->node;
        tacmag_node_usb(node, i == 3 ? 90 : 50, true, NULL, receive);
    }
    tacmag_lua_host_step(&host, 4000);
    tacmag_shape_t shape;
    tacmag_master_shape(&host.master, &shape);
    assert(tacmag_master_is_coordinator(&host.master) &&
           !tacmag_master_is_coordinator(&other));
    assert(shape.known_pixels == 4 && host.master.usb_powered);
    assert(host.master.brightness_limit < 255);
    assert(host.master.usb_available_ma == 90);
    tacmag_node_t *gateway = &tacmag_sim_find(&host.sim, 3)->node;
    tacmag_node_usb(gateway, 0, false, NULL, receive);
    tacmag_lua_host_step(&host, 200);
    assert(host.master.usb_available_ma == 50 && host.master.brightness_limit == 74);
    assert(other.brightness_limit == host.master.brightness_limit);
    tacmag_node_usb(gateway, 90, false, NULL, receive);
    tacmag_lua_host_step(&host, 200);
    assert(host.master.usb_available_ma == 90 && host.master.brightness_limit == 145);
    assert(!tacmag_node_usb_request(gateway, &req));
    assert(tacmag_master_is_coordinator(&host.master) &&
           !tacmag_master_is_coordinator(&other));
    tacmag_node_usb(gateway, 90, true, NULL, receive);
    if (argc == 2 && !strcmp(argv[1], "--stdio")) {
        serve();
        tacmag_lua_app_destroy(host.app);
        return 0;
    }
    assert(tacmag_app_package_build(&app, code, strlen(code), pkg, sizeof(pkg),
                                    &len) == TACMAG_PKG_OK);
    req.dst = 100;
    begin(1);
    tacmag_sim_drop_next(&host.sim, 3);
    assert(exchange_request(3, &req) == TM_OK);
    assert(exchange_request(4, &req) == TM_BUSY);
    upload(false);
    assert(exchange_request(3, &req) == TM_OK);
    assert(exchange_request(3, &req) == TM_OK);
    req.type = TACMAG_MSG_FILE_ACTIVATE;
    put(req.payload, 2);
    memcpy(req.payload + 4, "demo", 4);
    req.payload_len = 8;
    assert(!files.recovery);
    cut = 1;
    assert(exchange_request(3, &req) == TM_IO);
    assert(!host.app && files.active == TM_NONE);
    assert(tm_files_init(&files, &host.master, &hal));
    assert(files.generation == 1 && !tm_files_boot(&files));
    assert(exchange_request(3, &req) == TM_OK && host.app);
    assert(strstr(host.log_history, "por la malla"));
    req.type = TACMAG_MSG_FILE_LIST;
    put(req.payload, 3);
    req.payload[4] = 0;
    req.payload_len = 5;
    assert(exchange_request(3, &req) == TM_OK && response.payload[6] &&
           response.payload[11] == 1);
    assert(!memcmp(response.payload + 17, "demo", 4));
    req.type = TACMAG_MSG_FILE_GET;
    req.payload_len = 9;
    for (unsigned pos = 0; pos < len; pos += 38) {
        put(req.payload + 5, pos);
        assert(exchange_request(3, &req) == TM_OK);
        size_t n = len - pos > 38 ? 38 : len - pos;
        assert(response.payload_len == 10 + n &&
               !memcmp(pkg + pos, response.payload + 10, n));
    }
    begin(4);
    assert(exchange_request(3, &req) == TM_OK);
    upload(true);
    assert(exchange_request(3, &req) == TM_HASH);
    app.version[2]++;
    assert(tacmag_app_package_build(&app, code, strlen(code), pkg, sizeof(pkg),
                                    &len) == TACMAG_PKG_OK);
    for (int i = 1; i <= 2; i++) {
        begin(10 + i);
        assert(exchange_request(3, &req) == TM_OK);
        upload(false);
        cut = i;
        assert(exchange_request(3, &req) == TM_IO);
        assert(tm_files_init(&files, &host.master, &hal));
        assert(files.generation == 2 && tm_files_boot(&files));
    }
    const char bad_lua[] = "error('fallo de inicio')";
    assert(tacmag_app_package_build(&app, bad_lua, strlen(bad_lua), pkg,
                                    sizeof(pkg), &len) == TACMAG_PKG_OK);
    begin(15);
    assert(exchange_request(3, &req) == TM_OK);
    upload(false);
    assert(exchange_request(3, &req) == TM_RUNTIME);
    assert(files.generation == 2 && tm_files_boot(&files));
    begin(16);
    assert(exchange_request(3, &req) == TM_OK);
    req.type = TACMAG_MSG_FILE_CANCEL;
    req.payload_len = 4;
    assert(exchange_request(3, &req) == TM_OK && !files.owner);
    begin(20);
    assert(exchange_request(3, &req) == TM_OK);
    unsigned before = host.master.brightness_limit;
    tacmag_sim_remove(&host.sim, 3);
    tacmag_lua_host_step(&host, TM_FILE_TIMEOUT + 5);
    tm_files_poll(&files, host.sim.now_ms, true);
    assert(!files.owner && host.master.usb_powered && tm_files_boot(&files));
    assert(host.master.brightness_limit > 0 &&
           host.master.brightness_limit < before);
    req.type = TACMAG_MSG_FILE_LIST;
    put(req.payload, 21);
    req.payload[4] = 0;
    req.payload_len = 5;
    assert(exchange_request(4, &req) == TM_OK);
    tacmag_sim_remove(&host.sim, 1);
    tacmag_lua_host_step(&host, 7000);
    assert(!host.master.usb_powered && tacmag_master_is_coordinator(&other));
    assert(tacmag_sim_find(&host.sim, 4)->node.coordinator_id == 200);
    tacmag_sim_place(&host.sim, 1);
    tacmag_lua_host_step(&host, 6000);
    assert(!tacmag_master_is_coordinator(&other) && host.master.usb_powered);
    assert(tacmag_sim_find(&host.sim, 4)->node.coordinator_id == 100);
    tacmag_lua_app_destroy(host.app);
    puts("USB: dos saltos, dos orígenes, Lua, lectura, cortes y reinicio OK");
}
