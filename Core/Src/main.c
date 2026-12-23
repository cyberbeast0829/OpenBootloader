/**
  ******************************************************************************
  * @file    main.c
  * @author  MCD Application Team
  * @brief   Main program body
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
#include "main.h"
#include "app_openbootloader.h"
#include "common_interface.h"
#include "flash_interface.h"
#include "interfaces_conf.h"
#include "iwdg_interface.h"
#include "usb.h"
#include "usb_pwr.h"
#include "usb_slcan.h"

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
#define BOOTLOADER_MAGIC_VALUE  0xB00710ADU

/* No host activity: jump to the App after this many ticks (1 ms SysTick). */
#define BOOT_WAIT_MS             200U
/* If the USB host has already enumerated the CDC device (or is opening the
 * COM port), give it a little longer to send the first SLCAN/CAN SYNC.  This
 * only matters for cold-boot recovery (no magic from the App); an App that
 * asked for the bootloader keeps force_bootloader=1 and never times out. */
#define BOOT_USB_GRACE_MS        1500U
/*
 * Direct pointer to the UNINIT RAM location shared with APP.
 * Must match APP's _reboot_cookie address (RW_IRAM2 in scatter file = 0x20023FF0).
 * Using volatile pointer avoids optimizer removing the read.
 * The UNINIT scatter region ensures startup code never zeroes this address.
 */
#define BOOT_MAGIC_ADDR  ((volatile uint32_t *)0x20023FF0U)
/* Private macro -------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/
uint32_t appAddr = 0x08008000;
/* Private function prototypes -----------------------------------------------*/
static void SystemClock_Config(void);
static void gate_driver_pins_pull_low(void);
extern uint32_t ticks;
/* Private functions ---------------------------------------------------------*/

/* 预驱输入脚：
 *   GHS_U=PA8  GHS_V=PA9  GHS_W=PA10
 *   GLS_U=PB13 GLS_V=PB14 GLS_W=PB15     （CBL89 等当前型号）
 *   GLS_U=PA7  GLS_V=PB0  GLS_W=PB1      （部分其它型号驱动板）
 * 旧板宏 MUX1=PB15 在这块板上就是 GLS_W，绝不能像原来那样当普通 GPIO 拉高；
 * MUX2 在本板也没有接口复用用途，已不再驱动。bootloader 里把所有型号可能
 * 用作预驱输入的这些脚一起主动驱动为低（PA7 在本板是 NTC 输入、PB0/PB1 未用，
 * bootloader 不采样这些通道，拉低无害），跳回 App 后由 App 重新初始化。 */
static void gate_driver_pins_pull_low(void)
{
  GPIO_InitType GPIO_InitStructure;
  const uint32_t gpioa_pins = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10;
  const uint32_t gpiob_pins = GPIO_PIN_0 | GPIO_PIN_1
                            | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;

  RCC_EnableAHB1PeriphClk(RCC_AHB_PERIPHEN_GPIOA | RCC_AHB_PERIPHEN_GPIOB, ENABLE);

  /* 先切成带内部下拉的输入（只有复位后的默认状态），再写 0 输出锁存并
   * 切成推挽输出，保证全程没有高电平毛刺。 */
  GPIO_InitStruct(&GPIO_InitStructure);
  GPIO_InitStructure.GPIO_Mode  = GPIO_MODE_INPUT;
  GPIO_InitStructure.GPIO_Pull  = GPIO_PULL_DOWN;
  GPIO_InitStructure.GPIO_Current = GPIO_DC_2mA;
  GPIO_InitStructure.GPIO_Slew_Rate = GPIO_SLEW_RATE_SLOW;

  GPIO_InitStructure.Pin = gpioa_pins;
  GPIO_InitPeripheral(GPIOA, &GPIO_InitStructure);
  GPIO_InitStructure.Pin = gpiob_pins;
  GPIO_InitPeripheral(GPIOB, &GPIO_InitStructure);

  GPIO_ResetBits(GPIOA, gpioa_pins);
  GPIO_ResetBits(GPIOB, gpiob_pins);

  GPIO_InitStructure.GPIO_Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStructure.GPIO_Pull  = GPIO_NO_PULL;
  GPIO_InitStructure.Pin = gpioa_pins;
  GPIO_InitPeripheral(GPIOA, &GPIO_InitStructure);
  GPIO_InitStructure.Pin = gpiob_pins;
  GPIO_InitPeripheral(GPIOB, &GPIO_InitStructure);
}

void GPIO_Init(void)
{
  RCC_EnableAPB2PeriphClk(RCC_APB2_PERIPH_AFIO, ENABLE);

  /* App 软复位不保留 GPIO 配置：bootloader 一进来就把所有预驱输入脚拉低。
   * MUX1/MUX2 旧板复用开关在本板没有用途，不再初始化（尤其不能拉高 PB15）。 */
  gate_driver_pins_pull_low();
}

/**
  * @brief  Main program
  * @param  None
  * @retval None
  */
int main(void)
{
  uint32_t last_ticks = 0;
  uint8_t force_bootloader = 0;

  /* Configure the System clock */
  SystemClock_Config();

  /* Check magic value: APP requested bootloader mode */
  if (*BOOT_MAGIC_ADDR == BOOTLOADER_MAGIC_VALUE) {
    force_bootloader = 1;
    *BOOT_MAGIC_ADDR = 42;  /* Clear only the bootloader request, so the
                             * bootloader is not re-entered on the next reset. */
  }
  /* Do NOT clear the address otherwise: the APP may have written a different
   * cookie (e.g. 0xDEADBEEF to enter the ROM DFU bootloader via
   * ODrive::enter_dfu_mode()).  That cookie must survive until the APP's
   * early_start_checks() reads it, otherwise the DFU request is lost. */

  GPIO_Init();

  NVIC_PriorityGroupConfig(NVIC_PriorityGroup_4);

  OpenBootloader_Init();
  /* CDC-only USB device + SLCAN virtual CAN bus (see usb_slcan.c). */
  MX_USB_Init();

	Common_EnableIrq();

  /* Infinite loop */
  last_ticks = ticks;
  while (1)
  {
    /* APP 软复位进来时 IWDG 还在跑（它一上电就启用，只有上电复位才停），必须一直喂 */
    OPENBL_IWDG_Refresh();

    if (0 == OpenBootloader_ProtocolDetection()) {
      if (!force_bootloader && (usb_cdc_dtr == 0u)) {
        uint32_t elapsed = ticks - last_ticks;
        if (elapsed > BOOT_WAIT_MS) {
          /* A host that enumerated the CDC gets a grace window to open the
           * COM port (which asserts DTR) and send its SYNC.  With no host
           * attached (bDeviceState still UNCONNECTED) the old 200 ms rule
           * applies unchanged. */
          if ((bDeviceState == UNCONNECTED) ||
              (elapsed > (BOOT_WAIT_MS + BOOT_USB_GRACE_MS))) {
            OPENBL_FLASH_JumpToAddress(appAddr);
          }
        }
      }
    }
  }
}

/**
  * @brief  System Clock Configuration
  * @param  None
  * @retval None
  */
static void SystemClock_Config(void)
{
  RCC_ConfigHclk(RCC_SYSCLK_DIV1); // HCLK = SYSCLK
  RCC_ConfigPclk1(RCC_HCLK_DIV4); // PCLK1 = 200M / 4
  RCC_ConfigPclk2(RCC_HCLK_DIV2); // PCLK2 = 200M / 2

  SysTick_CLKSourceConfig(SysTick_CLKSource_HCLK);
  SysTick_Config(SystemCoreClock / 1000);
}

void System_DeInit(void)
{
  RCC_DeInit();
  SysTick->CTRL&=~SysTick_CTRL_ENABLE_Msk; // 关掉SysTick
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}

#ifdef  USE_FULL_ASSERT

/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */

  /* Infinite loop */
  while (1)
  {
  }
}
#endif
