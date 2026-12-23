/**
  ******************************************************************************
  * @file    usb_slcan.c
  * @brief   Bootloader USB CDC-SLCAN virtual CAN bus.
  *
  * This is a trimmed bootloader-specific SLCAN server.  It is NOT the App's
  * slcan.c (which bridges the CDC to the physical FDCAN bus and to the
  * CyberBeast protocol).  Here every frame received from the SLCAN host is
  * delivered directly to the bootloader's own OpenBootloader CAN command
  * state machine through a small virtual frame queue, and its replies are
  * encoded back to SLCAN ASCII lines.
  *
  * Only the subset needed by rmc's SlcanBus is implemented:
  *   C, O, L, S<code>, Y<code>, M<0|1>, A<0|1>, V, E, t<id><len><data>.
  * Bootloader CAN protocol always uses 500 kbit/s Classic 11-bit frames, so
  * opening the channel is accepted only when the requested nominal bitrate is
  * S6 (500000).  Any other rate / invalid command is answered with BEL, which
  * SlcanBus._cmd() treats as a rejection.
  ******************************************************************************
  */

#include <string.h>

#include "usb_slcan.h"
#include "slcan_codec.h"
#include "usb.h"
#include "usb_pwr.h"
#include "main.h"
#include "iwdg_interface.h"

extern uint32_t ticks;

/* USB CDC OUT byte ring: ISR producer, main-loop consumer. */
#define USB_SLCAN_USB_RX_RING_SIZE   2048u
#define USB_SLCAN_USB_RX_MASK        (USB_SLCAN_USB_RX_RING_SIZE - 1u)

/* SLCAN ASCII output ring: main-loop producer/consumer.  A full 256 byte
 * memory read produces ~32 SLCAN lines (~700 ASCII bytes), so keep room for
 * at least one complete command response. */
#define USB_SLCAN_TX_RING_SIZE       2048u
#define USB_SLCAN_TX_MASK            (USB_SLCAN_TX_RING_SIZE - 1u)
#define USB_SLCAN_TX_CHUNK           63u

/* Virtual CAN RX frame queue (SLCAN host -> bootloader CAN protocol). */
#define USB_SLCAN_FRAME_QUEUE_SIZE   64u
#define USB_SLCAN_FRAME_MASK         (USB_SLCAN_FRAME_QUEUE_SIZE - 1u)

typedef char usb_slcan_urx_size_check[(USB_SLCAN_USB_RX_RING_SIZE & USB_SLCAN_USB_RX_MASK) == 0u ? 1 : -1];
typedef char usb_slcan_tx_size_check[(USB_SLCAN_TX_RING_SIZE & USB_SLCAN_TX_MASK) == 0u ? 1 : -1];
typedef char usb_slcan_frame_size_check[(USB_SLCAN_FRAME_QUEUE_SIZE & USB_SLCAN_FRAME_MASK) == 0u ? 1 : -1];

typedef struct
{
    uint32_t id;
    uint8_t  len;
    uint8_t  data[8];
} usb_slcan_can_frame_t;

/* packet_sent is defined in usb_endp.c and set from EP1_IN_Callback (ISR). */
extern volatile bool packet_sent;

static uint8_t usb_rx_ring[USB_SLCAN_USB_RX_RING_SIZE];
static volatile uint16_t usb_rx_head;
static volatile uint16_t usb_rx_tail;

static uint8_t tx_ring[USB_SLCAN_TX_RING_SIZE];
static uint16_t tx_head;
static uint16_t tx_tail;

static usb_slcan_can_frame_t frame_queue[USB_SLCAN_FRAME_QUEUE_SIZE];
static uint16_t frame_head;
static uint16_t frame_tail;

static char line_buf[SLCAN_LINE_MAX];
static uint16_t line_len;
static bool line_overflow;

static bool s_open;
static bool s_listen;
static bool s_mode_listen;
static uint8_t s_req_nominal;
static bool s_req_nominal_set;
static volatile bool reset_pending;

/* ---- byte rings ---------------------------------------------------------- */

static bool usb_rx_pop(uint8_t *b)
{
    if (usb_rx_tail == usb_rx_head)
    {
        return false;
    }
    *b = usb_rx_ring[usb_rx_tail];
    usb_rx_tail = (uint16_t)((usb_rx_tail + 1u) & USB_SLCAN_USB_RX_MASK);
    return true;
}

void usb_slcan_rx_byte(uint8_t b)
{
    uint16_t next = (uint16_t)((usb_rx_head + 1u) & USB_SLCAN_USB_RX_MASK);
    if (next != usb_rx_tail)
    {
        usb_rx_ring[usb_rx_head] = b;
        usb_rx_head = next;
    }
    /* ring full: host asked for more than we can buffer; drop */
}

static uint16_t tx_count(void)
{
    return (uint16_t)((tx_head + USB_SLCAN_TX_RING_SIZE - tx_tail) & USB_SLCAN_TX_MASK);
}

static uint16_t tx_space(void)
{
    return (uint16_t)(USB_SLCAN_TX_RING_SIZE - 1u - tx_count());
}

static bool tx_push(const uint8_t *data, uint16_t len)
{
    uint32_t primask = __get_PRIMASK();
    bool ok = (len <= tx_space());
    uint16_t i;

    __disable_irq();
    if (ok)
    {
        for (i = 0; i < len; i++)
        {
            tx_ring[tx_head] = data[i];
            tx_head = (uint16_t)((tx_head + 1u) & USB_SLCAN_TX_MASK);
        }
    }
    __set_PRIMASK(primask);
    return ok;
}

static void tx_clear(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    tx_head = 0;
    tx_tail = 0;
    __set_PRIMASK(primask);
}

static void send_cr(void)
{
    static const uint8_t cr = '\r';
    (void)tx_push(&cr, 1u);
}

static void send_bell(void)
{
    static const uint8_t bell = 0x07u;
    (void)tx_push(&bell, 1u);
}

/* ---- virtual CAN frame queue ------------------------------------------- */

static bool frame_push(uint32_t id, const uint8_t *data, uint8_t len)
{
    uint16_t next = (uint16_t)((frame_head + 1u) & USB_SLCAN_FRAME_MASK);
    uint8_t i;

    if (next == frame_tail)
    {
        return false;
    }
    frame_queue[frame_head].id = id;
    frame_queue[frame_head].len = len;
    memset(frame_queue[frame_head].data, 0, sizeof(frame_queue[frame_head].data));
    for (i = 0; (i < len) && (i < 8u); i++)
    {
        frame_queue[frame_head].data[i] = data[i];
    }
    frame_head = next;
    return true;
}

bool usb_slcan_can_rx_available(void)
{
    return (frame_tail != frame_head);
}

bool usb_slcan_can_rx_pop(uint32_t *id, uint8_t *data, uint8_t *len)
{
    uint8_t i;

    if (frame_tail == frame_head)
    {
        return false;
    }
    if (id != NULL)
    {
        *id = frame_queue[frame_tail].id;
    }
    if (len != NULL)
    {
        *len = frame_queue[frame_tail].len;
    }
    if (data != NULL)
    {
        for (i = 0; i < 8u; i++)
        {
            data[i] = frame_queue[frame_tail].data[i];
        }
    }
    frame_tail = (uint16_t)((frame_tail + 1u) & USB_SLCAN_FRAME_MASK);
    return true;
}

/* Encode one classic 11-bit CAN data frame as an SLCAN line and queue it. */
bool usb_slcan_can_tx(uint32_t id, const uint8_t *data, uint8_t len)
{
    slcan_frame_t sf;
    char out[SLCAN_LINE_MAX + 1];
    size_t n;

    if (len > 8u)
    {
        len = 8u;
    }
    memset(&sf, 0, sizeof(sf));
    sf.id = id & 0x7FFu;
    sf.id_type = SLCAN_ID_STD;
    sf.is_remote = 0u;
    sf.is_fd = 0u;
    sf.is_brs = 0u;
    sf.len = len;
    if (data != NULL)
    {
        memcpy(sf.data, data, len);
    }
    n = slcan_encode(&sf, out, sizeof(out));
    if ((n == 0u) || (n > 0xFFFFu))
    {
        return false;
    }
    return tx_push((const uint8_t *)out, (uint16_t)n);
}

bool usb_slcan_channel_open(void)
{
    return s_open;
}

/* ---- state / commands --------------------------------------------------- */

void usb_slcan_reset(void)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();

    reset_pending = false;
    usb_rx_head = 0;
    usb_rx_tail = 0;
    tx_head = 0;
    tx_tail = 0;
    frame_head = 0;
    frame_tail = 0;
    line_len = 0;
    line_overflow = false;
    s_open = false;
    s_listen = false;
    s_mode_listen = false;
    s_req_nominal = 0;
    s_req_nominal_set = false;

    /* A USB bus reset aborts an IN transfer in flight; let the poll send the
     * first packet of the new session. */
    packet_sent = true;

    __set_PRIMASK(primask);
}

void usb_slcan_init(void)
{
    usb_slcan_reset();
}

void usb_slcan_on_usb_reset(void)
{
    /* Runs in the USB LP interrupt on a bus reset.  Do NOT touch the rings
     * here: the main loop may be in the middle of pump_tx() (between
     * USB_Send_DATA() and updating tx_tail); zeroing tx_head/tx_tail from the
     * ISR would make the main loop restore a stale non-zero index afterwards.
     * The main-loop service below performs the actual reset safely. */
    reset_pending = true;
}

static bool nominal_rate_ok(void)
{
    /* S6 = 500 kbit/s, the OpenBootloader CAN protocol rate.  No S command
     * before O is accepted as the default (500 kbit/s); any other rate is
     * rejected when the channel is opened. */
    return (!s_req_nominal_set) || (s_req_nominal == 6u);
}

static void clear_payload_queues(void)
{
    frame_head = 0;
    frame_tail = 0;
    tx_clear();
}

static void channel_open(bool listen)
{
    if (s_open)
    {
        s_listen = listen;
        return;
    }
    if (!nominal_rate_ok())
    {
        send_bell();
        return;
    }
    clear_payload_queues();
    line_len = 0;
    line_overflow = false;
    s_listen = listen;
    s_open = true;
}

static void channel_close(void)
{
    s_open = false;
    s_listen = false;
    /* A new session has to send S/Y again; mirror the App's SLCAN behaviour */
    s_req_nominal = 0;
    s_req_nominal_set = false;
    clear_payload_queues();
    line_len = 0;
    line_overflow = false;
}

static void handle_host_frame(const slcan_frame_t *sf)
{
    /* Classic CAN, 11-bit standard data frames only: the bootloader CAN
     * protocol uses CAN IDs as command opcodes and 8 byte data payloads. */
    if (!s_open || s_listen)
    {
        return;
    }
    if (sf->is_fd || sf->is_remote || sf->id_type != SLCAN_ID_STD || sf->len > 8u || sf->id > 0x7FFu)
    {
        return;
    }
    (void)frame_push(sf->id, sf->data, sf->len);
}

static void exec_line(void)
{
    slcan_frame_t sf;
    uint8_t arg = 0;
    slcan_cmd_t cmd;

    memset(&sf, 0, sizeof(sf));
    cmd = slcan_decode(line_buf, line_len, &sf, &arg);
    line_len = 0;

    switch (cmd)
    {
    case SLCAN_CMD_TX:
        handle_host_frame(&sf);
        break;
    case SLCAN_CMD_OPEN:
        channel_open(s_mode_listen);
        if (s_open)
        {
            send_cr();
        }
        break;
    case SLCAN_CMD_LISTEN:
        channel_open(true);
        if (s_open)
        {
            send_cr();
        }
        break;
    case SLCAN_CMD_CLOSE:
        channel_close();
        send_cr();
        break;
    case SLCAN_CMD_SET_NOMINAL:
        if (arg < 10u)
        {
            s_req_nominal = arg;
            s_req_nominal_set = true;
            if (s_open && !nominal_rate_ok())
            {
                channel_close();
                send_bell();
            }
            else
            {
                send_cr();
            }
        }
        else
        {
            send_bell();
        }
        break;
    case SLCAN_CMD_SET_DATA:
        if ((arg == 0u) || (arg == 2u) || (arg == 5u))
        {
            /* Classic bootloader link: the FD data rate has no meaning here. */
            send_cr();
        }
        else
        {
            send_bell();
        }
        break;
    case SLCAN_CMD_MODE:
        s_mode_listen = (arg != 0u);
        if (s_open)
        {
            s_listen = s_mode_listen;
        }
        send_cr();
        break;
    case SLCAN_CMD_AUTO_RETX:
        send_cr();
        break;
    case SLCAN_CMD_VERSION:
    {
        static const char ver[] = "V1.0.0\r";
        (void)tx_push((const uint8_t *)ver, (uint16_t)(sizeof(ver) - 1u));
        break;
    }
    case SLCAN_CMD_ERROR:
    {
        static const char err[] = "E00000000\r";
        (void)tx_push((const uint8_t *)err, (uint16_t)(sizeof(err) - 1u));
        break;
    }
    case SLCAN_CMD_NONE:
    case SLCAN_CMD_BAD:
    default:
        break;
    }
}

static void pump_tx(void)
{
    if (bDeviceState != CONFIGURED)
    {
        tx_clear();
        packet_sent = true;
        return;
    }
    if (packet_sent && (tx_tail != tx_head))
    {
        uint16_t n = tx_count();
        uint16_t contig = (uint16_t)(USB_SLCAN_TX_RING_SIZE - tx_tail);

        if (n > contig)
        {
            n = contig;
        }
        if (n > USB_SLCAN_TX_CHUNK)
        {
            n = USB_SLCAN_TX_CHUNK;
        }
        packet_sent = false;
        USB_Send_DATA(&tx_ring[tx_tail], (uint8_t)n, ENDP1);
        tx_tail = (uint16_t)((tx_tail + n) & USB_SLCAN_TX_MASK);
    }
}

void usb_slcan_poll(void)
{
    uint8_t lines = 0;
    uint8_t b;

    if (reset_pending)
    {
        usb_slcan_reset();
    }

    /* 1. Host -> SLCAN command lines.  Bounded work per call: the callers may
     *    be the bootloader's blocking CAN wait loops and must still kick IWDG. */
    while ((lines < 32u) && usb_rx_pop(&b))
    {
        if ((b == '\r') || (b == '\n'))
        {
            if (line_overflow)
            {
                line_overflow = false;
                line_len = 0;
            }
            else if (line_len > 0u)
            {
                exec_line();
                lines++;
            }
            continue;
        }
        if ((b < 0x20u) || (b > 0x7Eu))
        {
            continue;
        }
        if (line_len < (uint16_t)(sizeof(line_buf) - 1u))
        {
            line_buf[line_len++] = (char)b;
        }
        else
        {
            line_overflow = true;
        }
    }

    /* 2. SLCAN output ring -> USB CDC IN (one packet at a time, wait for the
     *    EP1 IN completion interrupt before sending the next chunk). */
    pump_tx();
}

void usb_slcan_flush(void)
{
    uint32_t start;

    if (bDeviceState != CONFIGURED)
    {
        return;
    }
    if ((tx_tail == tx_head) && packet_sent)
    {
        return;
    }

    start = ticks;
    /* Drain the ASCII TX ring and wait for the final EP1 IN completion. */
    while (((tx_tail != tx_head) || !packet_sent) && (bDeviceState == CONFIGURED))
    {
        usb_slcan_poll();
        OPENBL_IWDG_Refresh();
        if ((uint32_t)(ticks - start) > 250u)
        {
            return;     /* host is not reading: never hang the bootloader */
        }
    }

    /* The last packet just completed in the USB peripheral; give Windows's
     * usbser a short moment to read it before the bootloader drops D+ (the
     * App immediately re-enumerates).  Without this the host can see
     * ClearCommError(13) while reading the GO ACK. */
    while ((bDeviceState == CONFIGURED) && ((uint32_t)(ticks - start) < 30u))
    {
        usb_slcan_poll();
        OPENBL_IWDG_Refresh();
    }
}
