/**
 * @file app_imu.h
 * @brief Attitude reference: BMI088 + AHRS on a 1 kHz task, with die heating.
 */

#ifndef APP_IMU_H
#define APP_IMU_H

#include <stdbool.h>
#include <stdint.h>

typedef struct SPI_Instance_s   SPI_Instance_s;
typedef struct PWM_Instance_s   PWM_Instance_s;
typedef struct Flash_Instance_s Flash_Instance_s;
typedef struct DWT_Instance_s   DWT_Instance_s;

/** @brief Sensor ports and shared clock are required. Heater and storage are optional. */
typedef struct
{
    SPI_Instance_s*   spi_accel;
    SPI_Instance_s*   spi_gyro;
    DWT_Instance_s*   timebase;
    PWM_Instance_s*   heater;
    Flash_Instance_s* flash;
} App_Imu_Resources_s;

/**
 * @brief Bring up the sensor and start the task.
 *
 * Bring-up runs here, before the task exists, so the BMI088 reset waits and the
 * gyro-bias averaging happen ahead of the scheduler. Everything on that path
 * blocks through PLAT_DWT_Delay_*, never a semaphore, so it is safe there.
 * Keep the board stationary: calibration waits for 10 seconds of stable die
 * temperature, then averages about 20 seconds while maintaining heater control.
 * Warm-up and calibration retries share a 5-minute budget. Failure raises an uncalibrated
 * fault and leaves the attitude task running; it does not overwrite stored bias.
 *
 * A bring-up failure does NOT fail this call: it raises a fault, logs, and still
 * returns true, because App_StartTasks treats false as fatal to the scheduler and
 * a missing IMU is not. The attitude task is simply not created.
 *
 * @param resources  Consumed before scheduling. Instances must live until reset.
 * @param priority  FreeRTOS priority.
 * @return false only when PLAT_Task_Create itself fails.
 */
bool App_Imu_StartTask(uint8_t priority, const App_Imu_Resources_s* resources);

/**
 * @brief Whether the attitude estimate means anything yet.
 *
 * The accessors below return 0 both when the estimate is unavailable and when the
 * vehicle is genuinely level, so a caller acting on roll or pitch must test this
 * first rather than read a zero as "flat".
 */
bool App_Imu_Online(void);

/** @brief Roll in radians, [-pi, pi], or 0 when not online. */
float App_Imu_Roll(void);

/** @brief Pitch in radians, [-pi/2, pi/2], or 0 when not online. */
float App_Imu_Pitch(void);

/**
 * @brief Yaw in radians, [-pi, pi], or 0 when not online.
 *
 * Drifts without bound: nothing observes rotation about gravity on this board, so
 * yaw is dead-reckoned from the gyro. Usable as a short-term relative heading, not
 * an absolute one.
 */
float App_Imu_Yaw(void);

/** @brief Orientation quaternion [w x y z], unit norm, or NULL when not ready. */
const float* App_Imu_Quat(void);

/** @brief Body angular rate, rad/s, or NULL when not ready. */
const float* App_Imu_Rate(void);

/** @brief Die temperature in degrees Celsius, or 0 when not ready. */
float App_Imu_Temp(void);

/** @brief Commanded heater duty, percent of full scale. */
float App_Imu_HeaterDuty(void);

/** @brief Whether a gyro bias was established; false means yaw drifts fast. */
bool App_Imu_Calibrated(void);

/**
 * @brief Allow runtime Z-axis gyro bias learning during confirmed standstill.
 *
 * Disabled by default. A single application mode owner must pass true only when
 * physically stationary, and false BEFORE permitting motion. Small real rotation
 * cannot be distinguished from bias by the IMU's plausibility checks.
 * Requests are atomic; the IMU task applies them on its next sample. After two
 * stable seconds it adapts with a 30-second time constant. Repeated true calls
 * retain progress; leaving and re-entering restarts the stable window.
 * Learned bias stays in RAM after disabling; no Flash write or yaw reset occurs.
 * Call after successful bring-up. This does not provide an absolute heading.
 */
void App_Imu_SetStationary(bool stationary);

/** @brief Task periods that ran late. */
uint32_t App_Imu_Overruns(void);

#endif /* APP_IMU_H */
