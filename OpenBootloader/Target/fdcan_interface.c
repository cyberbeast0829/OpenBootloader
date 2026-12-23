/**
  ******************************************************************************
  * @file    fdcan_interface.c
  * @author  MCD Application Team
  * @brief   Contains FDCAN HW configuration
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2019 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */

/* Includes ------------------------------------------------------------------*/
#include "platform.h"

#include "openbl_core.h"
#include "openbl_fdcan_cmd.h"

#include "fdcan_interface.h"
#include "iwdg_interface.h"
#include "interfaces_conf.h"
#include "usb_slcan.h"

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/
static FDCAN_InitType       fdcanInitStruct;
static FDCAN_FilterType     sFilterConfig;
static FDCAN_TxHeaderType   TxHeader;
static FDCAN_RxHeaderType   RxHeader;
static FDCAN_MsgRamType     fdcanMsgRamInfo;

/* Where the CAN frames of the OpenBootloader CAN protocol come from.
 * Physical FDCAN2 keeps its original behaviour; the USB CDC-SLCAN virtual
 * bus is a second frame source feeding the exact same command layer.  The
 * source is locked by the first valid SYNC frame (physical checked first). */
typedef enum
{
  CAN_FRAME_SOURCE_NONE = 0,
  CAN_FRAME_SOURCE_FDCAN,
  CAN_FRAME_SOURCE_SLCAN
} CAN_FrameSourceType;

static CAN_FrameSourceType can_frame_source = CAN_FRAME_SOURCE_NONE;

/* Exported variables --------------------------------------------------------*/
uint8_t TxData[FDCAN_RAM_BUFFER_SIZE];
uint8_t RxData[FDCAN_RAM_BUFFER_SIZE];
uint32_t FDCAN_ram[512]; // 用于消息缓冲的RAM，总共512 words

/* Private function prototypes -----------------------------------------------*/
static void OPENBL_FDCAN_Init(void);

/* Private functions ---------------------------------------------------------*/

static void OPENBL_FDCAN_Init(void)
{
  // 确定波特率设置，baudrate=FDCAN Clock/((1+BS1+BS2)*Prescaler)
  // APB1Clock = PCLK1 = 40M
  // 固定升级波特率为500Kbps，波特率预分频器和时间段配置如下（采样点为80%）：
  // prescaler = 4;
  // sync_jump = 2;
  // time_seg1 = 15;
  // time_seg2 = 4;
  // data_prescaler = 4;
  // data_sync_jump = 2;
  // data_time_seg1 = 15;
  // data_time_seg2 = 4;
  FDCAN_DeInit(FDCANx);

  /* FDCAN Init */
  fdcanInitStruct.FrameFormat        = FDCAN_FRAME_CLASSIC;
  fdcanInitStruct.Mode               = FDCAN_MODE_NORMAL;
  fdcanInitStruct.AutoRetransmission = DISABLE;
  fdcanInitStruct.TransmitPause      = DISABLE;
  fdcanInitStruct.ProtocolException  = DISABLE;
  fdcanInitStruct.Prescaler          = 4;
  fdcanInitStruct.SyncJumpWidth      = 2;
  fdcanInitStruct.TimeSeg1           = 15;
  fdcanInitStruct.TimeSeg2           = 4;
  fdcanInitStruct.DataPrescaler      = 4;
  fdcanInitStruct.DataSyncJumpWidth  = 2;
  fdcanInitStruct.DataTimeSeg1       = 15;
  fdcanInitStruct.DataTimeSeg2       = 4;

  /* Message RAM configuration */
  fdcanInitStruct.MsgRamStrAddr      = (uint32_t)FDCAN_ram;  // 使用FDCAN_ram作为消息RAM
  fdcanInitStruct.MsgRamOffset       = 0;
  fdcanInitStruct.StdFilterSize      = 4;
  fdcanInitStruct.ExtFilterSize      = 4;
  fdcanInitStruct.RxFifo0Size        = 8;
  fdcanInitStruct.RxFifo1Size        = 0;
  fdcanInitStruct.RxBufferSize       = 0;
  fdcanInitStruct.TxEventSize        = 0;
  fdcanInitStruct.TxBufferSize       = 0;
  fdcanInitStruct.RxFifo0DataSize    = FDCAN_DATA_BYTES_8;
  fdcanInitStruct.RxFifo1DataSize    = FDCAN_DATA_BYTES_8;
  fdcanInitStruct.RxBufferDataSize   = FDCAN_DATA_BYTES_8;
  fdcanInitStruct.TxBufferDataSize   = FDCAN_DATA_BYTES_8;
  fdcanInitStruct.TxFifoQueueMode    = FDCAN_TX_FIFO_MODE;
  fdcanInitStruct.TxFifoQueueSize    = 8;
  fdcanInitStruct.pMsgInfo           = &fdcanMsgRamInfo;

  if (FDCAN_Init(FDCANx, &fdcanInitStruct) != SUCCESS)
  {
    while (1);
  }

  FDCAN_ConfigTSPrescaler(FDCANx, FDCAN_TIMESTAMP_PRESC_16);
  FDCAN_Config_TS(FDCANx, FDCAN_TIMESTAMP_DISABLE);

  // FDCAN_ConfigTxDelayCompensation(FDCANx, fdcanInitStruct.DataTimeSeg1, fdcanInitStruct.DataTimeSeg1);
  // FDCAN_EnableTxDelayCompensation(FDCANx);

  /* Configure Rx filter */
  sFilterConfig.IdType       = FDCAN_STANDARD_ID;
  sFilterConfig.FilterIndex  = 0;
  sFilterConfig.FilterType   = FDCAN_FILTER_RANGE;
  sFilterConfig.FilterConfig = FDCAN_FILTER_TO_RXFIFO0;
  sFilterConfig.FilterID1    = SYNC_CAN_ID;
  sFilterConfig.FilterID2    = SYNC_CAN_ID; // bootloader时ID默认为0x128
  FDCAN_ConfigFilter(FDCANx, &sFilterConfig);

  /* Prepare Tx Header */
  TxHeader.ID            = 0; // 上位机ID默认为0
  TxHeader.IdType        = FDCAN_STANDARD_ID;
  TxHeader.TxFrameType   = FDCAN_DATA_FRAME;
  TxHeader.DataLength    = FDCAN_DLC_BYTES_8;
  TxHeader.ErrorState    = FDCAN_ESI_PASSIVE;
  TxHeader.BitRateSwitch = FDCAN_BRS_OFF;
  TxHeader.FDFormat      = FDCAN_CLASSIC_CAN;
  TxHeader.TxEventFifo   = FDCAN_NO_TX_EVENTS;
  TxHeader.MsgMarker     = 0;

  /* Start the FDCAN module */
  FDCAN_Start(FDCANx);
}

/* Exported functions --------------------------------------------------------*/

/**
 * @brief  This function is used to configure FDCAN pins and then initialize the used FDCAN instance.
 * @retval None.
 */
void OPENBL_FDCAN_Configuration(void)
{
  GPIO_InitType GPIO_InitStructure;

  RCC_ConfigFDCANPllClk(RCC_FDCAN_PLLSRC_DIV6); // 6分频，240M / 6 = 40M
  RCC_ConfigFDCANClksrc(RCC_FDCAN_CLKSRC_PLL); // 使用PLL作为FDCAN时钟源

  /* Enable all resources clocks */
  RCC_EnableAHB1PeriphClk(RCC_AHB_PERIPHEN_GPIOB, ENABLE);
  RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_AFIO, ENABLE);

  /* Enable FDCAN1 clock */
  RCC_EnableAPB1PeriphClk(RCC_APB1_PERIPH_FDCAN1, ENABLE);
  RCC_EnableAPB1PeriphReset(RCC_APB1_PERIPH_FDCAN1);

  /* FDCAN1 pins configuration
           +-------------+
           |   FDCAN1    |
     +-----+-------------+
     | TX  |    PB13     |
     +-----+-------------+
     | RX  |    PB12     |
     +-----+-------------+ */

  GPIO_InitStructure.Pin            = FDCANx_TX_PIN;
  GPIO_InitStructure.GPIO_Mode      = GPIO_MODE_AF_PP;
  GPIO_InitStructure.GPIO_Pull      = GPIO_PULL_UP;
  GPIO_InitStructure.GPIO_Current   = GPIO_DC_12mA;
  GPIO_InitStructure.GPIO_Slew_Rate = GPIO_SLEW_RATE_FAST;
  GPIO_InitStructure.GPIO_Alternate = FDCANx_TX_AF;
  GPIO_InitPeripheral(FDCANx_TX_GPIO_PORT, &GPIO_InitStructure);

  GPIO_InitStructure.Pin            = FDCANx_RX_PIN;
  GPIO_InitStructure.GPIO_Mode      = GPIO_MODE_INPUT;
  GPIO_InitStructure.GPIO_Alternate = FDCANx_RX_AF;
  GPIO_InitPeripheral(FDCANx_RX_GPIO_PORT, &GPIO_InitStructure);

  OPENBL_FDCAN_Init();
}

/**
 * @brief  This function is used to detect if there is any activity on FDCAN protocol.
 * @retval None.
 */
uint8_t OPENBL_FDCAN_ProtocolDetection(void)
{
  uint8_t detected = 0;
  uint32_t frame_id = 0;
  uint8_t frame_data[8];
  uint8_t frame_len = 0;

  /* The USB CDC-SLCAN host sends its channel-setup commands (C/S6/M0/A1/O)
   * before its first CAN SYNC frame, so keep the SLCAN line parser running
   * while we are still waiting for an interface to be detected. */
  usb_slcan_poll();

  /* check if FIFO 0 receive at least one message */
  if (FDCAN_GetRxFifoFillLevel(FDCANx, FDCAN_RX_FIFO0) > 0)
  {
    if (SYNC_BYTE == OPENBL_FDCAN_ReadByte()) {
      detected = 1;
      can_frame_source = CAN_FRAME_SOURCE_FDCAN;
      /* 回 SYNC 帧自己的 CAN ID（0x128）。TxHeader.ID 在 Init 里是 0，只有
       * GetCommandOpcode 才会按收到的命令更新，不在这里补一句握手 ACK 会发到
       * ID 0，blcan.py 的 sync() 只等 0x128，于是握手永远超时。 */
      TxHeader.ID = RxHeader.ID;
      OPENBL_FDCAN_SendByte(ACK_BYTE);
    }
  }
  else if (usb_slcan_can_rx_available())
  {
    /* Virtual CDC-SLCAN CAN bus: only the SYNC byte on a standard frame
     * selects this source (a plain USB enumeration never does). */
    if (usb_slcan_can_rx_pop(&frame_id, frame_data, &frame_len))
    {
      RxHeader.ID = frame_id;
      TxHeader.ID = frame_id;
      RxData[0] = (frame_len > 0u) ? frame_data[0] : 0u;
      if ((frame_len > 0u) && (frame_data[0] == SYNC_BYTE))
      {
        can_frame_source = CAN_FRAME_SOURCE_SLCAN;
        detected = 1;
        OPENBL_FDCAN_SendByte(ACK_BYTE);
      }
    }
  }

  return detected;
}

/**
 * @brief  This function is used to get the command opcode from the host.
 * @retval Returns the command.
 */
uint8_t OPENBL_FDCAN_GetCommandOpcode(void)
{
  uint8_t command_opc      = 0x0;
  ErrorStatus status       = SUCCESS;
  uint32_t frame_id;
  uint8_t frame_data[8];
  uint8_t frame_len;
  uint32_t i;

  for (;;)
  {
    if (can_frame_source == CAN_FRAME_SOURCE_SLCAN)
    {
      /* Wait for the next frame on the virtual CDC-SLCAN bus.  Poll the
       * SLCAN parser and keep the IWDG alive while waiting. */
      while (!usb_slcan_can_rx_pop(&frame_id, frame_data, &frame_len))
      {
        usb_slcan_poll();
        OPENBL_IWDG_Refresh();
      }
      RxHeader.ID = frame_id;
      TxHeader.ID = frame_id;
      for (i = 0u; i < 8u; i++)
      {
        RxData[i] = (i < frame_len) ? frame_data[i] : 0u;
      }
      command_opc = (uint8_t)RxHeader.ID;
    }
    else
    {
      /* check if FIFO 0 receive at least one message.  Kick the IWDG while waiting:
       * the APP enables it and it survives the reset into the bootloader, so a host
       * that pauses between commands must not let it expire. */
      while (FDCAN_GetRxFifoFillLevel(FDCANx, FDCAN_RX_FIFO0) < 1)
      {
        OPENBL_IWDG_Refresh();
      }

      /* Retrieve Rx messages from RX FIFO0 */
      status = FDCAN_GetRxMsg(FDCANx, FDCAN_RX_FIFO0, &RxHeader, RxData);

      /* Check for errors */
      if (status == ERROR)
      {
        command_opc = ERROR_COMMAND;
        break;
      }

      command_opc = RxHeader.ID;
      TxHeader.ID = RxHeader.ID;
    }

    /* SYNC 是握手而不是命令：已经进入命令模式的设备（检测已锁存）再收到 SYNC 时
     * 回 ACK 并继续等真正的命令，而不是回 NACK。blcan.py 的 upgrade --sync 依赖
     * 这一点：否则第二次握手会被当成未知命令。 */
    if ((RxHeader.ID == SYNC_CAN_ID) && (RxData[0] == SYNC_BYTE))
    {
      OPENBL_FDCAN_SendByte(ACK_BYTE);
      continue;
    }
    break;
  }

  return command_opc;
}

/**
  * @brief  This function is used to read one byte from FDCAN pipe.
  * @retval Returns the read byte.
  */
uint8_t OPENBL_FDCAN_ReadByte(void)
{
  uint8_t buf[8];
  uint32_t frame_id;
  uint8_t frame_data[8];
  uint8_t frame_len;

  if (can_frame_source == CAN_FRAME_SOURCE_SLCAN)
  {
    while (!usb_slcan_can_rx_pop(&frame_id, frame_data, &frame_len))
    {
      usb_slcan_poll();
      OPENBL_IWDG_Refresh();
    }
    RxHeader.ID = frame_id;
    TxHeader.ID = frame_id;
    return (frame_len > 0u) ? frame_data[0] : 0u;
  }

  /* check if FIFO 0 receive at least one message */
  while (FDCAN_GetRxFifoFillLevel(FDCANx, FDCAN_RX_FIFO0) < 1)
  {
    OPENBL_IWDG_Refresh();
  }

  /* Retrieve Rx messages from RX FIFO0 */
  FDCAN_GetRxMsg(FDCANx, FDCAN_RX_FIFO0, &RxHeader, buf);

  return buf[0];
}

/**
  * @brief  This function is used to read bytes from FDCAN pipe.
  * @retval Returns the read byte.
  */
void OPENBL_FDCAN_ReadBytes(uint8_t *Buffer, uint32_t BufferSize)
{
  uint32_t frame_id;
  uint8_t frame_data[8];
  uint8_t frame_len;
  uint32_t i;

  if (can_frame_source == CAN_FRAME_SOURCE_SLCAN)
  {
    while (!usb_slcan_can_rx_pop(&frame_id, frame_data, &frame_len))
    {
      usb_slcan_poll();
      OPENBL_IWDG_Refresh();
    }
    RxHeader.ID = frame_id;
    TxHeader.ID = frame_id;
    for (i = 0u; (i < 8u) && (i < BufferSize); i++)
    {
      Buffer[i] = (i < frame_len) ? frame_data[i] : 0u;
    }
    return;
  }

  /* check if FIFO 0 receive at least one message */
  while (FDCAN_GetRxFifoFillLevel(FDCANx, FDCAN_RX_FIFO0) < 1)
  {
    OPENBL_IWDG_Refresh();
  }

  /* Retrieve Rx messages from RX FIFO0 */
  FDCAN_GetRxMsg(FDCANx, FDCAN_RX_FIFO0, &RxHeader, Buffer);
}

/**
  * @brief  This function is used to send one byte through FDCAN pipe.
  * @param  Byte The byte to be sent.
  * @retval None.
  */
void OPENBL_FDCAN_SendByte(uint8_t Byte)
{
  TxHeader.DataLength = FDCAN_DLC_BYTES_1;

  if (can_frame_source == CAN_FRAME_SOURCE_SLCAN)
  {
    /* One classic 11-bit CAN frame on the virtual CDC-SLCAN bus. */
    (void)usb_slcan_can_tx(TxHeader.ID, &Byte, 1u);
    return;
  }

  while (FDCAN_GetTxFifoFreeLevel(FDCANx) == 0)
  {}

  FDCAN_AddMsgToTxFifoQ(FDCANx, &TxHeader, &Byte);

  /* Wait that the data is completely sent (Tx FIFO empty) */
  while ((FDCANx->IR & FDCAN_IR_TFE) != FDCAN_IR_TFE)
  {}

  /* Clear the complete flag */
  FDCANx->IR = FDCAN_IR_TFE;
}

/**
  * @brief  This function is used to send a buffer using FDCAN.
  * @param  Buffer The data buffer to be sent.
  * @param  BufferSize The size of the data buffer to be sent.
  * @retval None.
  */
void OPENBL_FDCAN_SendBytes(uint8_t *Buffer, uint32_t BufferSize)
{
  TxHeader.DataLength = BufferSize;

  if (can_frame_source == CAN_FRAME_SOURCE_SLCAN)
  {
    /* In this module BufferSize is an FDCAN DLC constant
     * (FDCAN_DLC_BYTES_8 = 8 << 16), not a byte count.  Decode the classic
     * CAN length; also tolerate a plain 1..8 if a caller ever passes one. */
    uint32_t len = (BufferSize >> 16) & 0xFu;
    if ((len == 0u) && (BufferSize > 0u) && (BufferSize <= 8u))
    {
      len = BufferSize;
    }
    if (len > 8u)
    {
      len = 8u;
    }
    (void)usb_slcan_can_tx(TxHeader.ID, Buffer, (uint8_t)len);
    return;
  }

  while (FDCAN_GetTxFifoFreeLevel(FDCANx) == 0)
  {}

  FDCAN_AddMsgToTxFifoQ(FDCANx, &TxHeader, Buffer);

  /* Wait that the data is completely sent (Tx FIFO empty) */
  while ((FDCANx->IR & FDCAN_IR_TFE) != FDCAN_IR_TFE)
  {}

  /* Clear the complete flag */
  FDCANx->IR = FDCAN_IR_TFE;
}
