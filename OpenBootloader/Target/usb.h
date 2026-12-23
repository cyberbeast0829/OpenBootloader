/*****************************************************************************
 * N32H47x USB FS device for the bootloader (CDC ACM only).
 *
 * Adapted from robot_mc Core/Inc/usb.h (Nations Technologies example).
 *****************************************************************************/
#ifndef __USB_H
#define __USB_H
#ifdef __cplusplus
extern "C" {
#endif

#include "usbfsd_type.h"
#include "usbfsd_regs.h"
#include "usbfsd_mem.h"
#include "usb_desc.h"
#include "main.h"

/* USB FS pins (same as robot_mc hw_config.h / PA11-PA12 AF10). */
#define USB_GPIO_Port                   GPIOA
#define USB_DP_Pin                      GPIO_PIN_12
#define USB_DM_Pin                      GPIO_PIN_11

/* Exported functions ------------------------------------------------------- */
void MX_USB_Init(void);
void Enter_LowPowerMode(void);
void Leave_LowPowerMode(void);
void USB_Send_DATA(uint8_t *ptrBuffer, uint8_t Send_length, uint8_t endpoint_num);

/* Re-initialise the USB CDC device for Go: disconnect D+ so the host sees a
 * clean detach, disable the USB interrupts and leave the peripheral idle. */
void USB_CDC_DeInitForJump(void);

#ifdef __cplusplus
}
#endif

#endif  /* __USB_H */

/************************ (C) COPYRIGHT STMicroelectronics *****END OF FILE****/
