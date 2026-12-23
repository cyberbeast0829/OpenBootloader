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

/**
 * @file usb_desc.c
 * @author Nations
 * @version v1.0.0
 *
 * @copyright Copyright (c) 2019, Nations Technologies Inc. All rights reserved.
 */

/* Includes ------------------------------------------------------------------*/
#include "usbfsd_lib.h"
#include "n32h47x_48x_dbg.h"
#include "usb_desc.h"

/* USB Standard Device Descriptor */
const uint8_t Virtual_Com_Port_DeviceDescriptor[] =
{
    0x12,   /* bLength */
    USB_DEVICE_DESCRIPTOR_TYPE,     /* bDescriptorType */
    0x00,
    0x02,   /* bcdUSB = 2.00 */
    0xEF,   /* bDeviceClass: Miscellaneous (composite device, IADs used) */
    0x02,   /* bDeviceSubClass: Common Class */
    0x01,   /* bDeviceProtocol: Interface Association Descriptor */
    0x40,   /* bMaxPacketSize0 */
    0xD0,   /* idVendor  = 0x16D0 (CANable 2.0) */
    0x16,
    0x7E,   /* idProduct = 0x117E (CANable 2.0) */
    0x11,
    0x01,
    0x02,   /* bcdDevice = 2.01 */
    1,              /* Index of string descriptor describing manufacturer */
    2,              /* Index of string descriptor describing product */
    3,              /* Index of string descriptor describing the device's serial number */
    0x01    /* bNumConfigurations */
};

/* Configuration descriptor: CDC ACM only (no vendor/fibre interface).
 *   9 (config) + 8 (IAD) + 9 (comm itf) + 5 (header) + 5 (call mgmt) +
 *   4 (ACM) + 5 (union) + 7 (EP2 IN notification) + 9 (data itf) +
 *   7 (EP3 OUT) + 7 (EP1 IN) = 75 bytes.
 * Endpoint layout is the App's CDC half: EP1 IN = data device->host,
 * EP2 IN = notification (declared but unused here), EP3 OUT = data
 * host->device.  The App's extra vendor interface (EP1 OUT / EP3 IN) is
 * intentionally NOT described or enabled in this bootloader; the string
 * descriptors below for interface 2 are leftovers from the App and are not
 * referenced by this configuration. */
const uint8_t Virtual_Com_Port_ConfigDescriptor[] =
{
    /*Configuration Descriptor*/
    0x09,   /* bLength: Configuration Descriptor size */
    USB_CONFIGURATION_DESCRIPTOR_TYPE,      /* bDescriptorType: Configuration */
    VIRTUAL_COM_PORT_SIZ_CONFIG_DESC,       /* wTotalLength:no of returned bytes */
    0x00,
    0x02,   /* bNumInterfaces: 2 interfaces (CDC only, no vendor interface) */
    0x01,   /* bConfigurationValue: Configuration value */
    0x00,   /* iConfiguration: Index of string descriptor describing the configuration */
    0xC0,   /* bmAttributes: self powered */
    0x32,   /* MaxPower 100 mA */

    /*Interface Association Descriptor: CDC (virtual COM port)*/
    0x08,   /* bLength */
    USB_INTERFACE_ASSOCIATION_DESCRIPTOR_TYPE,
    0x00,   /* bFirstInterface */
    0x02,   /* bInterfaceCount */
    0x02,   /* bFunctionClass: Communication Interface Class */
    0x02,   /* bFunctionSubClass: Abstract Control Model */
    0x01,   /* bFunctionProtocol: Common AT commands */
    0x04,   /* iFunction: "CyberBeast Virtual Port" */

    /*Interface Descriptor (CDC communication class interface = interface 0)*/
    0x09,   /* bLength: Interface Descriptor size */
    USB_INTERFACE_DESCRIPTOR_TYPE,  /* bDescriptorType: Interface */
    0x00,   /* bInterfaceNumber: Number of Interface */
    0x00,   /* bAlternateSetting: Alternate setting */
    0x01,   /* bNumEndpoints: One endpoints used */
    0x02,   /* bInterfaceClass: Communication Interface Class */
    0x02,   /* bInterfaceSubClass: Abstract Control Model */
    0x01,   /* bInterfaceProtocol: Common AT commands */
    0x06,   /* iInterface: "Protocol" */
    /*Header Functional Descriptor*/
    0x05,   /* bLength: Endpoint Descriptor size */
    0x24,   /* bDescriptorType: CS_INTERFACE */
    0x00,   /* bDescriptorSubtype: Header Func Desc */
    0x10,   /* bcdCDC: spec release number */
    0x01,
    /*Call Management Functional Descriptor*/
    0x05,   /* bFunctionLength */
    0x24,   /* bDescriptorType: CS_INTERFACE */
    0x01,   /* bDescriptorSubtype: Call Management Func Desc */
    0x00,   /* bmCapabilities: D0+D1 */
    0x01,   /* bDataInterface: 1 */
    /*ACM Functional Descriptor*/
    0x04,   /* bFunctionLength */
    0x24,   /* bDescriptorType: CS_INTERFACE */
    0x02,   /* bDescriptorSubtype: Abstract Control Management desc */
    0x02,   /* bmCapabilities */
    /*Union Functional Descriptor*/
    0x05,   /* bFunctionLength */
    0x24,   /* bDescriptorType: CS_INTERFACE */
    0x06,   /* bDescriptorSubtype: Union func desc */
    0x00,   /* bMasterInterface: Communication class interface */
    0x01,   /* bSlaveInterface0: Data Class Interface */
    /*Endpoint 2 Descriptor (notification, IN)*/
    0x07,   /* bLength: Endpoint Descriptor size */
    USB_ENDPOINT_DESCRIPTOR_TYPE,   /* bDescriptorType: Endpoint */
    0x82,   /* bEndpointAddress: (IN2) */
    0x03,   /* bmAttributes: Interrupt */
    VIRTUAL_COM_PORT_INT_SIZE,      /* wMaxPacketSize: */
    0x00,
    0x10,   /* bInterval: */

    /*Data class interface descriptor (interface 1)*/
    0x09,   /* bLength: Endpoint Descriptor size */
    USB_INTERFACE_DESCRIPTOR_TYPE,  /* bDescriptorType: */
    0x01,   /* bInterfaceNumber: Number of Interface */
    0x00,   /* bAlternateSetting: Alternate setting */
    0x02,   /* bNumEndpoints: Two endpoints used */
    0x0A,   /* bInterfaceClass: CDC Data */
    0x00,   /* bInterfaceSubClass: */
    0x00,   /* bInterfaceProtocol: */
    0x00,   /* iInterface: */
    /*Endpoint 3 Descriptor (data OUT: host -> device)*/
    0x07,   /* bLength: Endpoint Descriptor size */
    USB_ENDPOINT_DESCRIPTOR_TYPE,   /* bDescriptorType: Endpoint */
    0x03,   /* bEndpointAddress: (OUT3) */
    0x02,   /* bmAttributes: Bulk */
    VIRTUAL_COM_PORT_DATA_SIZE,             /* wMaxPacketSize: */
    0x00,
    0x00,   /* bInterval: ignore for Bulk transfer */
    /*Endpoint 1 Descriptor (data IN: device -> host)*/
    0x07,   /* bLength: Endpoint Descriptor size */
    USB_ENDPOINT_DESCRIPTOR_TYPE,   /* bDescriptorType: Endpoint */
    0x81,   /* bEndpointAddress: (IN1) */
    0x02,   /* bmAttributes: Bulk */
    VIRTUAL_COM_PORT_DATA_SIZE,             /* wMaxPacketSize: */
    0x00,
    0x00    /* bInterval: ignore for Bulk transfer */
};
typedef char usb_config_desc_size_check[(sizeof(Virtual_Com_Port_ConfigDescriptor) == VIRTUAL_COM_PORT_SIZ_CONFIG_DESC) ? 1 : -1];

/* USB String Descriptors */
const uint8_t Virtual_Com_Port_StringLangID[VIRTUAL_COM_PORT_SIZ_STRING_LANGID] =
{
    VIRTUAL_COM_PORT_SIZ_STRING_LANGID,
    USB_STRING_DESCRIPTOR_TYPE,
    0x09,
    0x04 /* LangID = 0x0409: U.S. English */
};

const uint8_t Virtual_Com_Port_StringVendor[VIRTUAL_COM_PORT_SIZ_STRING_VENDOR] =
{
    VIRTUAL_COM_PORT_SIZ_STRING_VENDOR,     /* Size of Vendor string */
    USB_STRING_DESCRIPTOR_TYPE,             /* bDescriptorType*/
    /* Manufacturer: "CYBERBEAST" */
    'C', 0, 'Y', 0, 'B', 0, 'E', 0, 'R', 0, 'B', 0, 'E', 0, 'A', 0,
    'S', 0, 'T', 0
};

const uint8_t Virtual_Com_Port_StringProduct[VIRTUAL_COM_PORT_SIZ_STRING_PRODUCT] =
{
    VIRTUAL_COM_PORT_SIZ_STRING_PRODUCT,          /* bLength */
    USB_STRING_DESCRIPTOR_TYPE,        /* bDescriptorType */
    /* Product name: "CyberBeast Bootloader" */
    'C', 0, 'y', 0, 'b', 0, 'e', 0, 'r', 0, 'B', 0, 'e', 0, 'a', 0,
    's', 0, 't', 0, ' ', 0, 'B', 0, 'o', 0, 'o', 0, 't', 0, 'l', 0,
    'o', 0, 'a', 0, 'd', 0, 'e', 0, 'r', 0
};
typedef char usb_product_string_size_check[(sizeof(Virtual_Com_Port_StringProduct) == VIRTUAL_COM_PORT_SIZ_STRING_PRODUCT) ? 1 : -1];

/* 运行时由 Virtual_Com_Port_BuildSerial() 从芯片 UID 填 24 位十六进制。
 * 运行时生成而不是固定字符串，避免同一台 PC 上多块板子的设备实例冲突。 */
uint8_t Virtual_Com_Port_StringSerial[VIRTUAL_COM_PORT_SIZ_STRING_SERIAL];

void Virtual_Com_Port_BuildSerial(void)
{
    static const char digits[] = "0123456789ABCDEF";
    /* 原 N32 GetUID()（n32h47x_48x_dbg.c）每次迭代把 num 自增 5 次，会写 14
     * 字节而 UID_LENGTH 只有 12；bootloader 用 ARMCC5 时 uid[12] 紧挨着保存的
     * LR，返回地址被第 13/14 字节覆盖 -> HardFault -> 反复复位。dbg.c 已改为
     * 按 4 字节步进只写 12 字节；这里仍留 16 字节余量，防止以后换回有 bug 的
     * SDK 拷贝再次踩栈。 */
    uint8_t uid[16];
    GetUID(uid);

    Virtual_Com_Port_StringSerial[0] = VIRTUAL_COM_PORT_SIZ_STRING_SERIAL;
    Virtual_Com_Port_StringSerial[1] = USB_STRING_DESCRIPTOR_TYPE;
    for (uint8_t i = 0; i < 12u; i++) {
        Virtual_Com_Port_StringSerial[2u + i * 4u]      = (uint8_t)digits[(uid[i] >> 4) & 0x0Fu];
        Virtual_Com_Port_StringSerial[2u + i * 4u + 1u] = 0;
        Virtual_Com_Port_StringSerial[2u + i * 4u + 2u] = (uint8_t)digits[uid[i] & 0x0Fu];
        Virtual_Com_Port_StringSerial[2u + i * 4u + 3u] = 0;
    }
}

uint8_t Virtual_Com_Port_StringComIntfc[VIRTUAL_COM_PORT_SIZ_STRING_COM_INTFC] =
{
    VIRTUAL_COM_PORT_SIZ_STRING_COM_INTFC,           /* bLength */
    USB_STRING_DESCRIPTOR_TYPE,                   /* bDescriptorType */
    'C', 0, 'y', 0, 'b', 0, 'e', 0, 'r', 0, 'B', 0, 'e', 0, 'a', 0,
    's', 0, 't', 0, ' ', 0, 'V', 0, 'i', 0, 'r', 0, 't', 0, 'u', 0,
    'a', 0, 'l', 0, ' ', 0, 'P', 0, 'o', 0, 'r', 0, 't', 0
};

uint8_t Virtual_Com_Port_StringNativeIntfc[VIRTUAL_COM_PORT_SIZ_STRING_NATIVE_INTFC] =
{
    VIRTUAL_COM_PORT_SIZ_STRING_NATIVE_INTFC,           /* bLength */
    USB_STRING_DESCRIPTOR_TYPE,                   /* bDescriptorType */
    'C', 0, 'y', 0, 'b', 0, 'e', 0, 'r', 0, 'B', 0, 'e', 0, 'a', 0,
    's', 0, 't', 0, ' ', 0, 'M', 0, 'o', 0, 't', 0, 'o', 0, 'r', 0,
    ' ', 0, 'D', 0, 'r', 0, 'i', 0, 'v', 0, 'e', 0, 'r', 0, ' ', 0,
    'D', 0, 'e', 0, 'v', 0, 'i', 0, 'c', 0, 'e', 0
};

uint8_t Virtual_Com_Port_StringComIntfcAbbr[VIRTUAL_COM_PORT_SIZ_STRING_COM_INTFC_ABBR] =
{
    VIRTUAL_COM_PORT_SIZ_STRING_COM_INTFC_ABBR,           /* bLength */
    USB_STRING_DESCRIPTOR_TYPE,                   /* bDescriptorType */
    'P', 0, 'r', 0, 'o', 0, 't', 0, 'o', 0, 'c', 0, 'o', 0, 'l', 0
};

uint8_t Virtual_Com_Port_StringNativeIntfcAbbr[VIRTUAL_COM_PORT_SIZ_STRING_NATIVE_INTFC_ABBR] =
{
    VIRTUAL_COM_PORT_SIZ_STRING_NATIVE_INTFC_ABBR,           /* bLength */
    USB_STRING_DESCRIPTOR_TYPE,                   /* bDescriptorType */
    'C', 0, 'B', 0, 'A', 0, ' ', 0, 'S', 0, 'e', 0, 'r', 0, 'i', 0, 
    'e', 0, 's', 0
};
