/*
 * HAL real del CH32V203C8T6 (compilar con -DTACMAG_TARGET_CH32V203,
 * ver ch32/Makefile). Sin esa macro: stubs de sintaxis para host.
 *
 * Diseño: las ISR de los 4 USART/UART solo encolan bytes RX en
 * anillos; tacmag_hal_ch32v203_poll() (bucle principal) alimenta
 * tacmag_node_rx_byte, transmite las colas TX escuchando antes de
 * hablar y muestrea TouchKey/raíl. Así el nodo nunca corre en
 * contexto de interrupción y no hay reentradas.
 *
 * Enlaces: borde + GND D GND +, single-wire half-duplex open-drain
 * sobre el pin TX de cada USART (ejemplo USART_HalfDuplex del SDK:
 * GPIO_Mode_AF_OD + pull-up externo 10 kΩ lado MCU del aislamiento
 * power-off, serie 1 kΩ lado contacto; ver board_config.h).
 * Norte USART1 PA9, este USART2 PA2,
 * sur USART3 PB10, oeste UART4 PB0 (remapeo parcial USART4; en
 * single-wire solo se usa el pin TX, PB1 queda libre). El eco de
 * la propia transmisión se descarta suprimiendo RX mientras se
 * transmite por ese lado + guarda de 1 byte; la detección de
 * colisión fina queda para validar con osciloscopio en placa.
 *
 * LED: WS2812B en PA8 por bit-bang con IRQ desactivadas ~30 µs
 * (solo al cambiar el color). Tiempos para reloj eco 16 MHz
 * (o 96 MHz si TACMAG_ENABLE_ECO_CLOCK=0); VALIDAR con
 * osciloscopio. Alternativa futura: TIM1+DMA.
 *
 * TouchKey: PA1 = ADC canal 1, secuencia del ejemplo TKEY del SDK
 * (TKey1 CTLR1, IDATAR1/RDATAR). El filtrado (calibración, deriva,
 * histéresis, debounce 30 ms, recuperación de atascado) vive en el
 * portable tacmag_touch.c, simulado en escritorio. Sensibilidad
 * tras difusor y signo de la desviación: VALIDAR.
 *
 * Watchdog: IWDG ~2 s nominal (LSI), alimentado solo desde el bucle
 * principal; DBGMCU lo congela con el depurador parado. Sueño
 * entre eventos (tacmag_idle.h): reloj eco 16 MHz + WFI
 * eco/tickless si no hay RX/TX/ACK/animación pendiente, muestreo
 * táctil/raíl adaptativo; nunca STOP (pararía USART y se
 * perderían bytes). Ver docs/historia/validacion-esclavo.md.
 */
#include "hal_ch32v203.h"
#include "board_config.h"
#include "tacmag_touch.h"
#include "tacmag_idle.h"

#ifndef TACMAG_TARGET_CH32V203

static void ch32_tx(void *ctx, tacmag_side_t side, const uint8_t *bytes, size_t len)
{ (void)ctx; (void)side; (void)bytes; (void)len; }
static void ch32_led(void *ctx, uint8_t r, uint8_t g, uint8_t b)
{ (void)ctx; (void)r; (void)g; (void)b; }
static uint32_t ch32_now_ms(void *ctx) { (void)ctx; return 0; }

void tacmag_hal_ch32v203_init(tacmag_hal_t *hal, tacmag_node_t *node)
{
    (void)node;
    hal->ctx = 0; hal->tx = ch32_tx; hal->led_set = ch32_led;
    hal->now_ms = ch32_now_ms;
}
void tacmag_hal_ch32v203_poll(void) {}
void tacmag_hal_ch32v203_watchdog_feed(void) {}
void tacmag_hal_ch32v203_idle(void) {}
bool tacmag_hal_ch32v203_reset_was_watchdog(void) { return false; }
uint32_t tacmag_hal_ch32v203_sleep_count(void) { return 0; }
uint32_t tacmag_hal_ch32v203_rx_drops(void) { return 0; }
uint32_t tacmag_hal_ch32v203_adc_timeouts(void) { return 0; }
int32_t tacmag_hal_ch32v203_touch_baseline(void) { return 0; }
uint32_t tacmag_hal_ch32v203_node_id(void) { return 0; }
uint16_t tacmag_hal_ch32v203_rail_raw(void) { return 0; }
uint16_t tacmag_hal_ch32v203_rail_mv(void) { return 0; }

#else /* TACMAG_TARGET_CH32V203 */

#include "ch32v20x.h"
#include "ch32v20x_conf.h"
#include <string.h>

#define RING_SIZE 256u
#define RING_MASK (RING_SIZE - 1u)

typedef struct {
    USART_TypeDef *usart;
    GPIO_TypeDef *port;
    uint16_t pin;
    volatile uint8_t rx[RING_SIZE];
    volatile uint16_t rx_head, rx_tail;
    uint8_t tx[RING_SIZE];
    uint16_t tx_head, tx_tail;
    bool tx_active;
    uint32_t tx_guard_until_ms;
    uint32_t backoff_until_ms;
    uint32_t stat_rx_drop, stat_tx_drop;
} link_t;

static link_t links[TACMAG_SIDE_COUNT];
static tacmag_node_t *g_node;
static volatile uint32_t g_ms;
static uint16_t g_rail_raw;
static uint8_t led_cache[3];
static bool led_cache_valid;

/* TouchKey (filtro portable) y diagnóstico */
static tacmag_touch_t tkey;
static uint16_t tkey_last_raw, rail_last_raw;
static uint32_t tkey_last_poll_ms, rail_last_poll_ms;
static uint32_t g_sleep_count, g_adc_timeouts;
static uint32_t g_touch_period_ms = TACMAG_IDLE_TOUCH_ECO_MS;
static uint32_t g_rail_period_ms = TACMAG_IDLE_RAIL_ECO_MS;
static volatile uint32_t g_tick_step_ms = 1;
static bool g_reset_was_watchdog;

void SysTick_Handler(void) __attribute__((interrupt("machine")));
void SysTick_Handler(void)
{
    SysTick->SR = 0;
    g_ms += g_tick_step_ms;
    g_tick_step_ms = 1; /* tras un sueño tickless, volver a 1 ms */
}

static void link_rx_isr(tacmag_side_t side)
{
    link_t *l = &links[side];
    if (USART_GetITStatus(l->usart, USART_IT_RXNE) != RESET) {
        uint8_t b = (uint8_t)USART_ReceiveData(l->usart);
        /* Eco propio: suprimir mientras transmitimos + guarda. */
        if (!l->tx_active && g_ms >= l->tx_guard_until_ms) {
            uint16_t next = (uint16_t)((l->rx_head + 1u) & RING_MASK);
            if (next != l->rx_tail) {
                l->rx[l->rx_head] = b;
                l->rx_head = next;
            } else {
                l->stat_rx_drop++;
            }
        }
    }
    if (USART_GetFlagStatus(l->usart, USART_FLAG_ORE) != RESET) {
        (void)USART_ReceiveData(l->usart); /* limpiar overrun */
    }
}

#define LINK_IRQ(name, side) \
    void name(void) __attribute__((interrupt("machine"))); \
    void name(void) { link_rx_isr(side); }

LINK_IRQ(USART1_IRQHandler, TACMAG_SIDE_NORTH)
LINK_IRQ(USART2_IRQHandler, TACMAG_SIDE_EAST)
LINK_IRQ(USART3_IRQHandler, TACMAG_SIDE_SOUTH)
LINK_IRQ(UART4_IRQHandler, TACMAG_SIDE_WEST)

static uint32_t ch32_now_ms(void *ctx) { (void)ctx; return g_ms; }

static void ch32_tx(void *ctx, tacmag_side_t side, const uint8_t *bytes, size_t len)
{
    link_t *l;
    size_t i;
    (void)ctx;
    if ((unsigned)side >= TACMAG_SIDE_COUNT) return;
    l = &links[side];
    if (!l->usart) return;
    /* Encolado atómico por trama: si no cabe entera se descarta
     * entera. Encolar media trama dejaba un fragmento sin delimitador
     * en el cable que además se fusionaba con la siguiente trama y
     * la hacía perder también (resync COBS). El ACK salto a salto
     * reintentará la trama descartada. */
    {
        uint16_t used = (uint16_t)((l->tx_head - l->tx_tail) & RING_MASK);
        if (len > (size_t)(RING_SIZE - 1u - used)) {
            l->stat_tx_drop++;
            return;
        }
    }
    for (i = 0; i < len; i++) {
        l->tx[l->tx_head] = bytes[i];
        l->tx_head = (uint16_t)((l->tx_head + 1u) & RING_MASK);
    }
}

/* WS2812B bit-bang en PA8. Eco 16 MHz: ciclo 62,5 ns, bucle
 * ~3 ciclos/iteración; cuentas = las de 96 MHz / 6 aprox.
 * T0H ~0,35 µs, T1H ~0,7 µs, periodo ~1,25 µs. VALIDAR en placa
 * con osciloscopio (si no cuadra: TIM1+DMA o subir eco a 24). */
static void ws2812_send(uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t data[3];
    int i, bit;
    data[0] = g; data[1] = r; data[2] = b; /* orden GRB */
    __disable_irq();
    for (i = 0; i < 3; i++) {
        for (bit = 7; bit >= 0; bit--) {
            volatile int n;
            GPIOA->BSHR = GPIO_Pin_8;
#if TACMAG_ENABLE_ECO_CLOCK
            n = (data[i] & (1u << bit)) ? 4 : 1;
#else
            n = (data[i] & (1u << bit)) ? 22 : 8;
#endif
            while (n--) { __asm__ volatile("nop"); }
            GPIOA->BCR = GPIO_Pin_8;
#if TACMAG_ENABLE_ECO_CLOCK
            n = (data[i] & (1u << bit)) ? 2 : 5;
#else
            n = (data[i] & (1u << bit)) ? 14 : 28;
#endif
            while (n--) { __asm__ volatile("nop"); }
        }
    }
    __enable_irq();
    /* Reset >50 µs lo da el tiempo entre tramas (solo al cambiar). */
}

static void ch32_led(void *ctx, uint8_t r, uint8_t g, uint8_t b)
{
    (void)ctx;
    if (led_cache_valid && led_cache[0] == r && led_cache[1] == g &&
        led_cache[2] == b)
        return;
    led_cache[0] = r; led_cache[1] = g; led_cache[2] = b;
    led_cache_valid = true;
    ws2812_send(r, g, b);
}

static void link_init(tacmag_side_t side, USART_TypeDef *usart,
                      GPIO_TypeDef *port, uint16_t pin, IRQn_Type irq)
{
    GPIO_InitTypeDef gpio = {0};
    USART_InitTypeDef u = {0};
    NVIC_InitTypeDef nvic = {0};
    link_t *l = &links[side];

    memset(l, 0, sizeof(*l));
    l->usart = usart; l->port = port; l->pin = pin;

    gpio.GPIO_Pin = pin;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode = GPIO_Mode_AF_OD; /* single-wire open-drain */
    GPIO_Init(port, &gpio);

    u.USART_BaudRate = TACMAG_BAUD;
    u.USART_WordLength = USART_WordLength_8b;
    u.USART_StopBits = USART_StopBits_1;
    u.USART_Parity = USART_Parity_No;
    u.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    u.USART_Mode = USART_Mode_Tx | USART_Mode_Rx;
    USART_Init(usart, &u);
    USART_HalfDuplexCmd(usart, ENABLE);
    USART_ITConfig(usart, USART_IT_RXNE, ENABLE);
    USART_Cmd(usart, ENABLE);

    nvic.NVIC_IRQChannel = irq;
    nvic.NVIC_IRQChannelPreemptionPriority = 1;
    nvic.NVIC_IRQChannelSubPriority = 1;
    nvic.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic);
}

/* Espera acotada a que un flag del ADC se limpie (calibración). */
static bool adc_wait_clear(FlagStatus (*status)(ADC_TypeDef *))
{
    uint32_t spins = 1000000u;
    while (status(ADC1)) {
        if (--spins == 0)
            return false;
    }
    return true;
}

static bool adc_wait_eoc(void)
{
    uint32_t spins = 100000u; /* ~ms a 96 MHz; EOC tarda µs */
    while (!ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC)) {
        if (--spins == 0) {
            g_adc_timeouts++;
            return false;
        }
    }
    return true;
}

static void adc_touch_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    ADC_InitTypeDef adc = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_ADC1, ENABLE);
    RCC_ADCCLKConfig(RCC_PCLK2_Div8); /* eco: 16/8 = 2 MHz ADC */

    gpio.GPIO_Pin = GPIO_Pin_1 | GPIO_Pin_4; /* toque PA1, raíl PA4 */
    gpio.GPIO_Mode = GPIO_Mode_AIN;
    GPIO_Init(GPIOA, &gpio);

    adc.ADC_Mode = ADC_Mode_Independent;
    adc.ADC_ScanConvMode = DISABLE;
    adc.ADC_ContinuousConvMode = DISABLE;
    adc.ADC_ExternalTrigConv = ADC_ExternalTrigConv_None;
    adc.ADC_DataAlign = ADC_DataAlign_Right;
    adc.ADC_NbrOfChannel = 1;
    ADC_Init(ADC1, &adc);
    ADC_Cmd(ADC1, ENABLE);
    /* Calibración ADC (secuencia típica del SDK), con espera acotada:
     * si el ADC no responde, el nodo sigue como luz/relé sin toque
     * en vez de colgarse (el watchdog sería la otra red). */
    ADC_ResetCalibration(ADC1);
    if (!adc_wait_clear(ADC_GetResetCalibrationStatus))
        g_adc_timeouts++;
    ADC_StartCalibration(ADC1);
    if (!adc_wait_clear(ADC_GetCalibrationStatus))
        g_adc_timeouts++;
    TKey1->CTLR1 |= (1u << 26) | (1u << 24); /* TouchKey + buffer */
}

static uint16_t tkey_read(void)
{
    ADC_RegularChannelConfig(ADC1, ADC_Channel_1, 1, ADC_SampleTime_7Cycles5);
    TKey1->IDATAR1 = 0x10; /* tiempo de carga (ejemplo TKEY) */
    TKey1->RDATAR = 0x8;   /* tiempo de descarga */
    if (!adc_wait_eoc())
        return tkey_last_raw; /* último bueno: no inventar un toque */
    tkey_last_raw = (uint16_t)TKey1->RDATAR;
    return tkey_last_raw;
}

static uint16_t rail_read(void)
{
    ADC_RegularChannelConfig(ADC1, ADC_Channel_4, 1, ADC_SampleTime_239Cycles5);
    ADC_SoftwareStartConvCmd(ADC1, ENABLE);
    if (!adc_wait_eoc())
        return rail_last_raw;
    rail_last_raw = ADC_GetConversionValue(ADC1);
    return rail_last_raw;
}

/* Watchdog independiente: secuencia del ejemplo IWDG del SDK.
 * Prescaler 64 x recarga 1250 / LSI ~40 kHz = ~2,0 s nominal.
 * DBGMCU lo congela (y mantiene la depuración en WFI) cuando el
 * WCH-LinkE tiene el núcleo parado; sin depurador no hace nada. */
static void watchdog_init(void)
{
#if TACMAG_ENABLE_WATCHDOG
    DBGMCU_Config(DBGMCU_IWDG_STOP | DBGMCU_SLEEP, ENABLE);
    IWDG_WriteAccessCmd(IWDG_WriteAccess_Enable);
    IWDG_SetPrescaler(IWDG_Prescaler_64);
    IWDG_SetReload(1250);
    IWDG_ReloadCounter();
    IWDG_Enable();
#endif
}

void tacmag_hal_ch32v203_watchdog_feed(void)
{
#if TACMAG_ENABLE_WATCHDOG
    IWDG_ReloadCounter();
#endif
}

/* Reloj eco 16 MHz: SYSCLK = PLL(HSE 8 MHz x2), prescalers a 1.
 * Se parte del SystemInit del SDK (96 MHz, HSE en marcha): pasar
 * por HSE directo para poder reconfigurar el PLL. Si algo no
 * cuadra en placa, TACMAG_ENABLE_ECO_CLOCK=0 vuelve a 96 MHz.
 * VALIDAR: baud real 19200, SysTick 1 ms y WS2812 con osciloscopio. */
static void eco_clock_init(void)
{
#if TACMAG_ENABLE_ECO_CLOCK
    uint32_t spins;
    RCC_SYSCLKConfig(RCC_SYSCLKSource_HSE);
    spins = 100000u;
    while (RCC_GetSYSCLKSource() != 0x04u && --spins) { } /* HSE */
    RCC_PLLCmd(DISABLE);
    RCC_PLLConfig(RCC_PLLSource_HSE_Div1, RCC_PLLMul_2);
    RCC_PLLCmd(ENABLE);
    spins = 100000u;
    while (RCC_GetFlagStatus(RCC_FLAG_PLLRDY) == RESET && --spins) { }
    RCC_HCLKConfig(RCC_SYSCLK_Div1);
    RCC_PCLK1Config(RCC_HCLK_Div1);
    RCC_PCLK2Config(RCC_HCLK_Div1);
    RCC_SYSCLKConfig(RCC_SYSCLKSource_PLLCLK);
    spins = 100000u;
    while (RCC_GetSYSCLKSource() != 0x08u && --spins) { } /* PLL */
    SystemCoreClock = TACMAG_ECO_HCLK_HZ;
#endif
}

void tacmag_hal_ch32v203_init(tacmag_hal_t *hal, tacmag_node_t *node)
{
    GPIO_InitTypeDef gpio = {0};
    g_node = node;

    /* Causa del reset antes de que nadie limpie los flags. */
    g_reset_was_watchdog =
        RCC_GetFlagStatus(RCC_FLAG_IWDGRST) != RESET;
    RCC_ClearFlag();
    eco_clock_init();
    /* Watchdog cuanto antes: también cubre cuelgues de esta init. */
    watchdog_init();
    tacmag_touch_init(&tkey, TACMAG_TOUCH_SIGN,
                      TACMAG_TOUCH_MAX_PRESS_MS);

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB |
                           RCC_APB2Periph_AFIO | RCC_APB2Periph_USART1,
                           ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2 | RCC_APB1Periph_USART3 |
                           RCC_APB1Periph_UART4, ENABLE);

    /* Oeste: UART4 remapeado parcial a PB0(TX)/PB1(RX). */
    GPIO_PinRemapConfig(GPIO_PartialRemap_USART4, ENABLE);

    /* LED WS2812B PA8 salida push-pull. */
    gpio.GPIO_Pin = GPIO_Pin_8;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_Init(GPIOA, &gpio);
    GPIO_ResetBits(GPIOA, GPIO_Pin_8);

    link_init(TACMAG_SIDE_NORTH, USART1, GPIOA, GPIO_Pin_9, USART1_IRQn);
    link_init(TACMAG_SIDE_EAST, USART2, GPIOA, GPIO_Pin_2, USART2_IRQn);
#ifndef TACMAG_USB_GATEWAY
    link_init(TACMAG_SIDE_SOUTH, USART3, GPIOB, GPIO_Pin_10, USART3_IRQn);
#endif
    link_init(TACMAG_SIDE_WEST, UART4, GPIOB, GPIO_Pin_0, UART4_IRQn);

    adc_touch_init();

    /* SysTick 1 ms (CTLR=0xF como en el ejemplo SYSTICK del SDK). */
    SysTick->SR = 0;
    SysTick->CNT = 0;
    SysTick->CMP = SystemCoreClock / 1000u - 1u;
    SysTick->CTLR = 0xF;
    NVIC_SetPriority(SysTicK_IRQn, 0);
    NVIC_EnableIRQ(SysTicK_IRQn);

    /* Si el reloj del sistema viene del HSE (directo o vía PLL), el
     * HSI no se usa: apagarlo ahorra algo (ejemplo Sleep_Mode del
     * SDK). Guarda extra: no tocarlo si el PLL está en marcha
     * alimentado por HSI (p. ej. un futuro USB). */
    if (((RCC->CFGR0 & RCC_SWS) == RCC_SWS_HSE ||
         (RCC->CFGR0 & RCC_PLLSRC) == RCC_PLLSRC_HSE) &&
        !((RCC->CTLR & RCC_PLLON) &&
          (RCC->CFGR0 & RCC_PLLSRC) == RCC_PLLSRC_HSI_Div2))
        RCC_HSICmd(DISABLE);

    hal->ctx = 0;
    hal->tx = ch32_tx;
    hal->led_set = ch32_led;
    hal->now_ms = ch32_now_ms;
}

static void link_poll_tx(link_t *l)
{
    if (l->tx_tail == l->tx_head) { l->tx_active = false; return; }
    if (!l->tx_active) {
        /* Escuchar antes de hablar: línea en alto y sin backoff. */
        if (g_ms < l->backoff_until_ms) return;
        if (GPIO_ReadInputDataBit(l->port, l->pin) == Bit_RESET) {
            /* Alguien transmite: backoff pseudoaleatorio 0-1 ms. */
            l->backoff_until_ms = g_ms + (g_ms & 1u);
            return;
        }
        l->tx_active = true;
    }
    while (l->tx_tail != l->tx_head &&
           USART_GetFlagStatus(l->usart, USART_FLAG_TXE) != RESET) {
        USART_SendData(l->usart, l->tx[l->tx_tail]);
        l->tx_tail = (uint16_t)((l->tx_tail + 1u) & RING_MASK);
    }
    if (l->tx_tail == l->tx_head &&
        USART_GetFlagStatus(l->usart, USART_FLAG_TC) != RESET) {
        l->tx_active = false;
        /* Guarda anti-eco: 1 byte a 19200 ≈ 0,52 ms. */
        l->tx_guard_until_ms = g_ms + 1u;
    }
}

static void touch_poll(void)
{
    uint16_t held_ms = 0;
    tacmag_touch_event_t event;
    if (g_ms - tkey_last_poll_ms < g_touch_period_ms) return;
    tkey_last_poll_ms = g_ms;
    event = tacmag_touch_sample(&tkey, tkey_read(), g_ms, &held_ms);
    /* El toque marca actividad de usuario dentro del nodo. */
    if (event == TACMAG_TOUCH_EVENT_PRESSED)
        tacmag_node_touch(g_node, true, 0);
    else if (event == TACMAG_TOUCH_EVENT_RELEASED)
        tacmag_node_touch(g_node, false, held_ms);
}

void tacmag_hal_ch32v203_poll(void)
{
    int side;
    for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++) {
        link_t *l = &links[side];
        while (l->rx_tail != l->rx_head) {
            uint8_t b = l->rx[l->rx_tail];
            l->rx_tail = (uint16_t)((l->rx_tail + 1u) & RING_MASK);
            tacmag_node_rx_byte(g_node, (tacmag_side_t)side, b);
        }
        if (l->usart) link_poll_tx(l);
    }
    if (!g_node->usb_gateway) touch_poll();
    /* Raíl adaptativo: 5 ms si la guarda está en transición,
     * 25 ms eco / 100 ms deep con bus estable (la caída se
     * detecta entonces en <=100 ms; el supervisor hardware de
     * 2,93 V cubre el apagado inmediato). */
    if (g_ms - rail_last_poll_ms >= g_rail_period_ms) {
        rail_last_poll_ms = g_ms;
        g_rail_raw = rail_read();
    }
}

uint32_t tacmag_hal_ch32v203_node_id(void)
{
    /* UID de fábrica 96 bits en 0x1FFFF7E8 (ver ch32v20x_flash.c). */
    const volatile uint32_t *uid = (const volatile uint32_t *)0x1FFFF7E8u;
    uint32_t h = 2166136261u;
    int i;
    for (i = 0; i < 3; i++) {
        h ^= uid[i];
        h *= 16777619u;
    }
    return h ? h : 1u;
}

uint16_t tacmag_hal_ch32v203_rail_raw(void) { return g_rail_raw; }

uint16_t tacmag_hal_ch32v203_rail_mv(void)
{
    /* Divisor 47k/47k: Vbus = 2 * Vpin; ADC 12 bits, ref. 3,3 V. */
    return (uint16_t)((uint32_t)g_rail_raw * 6600u / 4095u);
}

/* Sueño entre eventos según tacmag_idle_plan(): RUN no duerme;
 * ECO duerme al tick de 1 ms; DEEP reprograma SysTick como
 * temporizador tickless de max_sleep_ms (<=50 ms) y al despertar
 * —por temporizador o por RX de USART— avanza g_ms con el tiempo
 * real dormido leído del contador y restaura el tick de 1 ms.
 * La comprobación va con IRQ desactivadas: una IRQ que llegue
 * entre comprobación y WFI queda pendiente y el WFI retorna de
 * inmediato (semántica RISC-V), sin perder el byte (queda en el
 * anillo ISR). VALIDAR en placa: ráfaga RX en deep sin overruns
 * (rx_drops), deriva de g_ms y latencia de toque en deep. */
void tacmag_hal_ch32v203_idle(void)
{
#if TACMAG_ENABLE_SLEEP
    tacmag_idle_input_t in;
    tacmag_idle_plan_t plan;
    int side;
    in.now_ms = g_ms;
    /* Actividad de usuario/aplicación, no mantenimiento: contar
     * cada RX/TX (heartbeat propio y del vecino cada 1 s) hacía
     * imposible alcanzar los 10 s de inactividad de DEEP. La
     * marca la lleva el nodo portable (tacmag_node.c). */
    in.last_activity_ms = g_node ? g_node->last_user_activity_ms : 0;
    in.work_pending = g_node && g_node->ack_pending;
    in.animating = g_node && g_node->light.mode != TACMAG_LIGHT_FIXED &&
                   g_node->light.mode != TACMAG_LIGHT_OFF;
    in.touch_active = false; /* el evento táctil marca actividad */
    in.rail_unstable = g_node && g_node->rail_reported &&
                       g_node->rail_candidate;
    in.next_deadline_in_ms = 0;
    if (g_node && g_node->ack_pending) {
        int32_t d = (int32_t)(g_node->ack_deadline_ms - g_ms);
        in.next_deadline_in_ms = d > 0 ? (uint32_t)d : 1u;
    }
    for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++) {
        link_t *l = &links[side];
        if (l->rx_tail != l->rx_head || l->tx_tail != l->tx_head ||
            l->tx_active)
            in.work_pending = true;
    }
    plan = tacmag_idle_plan(&in);
    g_touch_period_ms = plan.touch_sample_ms;
    g_rail_period_ms = plan.rail_sample_ms;
    if (plan.level == TACMAG_IDLE_RUN)
        return;
    __disable_irq();
    for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++) {
        link_t *l = &links[side];
        if (l->rx_tail != l->rx_head || l->tx_tail != l->tx_head ||
            l->tx_active) {
            __enable_irq();
            return;
        }
    }
    g_sleep_count++;
    if (plan.level == TACMAG_IDLE_DEEP && plan.max_sleep_ms > 1u) {
        uint32_t hclk = SystemCoreClock;
        uint32_t elapsed_ms;
        g_tick_step_ms = plan.max_sleep_ms;
        SysTick->SR = 0;
        SysTick->CNT = 0;
        SysTick->CMP = hclk / 1000u * plan.max_sleep_ms - 1u;
        __WFI();
        /* Tiempo real dormido según el contador (cuenta hacia
         * arriba hasta CMP); si despertó el temporizador, la IRQ
         * pendiente sumará g_tick_step_ms al habilitar: en ese
         * caso no sumar aquí para no contar dos veces. */
        elapsed_ms = SysTick->CNT / (hclk / 1000u);
        if (SysTick->SR) {
            /* Despertó el temporizador: la IRQ pendiente sumará
             * g_tick_step_ms en la ISR (y lo restaurará a 1). */
            SysTick->CNT = 0;
            SysTick->CMP = hclk / 1000u - 1u;
        } else {
            /* Despertó un RX antes de tiempo. */
            SysTick->CNT = 0;
            SysTick->CMP = hclk / 1000u - 1u;
            if (elapsed_ms > plan.max_sleep_ms)
                elapsed_ms = plan.max_sleep_ms;
            g_ms += elapsed_ms;
            g_tick_step_ms = 1;
        }
    } else {
        __WFI();
    }
    __enable_irq();
#endif
}

bool tacmag_hal_ch32v203_reset_was_watchdog(void)
{
    return g_reset_was_watchdog;
}
uint32_t tacmag_hal_ch32v203_sleep_count(void) { return g_sleep_count; }
uint32_t tacmag_hal_ch32v203_adc_timeouts(void) { return g_adc_timeouts; }
int32_t tacmag_hal_ch32v203_touch_baseline(void)
{
    return tacmag_touch_baseline(&tkey);
}
uint32_t tacmag_hal_ch32v203_rx_drops(void)
{
    uint32_t total = 0;
    int side;
    for (side = 0; side < (int)TACMAG_SIDE_COUNT; side++)
        total += links[side].stat_rx_drop;
    return total;
}

#endif /* TACMAG_TARGET_CH32V203 */
