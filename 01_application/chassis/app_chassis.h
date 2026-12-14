/**
 * @file app_chassis.h
 * @author Gao Xing
 * @date 2026/9/3
 * @version 1.0
 */

#ifndef APP_CHASSIS_H
#define APP_CHASSIS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct DWT_Instance_s DWT_Instance_s;
typedef struct CAN_Bus_s      CAN_Bus_s;

/**
 * @brief Create the chassis task: four M3508s on one CAN bus, commanded at 1 kHz.
 *
 * Call once before the scheduler starts.
 *
 * Bring-up creates two CAN nodes: one to transmit the shared control frame, and one
 * claiming the whole 0x201..0x204 feedback range, so every wheel's reply arrives
 * through a single callback.
 *
 * A failure here means a node could not be created or could not join the bus; the task
 * is then not created at all, which leaves the motors unpowered rather than commanded
 * by a loop that cannot hear their feedback.
 *
 * @param clock  Shared timebase, valid until reset.
 * @param can_bus  Borrowed physical bus. The bus and its nodes live until reset.
 * @param priority  Scheduler priority.
 * @return true when every node came up and the task was created.
 */
bool App_Chassis_StartTask(uint8_t priority, DWT_Instance_s* clock, const CAN_Bus_s* can_bus);

/**
 * @brief Whether every motor has reported feedback recently.
 *
 * @return false when any motor is past its offline timeout, or before the task has
 *         run. A disconnected ESC keeps its last feedback in memory, so this is the
 *         only way a caller can tell a still motor from an absent one.
 */
bool App_Chassis_Online(void);

/**
 * @brief Command all four wheels to one speed.
 *
 * @param rpm  Target speed at the output shaft, RPM. Applied on the next task cycle.
 */
void App_Chassis_SetSpeed(float rpm);

#endif /* APP_CHASSIS_H */
