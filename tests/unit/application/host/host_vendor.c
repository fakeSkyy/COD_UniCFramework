/**
 * @file host_vendor.c
 * @author Kiro
 * @date 2026/8/23
 * @version 1.0
 */

#include "adc.h"
#include "fdcan.h"
#include "i2c.h"
#include "main.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"

uint32_t SystemCoreClock = 550000000u;

ADC_HandleTypeDef   hadc1              = {.instance = 1u};
I2C_HandleTypeDef   hi2c1              = {.instance = 1u};
FDCAN_HandleTypeDef hfdcan1            = {.instance = 1u};
FDCAN_HandleTypeDef hfdcan2            = {.instance = 2u};
SPI_HandleTypeDef   hspi2              = {.instance = 2u};
SPI_HandleTypeDef   hspi6              = {.instance = 6u};
UART_HandleTypeDef  huart10            = {.instance = 10u};
TIM_HandleTypeDef   htim12             = {.instance = 12u};
TIM_HandleTypeDef   htim3              = {.instance = 3u};
GPIO_TypeDef        host_accel_cs_port = {.instance = 1u};
GPIO_TypeDef        host_gyro_cs_port  = {.instance = 2u};
