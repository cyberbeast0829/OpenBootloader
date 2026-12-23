/*****************************************************************************
 * Copyright (c) 2019, Nations Technologies Inc.
 *
 * All rights reserved.
 * ****************************************************************************
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * - Redistributions of source code must retain the above copyright notice,
 * this list of conditions and the disclaimer below.
 *
 * Nations' name may not be used to endorse or promote products derived from
 * this software without specific prior written permission.
 *
 * DISCLAIMER: THIS SOFTWARE IS PROVIDED BY NATIONS "AS IS" AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT ARE
 * DISCLAIMED. IN NO EVENT SHALL NATIONS BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
 * LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA,
 * OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
 * LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
 * NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 * ****************************************************************************/



/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __USB_CONF_H
#define __USB_CONF_H

/* Includes ------------------------------------------------------------------*/
/* Exported types ------------------------------------------------------------*/
/* Exported constants --------------------------------------------------------*/
/* Exported macro ------------------------------------------------------------*/
/* Exported functions ------------------------------------------------------- */
/* External variables --------------------------------------------------------*/

/*-------------------------------------------------------------*/
/* EP_NUM */
/* defines how many endpoints are used by the device */
/*-------------------------------------------------------------*/

#define EP_NUM                          (4)

/*-------------------------------------------------------------*/
/* --------------   Buffer Description Table  -----------------*/
/*-------------------------------------------------------------*/
/* buffer table base address */
/* buffer table base address */
#define BTABLE_ADDRESS      (0x00)

/* EP0  */
/* rx/tx buffer base address */
#define ENDP0_RXADDR        (0x40)
#define ENDP0_TXADDR        (0x80)

/* EP1/EP2/EP3 buffer addresses (2-byte PMA units).
 * Kept from the Nations VCP/App CDC layout:
 *   EP1 IN  (0xC0)  = CDC data device -> host
 *   EP2 IN  (0x100) = CDC notification (declared, never sent here)
 *   EP3 OUT (0x110) = CDC data host -> device
 * ENDP1_RXADDR/ENDP3_TXADDR (0x150/0x190) were the App's vendor-interface
 * directions; they are not initialised by this bootloader.  The used buffers
 * still fit inside the 1 KB USBFS packet memory. */
#define ENDP1_TXADDR        (0xC0)
#define ENDP2_TXADDR        (0x100)
#define ENDP3_RXADDR        (0x110)
#define ENDP1_RXADDR        (0x150)
#define ENDP3_TXADDR        (0x190)


/*-------------------------------------------------------------*/
/* -------------------   ISTR events  -------------------------*/
/*-------------------------------------------------------------*/
/* IMR_MSK */
/* mask defining which events has to be handled */
/* by the device application software */
#define IMR_MSK (CTRL_CTRSM  | CTRL_WKUPM | CTRL_ERRORM | CTRL_RSTM )
/* CTRL_ERRORM is in the mask so USB_Istr() clears the sticky ERR flag.
 * Suspend/SOF/ESOF interrupts are left out: this bootloader does not need
 * them (suspend handling would also change bDeviceState). */
//#define IMR_MSK    ( CTRL_CTRSM | CTRL_WKUPM | CTRL_SUSPDM | CTRL_ERRORM  | CTRL_SOFM \
                   | CTRL_ESOFM | CTRL_RSTM )

/*#define CTR_CALLBACK*/
/*#define DOVR_CALLBACK*/
/*#define ERR_CALLBACK*/
/*#define WKUP_CALLBACK*/
/*#define SUSP_CALLBACK*/
/*#define RESET_CALLBACK*/
/*#define SOF_CALLBACK*/
/*#define ESOF_CALLBACK*/

/* CTR service routines。
 *
 * Bootloader 只用 CDC 数据端点：EP1 IN（device->host）和 EP3 OUT（host->device）。
 * 这两个端点由 usb_endp.c 实现；App 的 vendor 方向（EP1 OUT / EP3 IN）以及 CDC
 * notification（EP2）在 bootloader 里都不启用，统一映射到 USB_ProcessNop。
 * usb_istr.c 的 pEpInt_IN/OUT 表通过这里的宏绑定。 */
/* EP1_IN_Callback 在 usb_endp.c 实现（CDC IN 完成） */
#define  EP2_IN_Callback   USB_ProcessNop
#define  EP3_IN_Callback   USB_ProcessNop
#define  EP4_IN_Callback   USB_ProcessNop
#define  EP5_IN_Callback   USB_ProcessNop
#define  EP6_IN_Callback   USB_ProcessNop
#define  EP7_IN_Callback   USB_ProcessNop

#define  EP1_OUT_Callback   USB_ProcessNop
#define  EP2_OUT_Callback   USB_ProcessNop
/* EP3_OUT_Callback 在 usb_endp.c 实现（CDC OUT 收到数据） */
#define  EP4_OUT_Callback   USB_ProcessNop
#define  EP5_OUT_Callback   USB_ProcessNop
#define  EP6_OUT_Callback   USB_ProcessNop
#define  EP7_OUT_Callback   USB_ProcessNop

#endif /* __USB_CONF_H */
