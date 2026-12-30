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
 * Enlaces: single-wire half-duplex open-drain sobre el pin TX de
 * cada USART (ejemplo USART_HalfDuplex del SDK: GPIO_Mode_AF_OD +
 * pull-up externo 4,7 kΩ). Norte USART1 PA9, este USART2 PA2,
 * sur USART3 PB10, oeste UART4 PB0 (remapeo parcial USART4; en
 * single-wire solo se usa el pin TX, PB1 queda libre). El eco de
 * la propia transmisión se descarta suprimiendo RX mientras se
 * transmite por ese lado + guarda de 1 byte; la detección de
 * colisión fina queda para validar con osciloscopio en placa.
 *
 * LED: WS2812B en PA8 por bit-bang con IRQ desactivadas ~30 µs
 * (solo al cambiar el color). Tiempos calculados para 96 MHz;
 * VALIDAR con osciloscopio. Alternativa futura: TIM1+DMA.
 *
 * TouchKey: PA1 = ADC canal 1, secuencia del ejemplo TKEY del SDK
 * (TKey1 CTLR1, IDATAR1/RDATAR). Línea base adaptativa lenta,
 * umbral por desviación absoluta, debounce de 3 muestras a 10 ms.
 * Sensibilidad tras difusor y signo de la desviación: VALIDAR.
 */
#include "hal_ch32v203.h"
#include "board_config.h"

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
uint32_t tacmag_hal_ch32v203_node_id(void) { return 0; }
uint16_t tacmag_hal_ch32v203_rail_raw(void) { return 0; }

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

/* TouchKey */
static int32_t tkey_baseline = -1;
static bool tkey_pressed;
static uint8_t tkey_stable;
static uint32_t tkey_since_ms, tkey_last_poll_ms, rail_last_poll_ms;

void SysTick_Handler(void) __attribute__((interrupt("machine")));
void SysTick_Handler(void)
{
    SysTick->SR = 0;
    g_ms++;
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
    for (i = 0; i < len; i++) {
        uint16_t next = (uint16_t)((l->tx_head + 1u) & RING_MASK);
        if (next == l->tx_tail) { l->stat_tx_drop++; return; }
        l->tx[l->tx_head] = bytes[i];
        l->tx_head = next;
    }
}

/* WS2812B bit-bang en PA8. A 96 MHz: ~12 ciclos = 125 ns.
 * T0H ~0,35 µs, T1H ~0,7 µs, periodo ~1,25 µs. VALIDAR en placa. */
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
            n = (data[i] & (1u << bit)) ? 22 : 8;
            while (n--) { __asm__ volatile("nop"); }
            GPIOA->BCR = GPIO_Pin_8;
            n = (data[i] & (1u << bit)) ? 14 : 28;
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

static void adc_touch_init(void)
{
    GPIO_InitTypeDef gpio = {0};
    ADC_InitTypeDef adc = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_ADC1, ENABLE);
    RCC_ADCCLKConfig(RCC_PCLK2_Div8);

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
    /* Calibración ADC (secuencia típica del SDK). */
    ADC_ResetCalibration(ADC1);
    while (ADC_GetResetCalibrationStatus(ADC1)) {}
    ADC_StartCalibration(ADC1);
    while (ADC_GetCalibrationStatus(ADC1)) {}
    TKey1->CTLR1 |= (1u << 26) | (1u << 24); /* TouchKey + buffer */
}

static uint16_t tkey_read(void)
{
    ADC_RegularChannelConfig(ADC1, ADC_Channel_1, 1, ADC_SampleTime_7Cycles5);
    TKey1->IDATAR1 = 0x10; /* tiempo de carga (ejemplo TKEY) */
    TKey1->RDATAR = 0x8;   /* tiempo de descarga */
    while (!ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC)) {}
    return (uint16_t)TKey1->RDATAR;
}

static uint16_t rail_read(void)
{
    ADC_RegularChannelConfig(ADC1, ADC_Channel_4, 1, ADC_SampleTime_239Cycles5);
    ADC_SoftwareStartConvCmd(ADC1, ENABLE);
    while (!ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC)) {}
    return ADC_GetConversionValue(ADC1);
}

void tacmag_hal_ch32v203_init(tacmag_hal_t *hal, tacmag_node_t *node)
{
    GPIO_InitTypeDef gpio = {0};
    g_node = node;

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
    link_init(TACMAG_SIDE_SOUTH, USART3, GPIOB, GPIO_Pin_10, USART3_IRQn);
    link_init(TACMAG_SIDE_WEST, UART4, GPIOB, GPIO_Pin_0, UART4_IRQn);

    adc_touch_init();

    /* SysTick 1 ms (CTLR=0xF como en el ejemplo SYSTICK del SDK). */
    SysTick->SR = 0;
    SysTick->CNT = 0;
    SysTick->CMP = SystemCoreClock / 1000u - 1u;
    SysTick->CTLR = 0xF;
    NVIC_SetPriority(SysTicK_IRQn, 0);
    NVIC_EnableIRQ(SysTicK_IRQn);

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
    int32_t v, dev;
    bool now_pressed;
    if (g_ms - tkey_last_poll_ms < 10u) return;
    tkey_last_poll_ms = g_ms;
    v = tkey_read();
    if (tkey_baseline < 0) { tkey_baseline = v; return; }
    dev = v - tkey_baseline;
    if (dev < 0) dev = -dev;
    /* Umbral inicial: 12% de la base + 8 cuentas. VALIDAR tras
     * difusor con electrodo real; ajustar carga/descarga TKey. */
    now_pressed = dev > (tkey_baseline / 8 + 8);
    if (!now_pressed && !tkey_pressed) {
        tkey_baseline += (v - tkey_baseline) / 16; /* deriva lenta */
    }
    if (now_pressed == tkey_pressed) { tkey_stable = 0; return; }
    if (++tkey_stable < 3) return; /* debounce 30 ms */
    tkey_stable = 0;
    tkey_pressed = now_pressed;
    if (now_pressed) {
        tkey_since_ms = g_ms;
        tacmag_node_touch(g_node, true, 0);
    } else {
        tacmag_node_touch(g_node, false,
                          (uint16_t)(g_ms - tkey_since_ms));
    }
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
        link_poll_tx(l);
    }
    touch_poll();
    if (g_ms - rail_last_poll_ms >= 500u) {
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

#endif /* TACMAG_TARGET_CH32V203 */
