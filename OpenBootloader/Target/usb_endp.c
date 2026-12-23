/*****************************************************************************
 * N32H47x USB FS endpoints for the bootloader CDC-SLCAN bridge.
 *
 * Adapted from robot_mc Core/Src/usb_endp.c (Nations Technologies example).
 * Only the two CDC data endpoints are used:
 *   EP1 IN  - device -> host (SLCAN ASCII responses)
 *   EP3 OUT - host -> device (SLCAN ASCII commands / frames)
 * The interrupt handler only moves bytes between the USB PMA and the SLCAN
 * byte ring / sets the packet-sent flag; parsing and bootloader work stay in
 * the main loop (and in the existing FDCAN wait loops).
 *****************************************************************************/

#include "usbfsd_lib.h"
#include "usb_desc.h"
#include "usbfsd_mem.h"
#include "usb.h"
#include "usb_istr.h"
#include "usb_pwr.h"
#include "usb_slcan.h"

/* Written from EP1_IN_Callback (interrupt), polled by usb_slcan_poll(). */
volatile bool packet_sent = false;

/**
 * @brief  EP1_IN_Callback: one CDC IN packet has been sent; release the
 *         endpoint so usb_slcan_poll() can hand over the next chunk.
 */
void EP1_IN_Callback(void)
{
    SetEPTxStatus(ENDP1, EP_TX_NAK);
    packet_sent = true;
}

/**
 * @brief  EP3_OUT_Callback: CDC OUT packet received.  Copy the bytes into
 *         the SLCAN byte ring (interrupt context, bounded work) and re-arm
 *         the endpoint for the next packet.
 */
void EP3_OUT_Callback(void)
{
    uint8_t buf[VIRTUAL_COM_PORT_DATA_SIZE];
    uint32_t len = USB_GetEpRxCnt(ENDP3);
    uint32_t i;

    if (len > sizeof(buf))
    {
        len = sizeof(buf);
    }

    USB_CopyPMAToUserBuf(buf, ENDP3_RXADDR, len);
    for (i = 0; i < len; i++)
    {
        usb_slcan_rx_byte(buf[i]);
    }

    /* Re-arm the OUT endpoint (the hardware NAKs further packets until we do). */
    USB_SetEpRxValid(ENDP3);
}

/************************ (C) COPYRIGHT Nations Technologies Inc. *****END OF FILE****/
