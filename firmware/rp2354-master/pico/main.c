/*
 * TacMag maestro RP2354 / Pico 2 — HAL real con Pico SDK.
 *
 * Conecta la logica portable (../tacmag_master.c) y el binding Lua
 * (../tacmag_lua.c) con el chip:
 *  - stdio por USB (consola de logs, 115200 no aplica: es CDC);
 *  - 4 enlaces a vecinos, un hilo semiduplex open-drain por lado
 *    (pines de ../board_config.h: N=2 E=3 S=4 W=5), UART 8N1 por
 *    PIO: RX en PIO0 SM0-3, TX open-drain en PIO1 SM0-3. El pin
 *    lleva funcion PIO1 (quien tira a masa); la entrada del pad
 *    esta siempre conectada y PIO0 la lee (ver tacmag.pio);
 *  - LED local WS2812B en GP6 por PIO2 SM0, con motor local de
 *    luz (fijo/parpadeo/respiracion/patrones) para las ordenes
 *    que el maestro se manda a si mismo;
 *  - tacto por software en GP26/ADC0 (carga del electrodo con el
 *    pull-up interno y medida ADC del tiempo de carga): BASICO Y
 *    SIN CALIBRAR, ver touch_poll() y el README;
 *  - id de nodo derivado del unique_id de la flash;
 *  - aplicacion Lua de fabrica: IntelliLamp embebida (copia de
 *    simulator/lua/intellilamp.lua) en el sandbox del binding
 *    (base/table/string/math, sin os/io).
 *
 * Concurrencia: solo la ISR de RX (PIO0) toca los anillos de
 * recepcion; todo lo demas (maestro, Lua, TX, LED, tacto) corre
 * en el bucle principal. El eco de nuestro propio TX se descarta
 * en la ISR mientras el lado esta transmitiendo.
 */
#include <stdio.h>
#include <string.h>

#include "pico/stdlib.h"

#include "pico/unique_id.h"
#include "hardware/adc.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pio.h"

#include "hardware/flash.h"
#include "hardware/sync.h"
#include "tacmag_files.h"
#include "board_config.h"
#include "tacmag_lua.h"
#include "tacmag_master.h"

#include "lauxlib.h"
#include "lua.h"

#include "tacmag.pio.h"

/* Velocidad de enlace: docs/actual/protocolo-v0.md fija 19200 baudios
 * (docs/historia/comunicacion-electrica.md menciona 115200 como margen;
 * manda el protocolo). Recompilar con -DTACMAG_LINK_BAUD=115200
 * para probar la otra, en ambos extremos a la vez. */
#ifndef TACMAG_LINK_BAUD
#define TACMAG_LINK_BAUD 19200u
#endif

static const uint8_t LINK_PIN[TACMAG_MASTER_SIDE_COUNT] = {
    TACMAG_MASTER_PIN_LINK_NORTH, TACMAG_MASTER_PIN_LINK_EAST,
    TACMAG_MASTER_PIN_LINK_SOUTH, TACMAG_MASTER_PIN_LINK_WEST,
};

static tacmag_master_t master;
static tacmag_lua_app_t *app;

static uint32_t now_ms(void)
{
    return to_ms_since_boot(get_absolute_time());
}

/* ---------------- Enlaces: RX por ISR a anillos ---------------- */

#define RX_RING_SIZE 256u /* potencia de 2 */
static volatile uint8_t rx_ring[TACMAG_MASTER_SIDE_COUNT][RX_RING_SIZE];
static volatile uint8_t rx_head[TACMAG_MASTER_SIDE_COUNT]; /* ISR */
static volatile uint8_t rx_tail[TACMAG_MASTER_SIDE_COUNT]; /* bucle */
static volatile uint32_t rx_dropped[TACMAG_MASTER_SIDE_COUNT];
static volatile bool tx_active[TACMAG_MASTER_SIDE_COUNT];
static volatile uint32_t last_rx_ms[TACMAG_MASTER_SIDE_COUNT];

static void pio0_rx_isr(void)
{
    unsigned side;
    for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++) {
        while (!pio_sm_is_rx_fifo_empty(pio0, side)) {
            uint8_t byte = (uint8_t)(pio_sm_get(pio0, side) >> 24);
            uint8_t next;
            if (tx_active[side])
                continue; /* eco de nuestro propio TX */
            last_rx_ms[side] = now_ms();
            next = (uint8_t)(rx_head[side] + 1u);
            if (next == rx_tail[side]) {
                rx_dropped[side]++;
                continue;
            }
            rx_ring[side][rx_head[side]] = byte;
            rx_head[side] = next;
        }
    }
}

static void rx_drain(void)
{
    unsigned side;
    for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++) {
        while (rx_tail[side] != rx_head[side]) {
            uint8_t byte = rx_ring[side][rx_tail[side]];
            rx_tail[side] = (uint8_t)(rx_tail[side] + 1u);
            tacmag_master_rx_byte(&master, (tacmag_side_t)side, byte);
        }
    }
}

/* ---------------- Enlaces: TX con cola por lado ---------------- */

#define TX_QUEUE_FRAMES 4u
typedef struct {
    uint8_t data[TX_QUEUE_FRAMES][TACMAG_MAX_WIRE];
    uint8_t len[TX_QUEUE_FRAMES];
    uint8_t head, tail, count;
    uint8_t sent;          /* bytes ya empujados al FIFO del frame en curso */
    bool sending;
    uint32_t end_ms;       /* cuando la linea queda libre (+guarda) */
    uint32_t head_since_ms;
    uint32_t dropped;
} tx_queue_t;
static tx_queue_t txq[TACMAG_MASTER_SIDE_COUNT];

static void hal_tx(void *ctx, tacmag_side_t side, const uint8_t *bytes,
                   size_t len)
{
    tx_queue_t *q;
    (void)ctx;
    if ((unsigned)side >= TACMAG_MASTER_SIDE_COUNT || len > TACMAG_MAX_WIRE)
        return;
    q = &txq[side];
    if (q->count >= TX_QUEUE_FRAMES) {
        q->dropped++;
        return;
    }
    if (q->count == 0)
        q->head_since_ms = now_ms();
    memcpy(q->data[q->tail], bytes, len);
    q->len[q->tail] = (uint8_t)len;
    q->tail = (uint8_t)((q->tail + 1u) % TX_QUEUE_FRAMES);
    q->count++;
}

static void tx_service(void)
{
    uint32_t now = now_ms();
    unsigned side;
    for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++) {
        tx_queue_t *q = &txq[side];
        if (q->sending) {
            /* Alimentar el FIFO (8 palabras con join) segun hueco. */
            while (q->sent < q->len[q->head] &&
                   !pio_sm_is_tx_fifo_full(pio1, side)) {
                uint8_t byte = q->data[q->head][q->sent++];
                pio_sm_put(pio1, side, (uint32_t)(uint8_t)~byte);
            }
            if (q->sent >= q->len[q->head] &&
                (int32_t)(now - q->end_ms) >= 0) {
                q->head = (uint8_t)((q->head + 1u) % TX_QUEUE_FRAMES);
                q->count--;
                q->sending = false;
                tx_active[side] = false;
                q->head_since_ms = now;
            }
            continue;
        }
        if (q->count == 0)
            continue;
        /* Escuchar antes de hablar: si el vecino esta transmitiendo
         * (bytes recientes o linea en bajo) esperar un hueco, con
         * tope para no morir de hambre si el vecino no calla. Sin
         * esto dos vecinos a la vez se corrompen la trama (no hay
         * dano electrico: open-drain) y toca reintentar. */
        if ((now - last_rx_ms[side] < 3u || !gpio_get(LINK_PIN[side])) &&
            now - q->head_since_ms < 60u)
            continue;
        q->sending = true;
        q->sent = 0;
        tx_active[side] = true; /* antes de empujar: fuera eco */
        /* 10 bits por byte + 2 bits de guarda para el ultimo stop
         * y para que el vecino procese el 0x00 final. */
        q->end_ms = now + (uint32_t)q->len[q->head] * 10000u /
                              TACMAG_LINK_BAUD +
                          2u;
    }
}

static void links_init(void)
{
    float clkdiv = (float)clock_get_hz(clk_sys) /
                   (float)(TACMAG_LINK_BAUD * 8u);
    uint rx_offset = pio_add_program(pio0, &tacmag_uart_rx_program);
    uint tx_offset = pio_add_program(pio1, &tacmag_uart_tx_od_program);
    unsigned side;
    for (side = 0; side < TACMAG_MASTER_SIDE_COUNT; side++) {
        uint pin = LINK_PIN[side];
        pio_sm_config c;

        /* TX primero: el pin queda con funcion PIO1. El valor de
         * salida del PIO nace a 0 y nunca se escribe: solo se
         * modula la direccion (open-drain). */
        pio_gpio_init(pio1, pin);
        gpio_pull_up(pin); /* ademas del pull-up externo del enlace */
        c = tacmag_uart_tx_od_program_get_default_config(tx_offset);
        sm_config_set_out_pins(&c, pin, 1);
        sm_config_set_sideset_pins(&c, pin);
        sm_config_set_out_shift(&c, true, false, 32); /* derecha, sin autopull */
        sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
        sm_config_set_clkdiv(&c, clkdiv);
        pio_sm_init(pio1, side, tx_offset, &c);
        pio_sm_set_consecutive_pindirs(pio1, side, pin, 1, false);
        pio_sm_set_enabled(pio1, side, true);

        /* RX en PIO0 sobre el mismo pin: sin pio_gpio_init, que
         * cambiaria la funcion del pin a PIO0 y el TX dejaria de
         * poder tirar a masa. La entrada esta siempre conectada. */
        c = tacmag_uart_rx_program_get_default_config(rx_offset);
        sm_config_set_in_pins(&c, pin);
        sm_config_set_jmp_pin(&c, pin);
        sm_config_set_in_shift(&c, false, true, 8); /* derecha, autopush 8 */
        sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX);
        sm_config_set_clkdiv(&c, clkdiv);
        pio_sm_init(pio0, side, rx_offset, &c);
        pio_sm_set_enabled(pio0, side, true);
        pio_set_irq0_source_enabled(
            pio0, pio_get_rx_fifo_not_empty_interrupt_source(side), true);
    }
    irq_set_exclusive_handler(PIO0_IRQ_0, pio0_rx_isr);
    irq_set_enabled(PIO0_IRQ_0, true);
}

/* ---------------- LED local WS2812 + motor de luz ---------------- */

typedef enum {
    LED_OFF, LED_SOLID, LED_BLINK, LED_BREATHE, LED_PATTERN
} led_mode_t;
static struct {
    led_mode_t mode;
    uint8_t r, g, b, brightness;
    uint16_t period_ms, phase_ms;
    uint8_t pattern;
    uint32_t start_ms;
    uint32_t last_grb;
    bool dirty;
} led;

static void ws2812_put(uint8_t r, uint8_t g, uint8_t b)
{
    uint32_t grb = ((uint32_t)g << 16) | ((uint32_t)r << 8) | b;
    if (grb == led.last_grb && !led.dirty)
        return;
    led.last_grb = grb;
    led.dirty = false;
    pio_sm_put_blocking(pio2, 0, grb << 8u);
}

static void led_init(void)
{
    uint offset = pio_add_program(pio2, &tacmag_ws2812_program);
    pio_sm_config c = tacmag_ws2812_program_get_default_config(offset);
    float clkdiv = (float)clock_get_hz(clk_sys) / (800000.0f * 10.0f);
    pio_gpio_init(pio2, TACMAG_MASTER_PIN_LED);
    sm_config_set_sideset_pins(&c, TACMAG_MASTER_PIN_LED);
    sm_config_set_out_shift(&c, false, true, 24); /* izquierda, autopull 24 */
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
    sm_config_set_clkdiv(&c, clkdiv);
    pio_sm_init(pio2, 0, offset, &c);
    pio_sm_set_consecutive_pindirs(pio2, 0, TACMAG_MASTER_PIN_LED, 1, true);
    pio_sm_set_enabled(pio2, 0, true);
    led.mode = LED_OFF;
    led.dirty = true;
    ws2812_put(0, 0, 0);
}

/* Ordenes de luz que el maestro se manda a si mismo: mismo
 * payload que viaja por el cable a un esclavo. */
static void hal_local_light(void *ctx, uint8_t type, const uint8_t *payload,
                            uint8_t payload_len)
{
    (void)ctx;
    led.start_ms = now_ms();
    led.dirty = true;
    switch (type) {
    case TACMAG_MSG_LIGHT:
        if (payload_len < 4) return;
        led.mode = LED_SOLID;
        led.r = payload[0]; led.g = payload[1]; led.b = payload[2];
        led.brightness = payload[3];
        break;
    case TACMAG_MSG_BLINK:
    case TACMAG_MSG_BREATHE:
        if (payload_len < 8) return;
        led.mode = type == TACMAG_MSG_BLINK ? LED_BLINK : LED_BREATHE;
        led.r = payload[0]; led.g = payload[1]; led.b = payload[2];
        led.brightness = payload[3];
        led.period_ms = (uint16_t)(payload[4] | (payload[5] << 8));
        led.phase_ms = (uint16_t)(payload[6] | (payload[7] << 8));
        if (led.period_ms == 0) led.period_ms = 1000;
        break;
    case TACMAG_MSG_PATTERN:
        if (payload_len < 2) return;
        led.pattern = payload[0];
        led.brightness = payload[1];
        led.mode = led.pattern == TACMAG_PATTERN_NONE ? LED_OFF : LED_PATTERN;
        break;
    case TACMAG_MSG_OFF:
        led.mode = LED_OFF;
        break;
    default:
        break;
    }
}

/* Escala 0..255 segun modo/tiempo; color en r/g/b de salida. */
static uint8_t led_scale(uint32_t now, uint8_t *r, uint8_t *g, uint8_t *b)
{
    uint32_t t = now - led.start_ms;
    *r = led.r; *g = led.g; *b = led.b;
    switch (led.mode) {
    case LED_OFF:
        return 0;
    case LED_SOLID:
        return 255;
    case LED_BLINK: {
        uint32_t ph = (t + led.phase_ms) % led.period_ms;
        return ph < (uint32_t)led.period_ms / 2u ? 255 : 0;
    }
    case LED_BREATHE: {
        uint32_t ph = (t + led.phase_ms) % led.period_ms;
        uint32_t half = led.period_ms / 2u ? led.period_ms / 2u : 1u;
        uint32_t tri = ph < half ? ph : led.period_ms - ph;
        return (uint8_t)(tri * 255u / half);
    }
    case LED_PATTERN:
        switch (led.pattern) {
        case TACMAG_PATTERN_WARM:
            *r = 255; *g = 180; *b = 90;
            return 255;
        case TACMAG_PATTERN_TRAFFIC: {
            uint32_t ph = t % 3000u;
            if (ph < 1200u)      { *r = 255; *g = 0;   *b = 0; }
            else if (ph < 1800u) { *r = 255; *g = 160; *b = 0; }
            else                 { *r = 0;   *g = 255; *b = 0; }
            return 255;
        }
        case TACMAG_PATTERN_SOS: {
            /* ... --- ... con unidad de 150 ms y pausa final. */
            static const uint8_t seq[] = {1,0,1,0,1,0,0,3,0,3,0,3,0,0,1,0,1,0,1,0,0,0,0,0};
            uint32_t unit = (t / 150u) % sizeof(seq);
            *r = 255; *g = 255; *b = 255;
            return seq[unit] ? 255 : 0;
        }
        default:
            return 0;
        }
    }
    return 0;
}

static void led_render(uint32_t now)
{
    uint8_t r, g, b, scale;
    uint32_t k;
    if (led.mode == LED_OFF && !led.dirty)
        return;
    scale = led_scale(now, &r, &g, &b);
    uint8_t brightness = led.brightness < master.brightness_limit
                             ? led.brightness : master.brightness_limit;
    k = (uint32_t)brightness * scale; /* 0..65025 */
    ws2812_put((uint8_t)(r * k / 65025u), (uint8_t)(g * k / 65025u),
               (uint8_t)(b * k / 65025u));
}

/* ---------------- Tacto por software (ADC) ----------------
 * Metodo: descargar el electrodo a masa, soltarlo con el pull-up
 * interno (~50-80k) y contar lecturas ADC hasta cruzar un umbral.
 * Un dedo anade capacidad -> tarda mas -> cuenta mayor. Es el
 * muestreo basico pedido, SIN calibrar: sin electrodo real no se
 * conocen cuentas tipicas, umbral ni deriva. Se loguea la medida
 * cruda 1 vez/s por USB para calibrar en placa; constantes
 * ajustables abajo. Si no funciona, TTP223 externo solo en el
 * maestro (board_config.h). Ojo: GP26 en la Pico 2 es ADC0 y va
 * al pin fisico 31; el electrodo de prototipo seria una plaquita
 * o lamina pegada a ese pin. */
#define TOUCH_SAMPLE_PERIOD_MS 20u
#define TOUCH_ADC_THRESHOLD 2800u /* de 4095 (~2,26 V) */
#define TOUCH_MAX_READS 120u
static struct {
    uint32_t last_sample_ms;
    uint32_t last_log_ms;
    int32_t baseline_x16; /* EMA de la cuenta, x16 */
    bool baseline_ready;
    bool pressed;
    uint8_t debounce;
    uint32_t press_start_ms;
    uint16_t last_count;
} touch;

static uint16_t touch_measure(void)
{
    uint16_t n;
    gpio_set_dir(TACMAG_MASTER_PIN_TOUCH_ADC, GPIO_OUT);
    gpio_put(TACMAG_MASTER_PIN_TOUCH_ADC, 0);
    busy_wait_us(100); /* descarga */
    gpio_set_dir(TACMAG_MASTER_PIN_TOUCH_ADC, GPIO_IN);
    gpio_pull_up(TACMAG_MASTER_PIN_TOUCH_ADC);
    for (n = 0; n < TOUCH_MAX_READS; n++) {
        if (adc_read() >= TOUCH_ADC_THRESHOLD)
            break;
    }
    return n;
}

static void touch_init(void)
{
    adc_init();
    /* Funcion SIO (no adc_gpio_init): necesitamos tirar el pin a
     * masa para descargar y soltarlo con pull-up; el mux del ADC
     * lee el pad de GP26 igualmente. A validar en placa. */
    gpio_init(TACMAG_MASTER_PIN_TOUCH_ADC);
    gpio_set_dir(TACMAG_MASTER_PIN_TOUCH_ADC, GPIO_IN);
    gpio_pull_up(TACMAG_MASTER_PIN_TOUCH_ADC);
    adc_select_input(TACMAG_MASTER_PIN_TOUCH_ADC - 26u); /* ADC0 */
}

static void touch_poll(uint32_t now)
{
    uint16_t count;
    int32_t delta, threshold;
    bool raw_pressed;
    if (now - touch.last_sample_ms < TOUCH_SAMPLE_PERIOD_MS)
        return;
    touch.last_sample_ms = now;
    count = touch_measure();
    touch.last_count = count;
    if (!touch.baseline_ready) {
        touch.baseline_x16 = (int32_t)count * 16;
        touch.baseline_ready = true;
    }
    delta = (int32_t)count * 16 - touch.baseline_x16;
    /* Umbral: +50% sobre la base o +4 cuentas, lo mayor. */
    threshold = touch.baseline_x16 / 2;
    if (threshold < 4 * 16) threshold = 4 * 16;
    raw_pressed = delta > threshold;
    if (!raw_pressed && !touch.pressed) {
        /* Seguir la deriva lenta solo en reposo. */
        touch.baseline_x16 += ((int32_t)count * 16 - touch.baseline_x16) / 64;
    }
    if (raw_pressed == touch.pressed) {
        touch.debounce = 0;
    } else if (++touch.debounce >= 3) {
        touch.debounce = 0;
        touch.pressed = raw_pressed;
        if (raw_pressed) {
            touch.press_start_ms = now;
            tacmag_master_local_touch(&master, true, 0);
        } else {
            uint32_t held = now - touch.press_start_ms;
            tacmag_master_local_touch(&master, false,
                                      (uint16_t)(held > 65535u ? 65535u : held));
        }
        printf("tacmag: tacto local %s (cuenta=%u base=%ld)\n",
               raw_pressed ? "pulsado" : "soltado", count,
               (long)(touch.baseline_x16 / 16));
    }
    if (now - touch.last_log_ms >= 1000u) {
        touch.last_log_ms = now;
        printf("tacmag: tacto cuenta=%u base=%ld %s\n", touch.last_count,
               (long)(touch.baseline_x16 / 16),
               touch.pressed ? "PULSADO" : "reposo");
    }
}

/* ---------------- HAL y arranque ---------------- */

static uint32_t hal_now_ms(void *ctx)
{
    (void)ctx;
    return now_ms();
}

static void hal_log(void *ctx, const char *message)
{
    (void)ctx;
    printf("tacmag: %s\n", message);
}

/* Id de nodo: hash FNV-1a del unique_id de 8 bytes de la flash,
 * nunca 0 (broadcast/sin asignar). */
static uint32_t node_id_from_unique_id(void)
{
    pico_unique_board_id_t uid;
    uint32_t hash = 2166136261u;
    unsigned i;
    pico_get_unique_board_id(&uid);
    for (i = 0; i < PICO_UNIQUE_BOARD_ID_SIZE_BYTES; i++) {
        hash ^= uid.id[i];
        hash *= 16777619u;
    }
    return hash ? hash : 1u;
}

/* IntelliLamp de fabrica: copia literal de
 * simulator/lua/intellilamp.lua. Un solo pixel maestro ya sirve
 * de interruptor/senalizador; cada toque cicla el modo. */
static const char APP_INTELLILAMP[] =
    "local mode = 0\n"
    "local modes = {\"off\", \"warm\", \"breathe\", \"sos\", \"traffic\"}\n"
    "local function render()\n"
    "  local pixel = tacmag.pixels()[1]\n"
    "  if pixel then\n"
    "    tacmag.pattern(pixel, modes[mode + 1])\n"
    "  end\n"
    "end\n"
    "tacmag.on_touch(function()\n"
    "  mode = (mode + 1) % #modes\n"
    "  render()\n"
    "end)\n"
    "render()\n";

static tm_files_t files;

static bool load_script(const char *id, const char *code, size_t n, uint16_t caps)
{
    char err[160];
    tacmag_lua_app_destroy(app);
    app = tacmag_lua_app_create(&master);
    if (!app) return false;
    tacmag_lua_app_set_capabilities(app, caps);
    if (tacmag_lua_app_load(app, id, code, n, err, sizeof(err))) return true;
    printf("tacmag: %s\n", err);
    tacmag_lua_app_destroy(app);
    app = NULL;
    return false;
}

#ifdef TACMAG_APP_FLASH
#define STORE_OFFSET (PICO_FLASH_SIZE_BYTES - TM_STORAGE)
static bool store_write(void *ctx, unsigned offset, const uint8_t *p, size_t n)
{
    (void)ctx;
    if (offset >= TM_STORAGE || n > TM_STORAGE-offset || !n ||
        offset % FLASH_SECTOR_SIZE) return false;
    /* Un solo núcleo. Solo la operación de flash bloquea las interrupciones.
     * El llamante suministra RAM y verifica la lectura de vuelta por XIP. */
    for (size_t i=0; i<n; i+=FLASH_SECTOR_SIZE) {
        uint32_t irq = save_and_disable_interrupts();
        flash_range_erase(STORE_OFFSET+offset+i, FLASH_SECTOR_SIZE);
        restore_interrupts(irq);
    }
    for (size_t i=0; i<n; i+=FLASH_PAGE_SIZE) {
        uint8_t page[FLASH_PAGE_SIZE];
        memset(page, 0xff, sizeof(page));
        memcpy(page, p+i, n-i < sizeof(page) ? n-i : sizeof(page));
        uint32_t irq = save_and_disable_interrupts();
        flash_range_program(STORE_OFFSET+offset+i, page, sizeof(page));
        restore_interrupts(irq);
    }
    return true;
}

static void stop_app(void *ctx)
{
    (void)ctx;
    tacmag_lua_app_destroy(app);
    app = NULL;
}

static bool launch(void *ctx, const uint8_t *data, size_t n)
{
    (void)ctx;
    tacmag_app_manifest_t m;
    const uint8_t *code;
    size_t len;
    return tacmag_app_package_parse(data,n,&m,&code,&len) == TACMAG_PKG_OK &&
           load_script(m.id,(const char *)code,len,m.capabilities);
}
#endif

static void poll_app(uint32_t now)
{
    static bool running;
    bool elected = tacmag_master_is_coordinator(&master);
    tm_files_poll(&files,now,elected);
    if (!elected) {
        tacmag_lua_app_destroy(app);
        app = NULL;
        running = false;
        return;
    }
    if (!running && now >= 2000u) {
        running = true;
        if (!app) {
            if (files.generation || files.recovery)
                tm_files_boot(&files);
            else
                load_script("intellilamp", APP_INTELLILAMP, sizeof(APP_INTELLILAMP)-1, 0);
        }
    }
    if (app) tacmag_lua_app_tick(app,now);
}

int main(void)
{
    tacmag_master_hal_t hal;
    uint32_t id, last_stats_ms = 0;


    stdio_init_all();
    /* Dar tiempo a que el host enumere el CDC para no perder el
     * log de arranque; sin USB conectado no se bloquea mas. */
    sleep_ms(300);

    links_init();
    led_init();
    touch_init();
#ifdef PICO_DEFAULT_LED_PIN
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
#endif

    memset(&hal, 0, sizeof(hal));
    hal.tx = hal_tx;
    hal.now_ms = hal_now_ms;
    hal.local_light = hal_local_light;
    hal.log = hal_log;
    id = node_id_from_unique_id();
    tacmag_master_init(&master, &hal, id);
    printf("tacmag maestro RP2354 id=%08lx baud=%u pines N/E/S/W=%u/%u/%u/%u "
           "LED=%u tacto=ADC%u\n",
           (unsigned long)id, (unsigned)TACMAG_LINK_BAUD,
           LINK_PIN[0], LINK_PIN[1], LINK_PIN[2], LINK_PIN[3],
           (unsigned)TACMAG_MASTER_PIN_LED,
           (unsigned)TACMAG_MASTER_PIN_TOUCH_ADC);

#ifdef TACMAG_APP_FLASH
    const tm_files_hal_t storage = {
        (const uint8_t *)(XIP_BASE + STORE_OFFSET), NULL, store_write, launch, stop_app
    };
    tm_files_init(&files, &master, &storage);
#endif

    for (;;) {
        uint32_t now = now_ms();
        rx_drain();
        tx_service();
        tacmag_master_tick(&master);
        poll_app(now);
        touch_poll(now);
        led_render(now);
#ifdef PICO_DEFAULT_LED_PIN
        /* Latido en el LED de la Pico 2 (GP25): vivo aunque el
         * WS2812 de GP6 no este conectado. */
        gpio_put(PICO_DEFAULT_LED_PIN, (now % 1000u) < 80u);
#endif
        if (now - last_stats_ms >= 10000u) {
            tacmag_shape_t shape;
            last_stats_ms = now;
            tacmag_master_shape(&master, &shape);
            printf("tacmag: pixeles=%u conocidos=%u forma=%ux%u "
                   "brillo_max=%u rx_drop=%lu tx_drop=%lu\n",
                   shape.count, shape.known_pixels, shape.width,
                   shape.height, master.brightness_limit,
                   (unsigned long)(rx_dropped[0] + rx_dropped[1] +
                                   rx_dropped[2] + rx_dropped[3]),
                   (unsigned long)(txq[0].dropped + txq[1].dropped +
                                   txq[2].dropped + txq[3].dropped));
        }
        /* Dormir un poco: la RX va por ISR y el resto es ms. */
        sleep_us(200);
    }
}
