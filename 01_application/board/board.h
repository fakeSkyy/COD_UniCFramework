/**
 * @file board.h
 * @author Gao Xing
 * @date 2026/8/6
 * @version 1.0
 */

#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

typedef struct CAN_Bus_s        CAN_Bus_s;
typedef struct DWT_Instance_s   DWT_Instance_s;
typedef struct SPI_Instance_s   SPI_Instance_s;
typedef struct UART_Instance_s  UART_Instance_s;
typedef struct PWM_Instance_s   PWM_Instance_s;
typedef struct Flash_Instance_s Flash_Instance_s;

/** @brief Borrowed platform instances. The board owns their storage until reset. */
typedef struct
{
    const CAN_Bus_s*  can1;
    const CAN_Bus_s*  can2;
    DWT_Instance_s*   timebase;
    SPI_Instance_s*   imu_accel;
    SPI_Instance_s*   imu_gyro;
    SPI_Instance_s*   status_led;
    UART_Instance_s*  debug_uart;
    PWM_Instance_s*   buzzer_pwm;
    PWM_Instance_s*   imu_heater;
    Flash_Instance_s* param_flash;
} Board_Resources_s;

/**
 * @brief Initialize the board: bring up every peripheral instance.
 *
 * Call during single-threaded startup, after the CubeMX MX_*_Init() functions.
 * The first attempt is latched: subsequent calls return the same result without
 * allocating, registering, releasing or reinitializing any device. This function
 * is not thread-safe and must not be called concurrently or from an interrupt.
 * Contexts and successful instances live until reset. After failure, reset the
 * system before trying again; no rollback or runtime destruction is performed.
 * Binding stops at the first failure.
 *
 * @return true when the entire resource set is available.
 */
bool Board_Init(void);

/** @brief Static name of the first failed binding, or NULL if none failed. */
const char* Board_FailedDevice(void);

/**
 * @brief Borrow the complete resource table for application startup.
 * @return NULL before or after a failed Board_Init. After success the table is
 *         immutable until reset. Each instance retains its own concurrency rules.
 */
const Board_Resources_s* Board_GetResources(void);

#endif /* BOARD_H */
