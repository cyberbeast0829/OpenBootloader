/*****************************************************************************
 * N32H47x USB FS device for the bootloader (CDC ACM only).
 *
 * Adapted from robot_mc Core/Src/usb.c (Nations Technologies example,
 * Copyright (c) 2019 Nations Technologies Inc.).  The clock / pin / NVIC
 * setup and the D+ pull-up are kept identical to the App so that the USB
 * (and, on Windows, the COM port) identity stays the same across the
 * App -> bootloader reset.
 *****************************************************************************/

#include "usbfsd_lib.h"
#include "usb_prop.h"
#include "usb_desc.h"
#include "usb.h"
#include "usb_pwr.h"
#include "usb_slcan.h"

/* Peripheral used by the device stack. */
extern LINE_CODING linecoding;

/**
 * @brief  Configures USB Clock input (48MHz), pins, interrupts and starts
 *         the USB device (D+ pull-up).
 */
void MX_USB_Init(void)
{
    NVIC_InitType NVIC_InitStructure;
    EXTI_InitType EXTI_InitStructure;
    GPIO_InitType GPIO_InitStructure;

    RCC_ConfigUSBFSClk(RCC_USBFS_CLKSRC_PLLPRES);
    RCC_ConfigUSBPLLPresClk(RCC_USBPLLCLK_SRC_PLL, RCC_USBPLLCLK_DIV5);
    RCC->CFG3 |= RCC_CFG3_USBFSTM;
    RCC_EnableAPB1PeriphClk(RCC_APB1_PERIPH_USBFS, ENABLE);

    RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_AFIO, ENABLE);
    RCC_EnableAHB1PeriphClk(RCC_AHB_PERIPHEN_GPIOA, ENABLE);

    GPIO_InitStruct(&GPIO_InitStructure);

    GPIO_InitStructure.Pin            = USB_DP_Pin | USB_DM_Pin;
    GPIO_InitStructure.GPIO_Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStructure.GPIO_Alternate = GPIO_AF10;
    GPIO_InitPeripheral(USB_GPIO_Port, &GPIO_InitStructure);

    /* Enable the USB interrupt */
    NVIC_InitStructure.NVIC_IRQChannel                   = USB_FS_LP_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 2;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    /* Enable the USB Wake-up interrupt */
    NVIC_InitStructure.NVIC_IRQChannel                   = USB_FS_WKUP_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 2;
    NVIC_InitStructure.NVIC_IRQChannelSubPriority        = 0;
    NVIC_InitStructure.NVIC_IRQChannelCmd                = ENABLE;
    NVIC_Init(&NVIC_InitStructure);

    /* Configure the EXTI line 18 connected internally to the USB IP */
    EXTI_ClrITPendBit(EXTI_LINE18);
    EXTI_InitStructure.EXTI_Line = EXTI_LINE18;
    EXTI_InitStructure.EXTI_Mode    = EXTI_Mode_Interrupt;
    EXTI_InitStructure.EXTI_Trigger = EXTI_Trigger_Rising;
    EXTI_InitStructure.EXTI_LineCmd = ENABLE;
    EXTI_InitPeripheral(&EXTI_InitStructure);

    /* The serial number must exist before the D+ pull-up / enumeration. */
    Virtual_Com_Port_BuildSerial();
    usb_slcan_init();
    USB_Init();
}

/**
 * @brief  Power-off state handling (called from the suspend/resume code).
 */
void Enter_LowPowerMode(void)
{
    bDeviceState = SUSPENDED;
}

void Leave_LowPowerMode(void)
{
    USB_DeviceMess *pInfo = &Device_Info;

    if (pInfo->CurrentConfiguration != 0)
    {
        bDeviceState = CONFIGURED;
    }
    else
    {
        bDeviceState = ATTACHED;
    }
}

/**
 * @brief  Send one packet on a bulk IN endpoint.
 * @param  ptrBuffer: data, Send_length: <= 63 (callers chunk SLCAN output)
 * @param  endpoint_num: ENDP1 for the CDC data IN pipe
 */
void USB_Send_DATA(uint8_t *ptrBuffer, uint8_t Send_length, uint8_t endpoint_num)
{
    uint16_t n = (Send_length >= VIRTUAL_COM_PORT_DATA_SIZE)
                     ? VIRTUAL_COM_PORT_DATA_SIZE - 1 : Send_length;
    USB_CopyUserToPMABuf((unsigned char*)ptrBuffer, USB_GetEpTxAddr(endpoint_num), n);
    USB_SetEpTxCnt(endpoint_num, n);
    USB_SetEpTxValid(endpoint_num);
}

/**
 * @brief  Cleanly detach the CDC device before jumping to the App.
 *
 * `OPENBL_FLASH_JumpToAddress()` only calls System_DeInit() (RCC_DeInit +
 * SysTick stop), which does not touch the USB peripheral or its NVIC lines.
 * A pending USB IRQ would otherwise fire into the App's vector table before
 * its own USB stack is initialised, so disable and clear everything here.
 */
void USB_CDC_DeInitForJump(void)
{
    NVIC_DisableIRQ(USB_FS_LP_IRQn);
    NVIC_DisableIRQ(USB_FS_WKUP_IRQn);
    NVIC_ClearPendingIRQ(USB_FS_LP_IRQn);
    NVIC_ClearPendingIRQ(USB_FS_WKUP_IRQn);

    PowerOff();
    _DisPortPullup();

    bDeviceState = UNCONNECTED;
}

/************************ (C) COPYRIGHT Nations Technologies Inc. *****END OF FILE****/
