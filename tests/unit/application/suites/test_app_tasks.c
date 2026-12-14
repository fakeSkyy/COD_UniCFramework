/**
 * @file test_app_tasks.c
 * @author Kiro
 * @date 2026/8/23
 * @version 1.0
 */

#include "unity.h"

#include "app_tasks.h"
#include "case_runner.h"
#include "mock_tasks_deps.h"
#include "plat_flash.h"

static DWT_Instance_s          timebase;
static SPI_Instance_s          accel, gyro, led;
static PWM_Instance_s          heater, buzzer;
static UART_Instance_s         uart;
static Flash_Instance_s        flash;
static const CAN_Bus_s         can1  = {.ctx = &accel};
static const CAN_Bus_s         can2  = {.ctx = &gyro};
static const Board_Resources_s board = {
    .can1        = &can1,
    .can2        = &can2,
    .timebase    = &timebase,
    .imu_accel   = &accel,
    .imu_gyro    = &gyro,
    .status_led  = &led,
    .debug_uart  = &uart,
    .buzzer_pwm  = &buzzer,
    .imu_heater  = &heater,
    .param_flash = &flash,
};
static const App_Imu_Resources_s imu = {
    .spi_accel = &accel,
    .spi_gyro  = &gyro,
    .timebase  = &timebase,
    .heater    = &heater,
    .flash     = &flash,
};

void setUp(void) { mock_tasks_deps_Init(); }

void tearDown(void)
{
    mock_tasks_deps_Verify();
    mock_tasks_deps_Destroy();
}

static void test_missing_resources_stop_startup(void)
{
    PLAT_Task_FaultInit_Expect();
    Board_GetResources_ExpectAndReturn(NULL);
    UTIL_Log_Write_Expect(UTIL_LOG_ERROR, "app", "board resources unavailable");
    TEST_ASSERT_FALSE(App_StartTasks());
}

static void test_indicator_failure_short_circuits(void)
{
    PLAT_Task_FaultInit_Expect();
    Board_GetResources_ExpectAndReturn(&board);
    App_Indicator_StartTask_ExpectAndReturn(0u, board.status_led, board.buzzer_pwm, false);
    UTIL_Log_Write_Expect(UTIL_LOG_ERROR, "app", "could not create indicator task");
    TEST_ASSERT_FALSE(App_StartTasks());
}

static void test_health_failure_short_circuits(void)
{
    PLAT_Task_FaultInit_Expect();
    Board_GetResources_ExpectAndReturn(&board);
    App_Indicator_StartTask_ExpectAndReturn(0u, board.status_led, board.buzzer_pwm, true);
    App_Health_StartTask_ExpectAndReturn(1u, board.timebase, false);
    UTIL_Log_Write_Expect(UTIL_LOG_ERROR, "app", "could not create health task");
    TEST_ASSERT_FALSE(App_StartTasks());
}

static void test_imu_failure_short_circuits(void)
{
    PLAT_Task_FaultInit_Expect();
    Board_GetResources_ExpectAndReturn(&board);
    App_Indicator_StartTask_ExpectAndReturn(0u, board.status_led, board.buzzer_pwm, true);
    App_Health_StartTask_ExpectAndReturn(1u, board.timebase, true);
    App_Imu_StartTask_ExpectAndReturn(2u, &imu, false);
    UTIL_Log_Write_Expect(UTIL_LOG_ERROR, "app", "could not create imu task");
    TEST_ASSERT_FALSE(App_StartTasks());
}

static void test_scheduler_failure_after_ordered_creation(void)
{
    PLAT_Task_FaultInit_Expect();
    Board_GetResources_ExpectAndReturn(&board);
    App_Indicator_StartTask_ExpectAndReturn(0u, board.status_led, board.buzzer_pwm, true);
    App_Health_StartTask_ExpectAndReturn(1u, board.timebase, true);
    App_Imu_StartTask_ExpectAndReturn(2u, &imu, true);
    App_Telemetry_Init_ExpectAndReturn(board.debug_uart, true);
    App_Chassis_StartTask_ExpectAndReturn(3u, board.timebase, board.can1, true);
    UTIL_Log_Write_Expect(UTIL_LOG_INFO, "app", "starting scheduler");
    PLAT_Task_StartScheduler_ExpectAndReturn(false);
    UTIL_Log_Write_Expect(UTIL_LOG_ERROR, "app", "scheduler failed to start");
    TEST_ASSERT_FALSE(App_StartTasks());
}

static void test_scheduler_true_defensive_return(void)
{
    PLAT_Task_FaultInit_Expect();
    Board_GetResources_ExpectAndReturn(&board);
    App_Indicator_StartTask_ExpectAndReturn(0u, board.status_led, board.buzzer_pwm, true);
    App_Health_StartTask_ExpectAndReturn(1u, board.timebase, true);
    App_Imu_StartTask_ExpectAndReturn(2u, &imu, true);
    App_Telemetry_Init_ExpectAndReturn(board.debug_uart, false);
    UTIL_Log_Write_Expect(UTIL_LOG_WARN, "app", "telemetry unavailable");
    App_Chassis_StartTask_ExpectAndReturn(3u, board.timebase, board.can1, true);
    UTIL_Log_Write_Expect(UTIL_LOG_INFO, "app", "starting scheduler");
    PLAT_Task_StartScheduler_ExpectAndReturn(true);
    TEST_ASSERT_FALSE(App_StartTasks());
}

/**
 * @brief A chassis that cannot come up must not stop the firmware.
 *
 * The three tasks above it are fatal on failure; this one is not, and that asymmetry
 * is deliberate: the chassis is the only task whose bring-up depends on hardware
 * outside this board — two CAN nodes and four ESCs that are simply unpowered on a
 * bench. Making it fatal would mean no bench session without a full robot.
 */
static void test_chassis_failure_is_not_fatal(void)
{
    PLAT_Task_FaultInit_Expect();
    Board_GetResources_ExpectAndReturn(&board);
    App_Indicator_StartTask_ExpectAndReturn(0u, board.status_led, board.buzzer_pwm, true);
    App_Health_StartTask_ExpectAndReturn(1u, board.timebase, true);
    App_Imu_StartTask_ExpectAndReturn(2u, &imu, true);
    App_Telemetry_Init_ExpectAndReturn(board.debug_uart, true);
    App_Chassis_StartTask_ExpectAndReturn(3u, board.timebase, board.can1, false);
    UTIL_Log_Write_Expect(UTIL_LOG_WARN, "app", "chassis unavailable; wheels will not be driven");
    App_Indicator_SetFault_Expect(4u);
    UTIL_Log_Write_Expect(UTIL_LOG_INFO, "app", "starting scheduler");
    PLAT_Task_StartScheduler_ExpectAndReturn(false);
    UTIL_Log_Write_Expect(UTIL_LOG_ERROR, "app", "scheduler failed to start");

    /* False here is the scheduler's doing, not the chassis's — the sequence reached
     * StartScheduler at all, which is the property under test. */
    TEST_ASSERT_FALSE(App_StartTasks());
}

int main(int argc, char** argv)
{
    APP_CASES_BEGIN();
    APP_CASE(missing_resources_stop_startup);
    APP_CASE(indicator_failure_short_circuits);
    APP_CASE(health_failure_short_circuits);
    APP_CASE(imu_failure_short_circuits);
    APP_CASE(scheduler_failure_after_ordered_creation);
    APP_CASE(scheduler_true_defensive_return);
    APP_CASE(chassis_failure_is_not_fatal);
    APP_CASES_END();
}
