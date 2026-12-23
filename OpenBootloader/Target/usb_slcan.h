/**
  ******************************************************************************
  * @file    usb_slcan.h
  * @brief   Bootloader USB CDC-SLCAN virtual CAN bus.
  *
  * The App uses its USB CDC as a CANable/SLCAN adapter.  The bootloader
  * exposes a CDC-only device with the same SLCAN command set.  A CAN frame
  * received from the SLCAN host is pushed into a small virtual receive queue
  * (point-to-point bus, no physical FDCAN involved); the existing
  * OpenBootloader CAN command layer consumes those frames as if they came
  * from FDCAN2 and its replies are encoded back to SLCAN frames.
  ******************************************************************************
  */
#ifndef USB_SLCAN_H
#define USB_SLCAN_H

#include <stdbool.h>
#include <stdint.h>
#include "slcan_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

/* USB CDC OUT byte (called from the USB interrupt): bounded ring push only. */
void usb_slcan_rx_byte(uint8_t b);

/* Main loop / wait-loop service: parse SLCAN lines, execute commands, move
 * queued SLCAN output to the CDC IN endpoint. */
void usb_slcan_poll(void);

/* Block until every queued SLCAN ASCII response has actually completed on
 * the CDC IN endpoint (bounded wait).  Called before the bootloader detaches
 * USB and jumps: without it the two ACK frames of GO are still only in the
 * software TX ring and the host sees the COM port vanish with no answer. */
void usb_slcan_flush(void);

/* Reset the SLCAN channel and its queues.  Main-loop context only (init, or
 * usb_slcan_poll() handling usb_slcan_on_usb_reset()). */
void usb_slcan_reset(void);
void usb_slcan_init(void);

/* USB bus-reset ISR hook: only records that the main loop must run
 * usb_slcan_reset().  The rings are also read/written by the main loop
 * (usb_slcan_poll/pump_tx), so touching their indices from the ISR races with
 * an in-flight tx_tail update; the actual reset is therefore deferred. */
void usb_slcan_on_usb_reset(void);

/* Virtual CAN bus: SLCAN host -> bootloader CAN protocol. */
bool usb_slcan_can_rx_available(void);
bool usb_slcan_can_rx_pop(uint32_t *id, uint8_t *data, uint8_t *len);

/* Virtual CAN bus: bootloader CAN protocol -> SLCAN host.
 * Only classic 11-bit data frames with len <= 8 are used by the bootloader
 * protocol; returns false only if the internal output ring is full. */
bool usb_slcan_can_tx(uint32_t id, const uint8_t *data, uint8_t len);

bool usb_slcan_channel_open(void);

/* DTR state from the CDC SET_CONTROL_LINE_STATE request (set by usb_prop.c).
 * A host that opens the COM port asserts DTR; the bootloader uses this as a
 * "host really wants to talk" signal for its cold-boot handshake window. */
extern volatile uint8_t usb_cdc_dtr;

#ifdef __cplusplus
}
#endif

#endif /* USB_SLCAN_H */
