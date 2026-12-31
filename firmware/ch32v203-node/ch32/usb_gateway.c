/* Adaptador CDC ACM para SimulateCDC del SDK WCH. EP2 OUT y EP3 IN.
 * No arrancar el DMA de USART2 del ejemplo: PA2 pertenece a la malla. */
#include "tacmag_node.h"
#include "ch32v20x_usbfs_device.h"

volatile UART_CTL Uart;
uint8_t UART2_Tx_Buf[DEF_UARTx_TX_BUF_LEN] __attribute__((aligned(4)));
static tacmag_parser_t parser;
static uint8_t tx[TACMAG_MAX_WIRE];
static size_t pending;
static volatile bool reset;

void UART2_USB_Init(void) { /* Los parámetros CDC no cambian el baud TacMag. */
}

void UART2_ParaInit(uint8_t mode)
{
    (void)mode;
    memset((void *)&Uart, 0, sizeof(Uart));
    Uart.Com_Cfg[1] = 0xc2; /* 115200, 8N1 */
    Uart.Com_Cfg[2] = 1;
    Uart.Com_Cfg[6] = 8;
    reset = true;
}

/* El ejemplo WCH usa SysTick para los retardos. Aquí lo usa la malla. */
void Delay_Us(uint32_t n)
{
    for (volatile uint32_t i = 0; i < n * (SystemCoreClock / 3000000u); i++)
        __asm__ volatile("nop");
}

static void reply(void *ctx, const uint8_t *data, size_t n)
{
    (void)ctx;
    if (pending || n > sizeof(tx))
        return; /* stop-and-wait, el host reintenta */
    memcpy(tx, data, n);
    pending = n;
}

void usb_init(tacmag_node_t *node)
{
    tacmag_node_usb(node, USB_NET_MA, false, NULL, reply);
    UART2_ParaInit(0);
    USBFS_RCC_Init();
    USBFS_Device_Init(ENABLE);
}

void usb_poll(tacmag_node_t *node)
{
    uint8_t packet[DEF_USB_FS_PACK_LEN];
    unsigned n = 0;
    NVIC_DisableIRQ(USBFS_IRQn);
    node->usb_connected = USBFS_DevConfig && !(USBFS_DevSleepStatus & 2);
    if (reset) {
        reset = false;
        pending = 0;
        tacmag_parser_init(&parser);
    }
    if (node->usb_connected && Uart.Tx_RemainNum) {
        unsigned i = Uart.Tx_DealNum;
        n = Uart.Tx_PackLen[i];
        if (n > sizeof(packet))
            n = 0;
        memcpy(packet, UART2_Tx_Buf + i * sizeof(packet), n);
        Uart.Tx_DealNum = (i + 1) % DEF_UARTx_TX_BUF_NUM_MAX;
        Uart.Tx_RemainNum--;
        if (Uart.USB_Down_StopFlag) {
            Uart.USB_Down_StopFlag = 0;
            USBFSD->UEP2_RX_CTRL =
                (USBFSD->UEP2_RX_CTRL & ~USBFS_UEP_R_RES_MASK) |
                USBFS_UEP_R_RES_ACK;
        }
    }
    if (node->usb_connected && pending) {
        /* Paquetes cortos para terminar también tramas de exactamente 64 B. */
        unsigned bytes = pending > 63 ? 63 : pending;
        if (!USBFS_Endp_DataUp(DEF_UEP3, tx, bytes, DEF_UEP_CPY_LOAD)) {
            pending -= bytes;
            memmove(tx, tx + bytes, pending);
        }
    }
    NVIC_EnableIRQ(USBFS_IRQn);
    for (unsigned i = 0; i < n; i++) {
        tacmag_frame_t frame;
        if (tacmag_parser_feed(&parser, packet[i], &frame))
            tacmag_node_usb_request(node, &frame);
    }
}
