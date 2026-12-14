/**
 * @file tasks_deps.h
 * @author Kiro
 * @date 2026/8/23
 * @version 1.0
 */

#ifndef TASKS_DEPS_H
#define TASKS_DEPS_H

#include <stdbool.h>
#include <stdint.h>

#define PLAT_ALLOW_CONSTRUCTION
#include "app_chassis.h"
#include "app_imu.h"
#include "app_telemetry.h"
#include "board.h"
#include "plat_can.h"
#include "plat_dwt.h"
#include "plat_pwm.h"
#include "plat_spi.h"
#include "plat_uart.h"
#include "util_log.h"

const Board_Resources_s* Board_GetResources(void);
bool                     App_Telemetry_Init(UART_Instance_s* uart);

void PLAT_Task_FaultInit(void);
bool App_Indicator_StartTask(uint8_t priority, SPI_Instance_s* led_spi, PWM_Instance_s* buzzer_pwm);
bool App_Health_StartTask(uint8_t priority, DWT_Instance_s* timebase);
bool App_Imu_StartTask(uint8_t priority, const App_Imu_Resources_s* resources);
bool App_Chassis_StartTask(uint8_t priority, DWT_Instance_s* clock, const CAN_Bus_s* can_bus);
void App_Indicator_SetFault(uint8_t code);
bool PLAT_Task_StartScheduler(void);
void UTIL_Log_Write(UTIL_Log_Level_e level, const char* tag, const char* fmt, ...);

#endif /* TASKS_DEPS_H */
