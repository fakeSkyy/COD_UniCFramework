/**
 * @file test_board_stm32h7.c
 * @author Kiro
 * @date 2026/8/23
 * @version 1.0
 */

#include "unity.h"

#include <stdbool.h>
#include <stdint.h>

#include "board.h"
#include "case_runner.h"
#include "fdcan.h"
#include "impl_stm32_flash.h" /* IMPL_STM32_FLASH_PARAM_SECTOR */
#include "main.h"
#include "mock_board_deps.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"

enum
{
    DEVICE_TIMEBASE = 0,
    DEVICE_IMU_ACCEL,
    DEVICE_IMU_GYRO,
    DEVICE_STATUS_LED,
    DEVICE_DEBUG_UART,
    DEVICE_BUZZER_PWM,
    DEVICE_IMU_HEATER,
    DEVICE_PARAM_FLASH,
    DEVICE_COUNT
};

static const char* const device_names[DEVICE_COUNT] = {
    "timebase",   "imu_accel",  "imu_gyro",   "status_led",
    "debug_uart", "buzzer_pwm", "imu_heater", "param_flash",
};

static unsigned       contexts[DEVICE_COUNT];
static DWT_Ops_s      dwt_ops;
static SPI_Ops_s      spi_ops;
static UART_Ops_s     uart_ops;
static PWM_Ops_s      pwm_ops;
static Flash_Ops_s    flash_ops;
static CAN_Ops_s      can_ops;
static CAN_Instance_s can_instances[2];

void setUp(void) { mock_board_deps_Init(); }

void tearDown(void)
{
    mock_board_deps_Verify();
    mock_board_deps_Destroy();
}

static void reset_mocks(void)
{
    mock_board_deps_Verify();
    mock_board_deps_Destroy();
    mock_board_deps_Init();
}

static void* accessor(unsigned device)
{
    switch (device)
    {
    case DEVICE_TIMEBASE:
        return Board_GetResources()->timebase;
    case DEVICE_IMU_ACCEL:
        return Board_GetResources()->imu_accel;
    case DEVICE_IMU_GYRO:
        return Board_GetResources()->imu_gyro;
    case DEVICE_STATUS_LED:
        return Board_GetResources()->status_led;
    case DEVICE_DEBUG_UART:
        return Board_GetResources()->debug_uart;
    case DEVICE_BUZZER_PWM:
        return Board_GetResources()->buzzer_pwm;
    case DEVICE_IMU_HEATER:
        return Board_GetResources()->imu_heater;
    case DEVICE_PARAM_FLASH:
        return Board_GetResources()->param_flash;
    default:
        return NULL;
    }
}

static void expect_device(unsigned device, bool ctx_ok, bool init_ok)
{
    void* const ctx = ctx_ok ? &contexts[device] : NULL;

    switch (device)
    {
    case DEVICE_TIMEBASE:
        IMPL_STM32_DWT_CreateCtx_ExpectAndReturn(SystemCoreClock, ctx);
        if (ctx_ok)
        {
            IMPL_STM32_DWT_GetOps_ExpectAndReturn(&dwt_ops);
            PLAT_DWT_Init_ExpectAnyArgsAndReturn(init_ok);
        }
        break;

    case DEVICE_IMU_ACCEL:
        IMPL_STM32_SPI_CreateCtx_ExpectAndReturn(&hspi2, ACCEL_CS_GPIO_Port, ACCEL_CS_Pin,
                                                 SPI_XFER_IT, ctx);
        if (ctx_ok)
        {
            IMPL_STM32_SPI_GetOps_ExpectAndReturn(&spi_ops);
            PLAT_SPI_Init_ExpectAnyArgsAndReturn(init_ok);
        }
        break;

    case DEVICE_IMU_GYRO:
        IMPL_STM32_SPI_CreateCtx_ExpectAndReturn(&hspi2, GYRO_CS_GPIO_Port, GYRO_CS_Pin,
                                                 SPI_XFER_IT, ctx);
        if (ctx_ok)
        {
            IMPL_STM32_SPI_GetOps_ExpectAndReturn(&spi_ops);
            PLAT_SPI_Init_ExpectAnyArgsAndReturn(init_ok);
        }
        break;

    case DEVICE_STATUS_LED:
        IMPL_STM32_SPI_CreateCtx_ExpectAndReturn(&hspi6, NULL, 0u, SPI_XFER_IT, ctx);
        if (ctx_ok)
        {
            IMPL_STM32_SPI_GetOps_ExpectAndReturn(&spi_ops);
            PLAT_SPI_Init_ExpectAnyArgsAndReturn(init_ok);
        }
        break;

    case DEVICE_DEBUG_UART:
        IMPL_STM32_UART_CreateCtx_ExpectAndReturn(&huart10, UART_XFER_IT, ctx);
        if (ctx_ok)
        {
            IMPL_STM32_UART_GetOps_ExpectAndReturn(&uart_ops);
            PLAT_UART_Init_ExpectAnyArgsAndReturn(init_ok);
        }
        break;

    case DEVICE_BUZZER_PWM:
        IMPL_STM32_PWM_CreateCtx_ExpectAndReturn(&htim12, TIM_CHANNEL_2, ctx);
        if (ctx_ok)
        {
            IMPL_STM32_PWM_GetOps_ExpectAndReturn(&pwm_ops);
            PLAT_PWM_Init_ExpectAnyArgsAndReturn(init_ok);
        }
        break;

    case DEVICE_IMU_HEATER:
        IMPL_STM32_PWM_CreateCtx_ExpectAndReturn(&htim3, TIM_CHANNEL_4, ctx);
        if (ctx_ok)
        {
            IMPL_STM32_PWM_GetOps_ExpectAndReturn(&pwm_ops);
            PLAT_PWM_Init_ExpectAnyArgsAndReturn(init_ok);
        }
        break;

    case DEVICE_PARAM_FLASH:
        IMPL_STM32_FLASH_CreateCtx_ExpectAndReturn(IMPL_STM32_FLASH_PARAM_SECTOR, 1u, ctx);
        if (ctx_ok)
        {
            IMPL_STM32_FLASH_GetOps_ExpectAndReturn(&flash_ops);
            PLAT_Flash_Init_ExpectAnyArgsAndReturn(init_ok);
        }
        break;

    default:
        TEST_FAIL_MESSAGE("unknown board device index");
        break;
    }
}

static void test_accessors_are_null_before_first_init(void)
{
    TEST_ASSERT_NULL(Board_GetResources());
    TEST_ASSERT_NULL(Board_FailedDevice());
}

static void test_eight_devices_initialize_in_strict_table_order(void)
{
    for (unsigned i = 0u; i < DEVICE_COUNT; i++)
    {
        expect_device(i, true, true);
    }
    TEST_ASSERT_TRUE(Board_Init());
    TEST_ASSERT_NOT_NULL(Board_GetResources());
    TEST_ASSERT_NULL(Board_FailedDevice());
    void* initial[DEVICE_COUNT];
    for (unsigned i = 0u; i < DEVICE_COUNT; i++)
    {
        initial[i] = accessor(i);
        TEST_ASSERT_NOT_NULL(initial[i]);
    }
    reset_mocks();
    /* No backend calls are expected after the first successful initialization. */
    TEST_ASSERT_TRUE(Board_Init());
    TEST_ASSERT_TRUE(Board_Init());
    for (unsigned i = 0u; i < DEVICE_COUNT; i++)
    {
        TEST_ASSERT_EQUAL_PTR(initial[i], accessor(i));
    }
}

static void assert_failure(unsigned failed, bool ctx_failure)
{
    for (unsigned i = 0u; i <= failed; i++)
    {
        expect_device(i, i != failed || !ctx_failure, i != failed);
    }
    TEST_ASSERT_FALSE(Board_Init());
    TEST_ASSERT_EQUAL_STRING(device_names[failed], Board_FailedDevice());
    reset_mocks();
    /* Failed initialization is latched until reset, including allocated contexts. */
    TEST_ASSERT_FALSE(Board_Init());
    TEST_ASSERT_FALSE(Board_Init());
    TEST_ASSERT_EQUAL_STRING(device_names[failed], Board_FailedDevice());
    TEST_ASSERT_NULL(Board_GetResources());
}

static void test_context_failure_0(void) { assert_failure(0u, true); }
static void test_platform_failure_0(void) { assert_failure(0u, false); }
static void test_context_failure_1(void) { assert_failure(1u, true); }
static void test_platform_failure_1(void) { assert_failure(1u, false); }
static void test_context_failure_2(void) { assert_failure(2u, true); }
static void test_platform_failure_2(void) { assert_failure(2u, false); }
static void test_context_failure_3(void) { assert_failure(3u, true); }
static void test_platform_failure_3(void) { assert_failure(3u, false); }
static void test_context_failure_4(void) { assert_failure(4u, true); }
static void test_platform_failure_4(void) { assert_failure(4u, false); }
static void test_context_failure_5(void) { assert_failure(5u, true); }
static void test_platform_failure_5(void) { assert_failure(5u, false); }
static void test_context_failure_6(void) { assert_failure(6u, true); }
static void test_platform_failure_6(void) { assert_failure(6u, false); }
static void test_context_failure_7(void) { assert_failure(7u, true); }
static void test_platform_failure_7(void) { assert_failure(7u, false); }

static const Board_Resources_s* start_board(void)
{
    for (unsigned i = 0; i < DEVICE_COUNT; ++i)
    {
        expect_device(i, true, true);
    }
    TEST_ASSERT_TRUE(Board_Init());
    const Board_Resources_s* resources = Board_GetResources();
    TEST_ASSERT_NOT_NULL(resources);
    TEST_ASSERT_NOT_NULL(resources->can1);
    TEST_ASSERT_NOT_NULL(resources->can2);
    return resources;
}

static void test_can_buses_persist_without_claiming_nodes(void)
{
    const Board_Resources_s* board  = start_board();
    const CAN_Bus_s*         first  = board->can1;
    const CAN_Bus_s*         second = board->can2;
    TEST_ASSERT_EQUAL_PTR(&hfdcan1, first->ctx);
    TEST_ASSERT_EQUAL_PTR(&hfdcan2, second->ctx);
    TEST_ASSERT_TRUE(Board_Init());
    TEST_ASSERT_EQUAL_PTR(first, Board_GetResources()->can1);
    TEST_ASSERT_EQUAL_PTR(second, Board_GetResources()->can2);
}

static void test_can_range_forwarding_boundaries_and_failure(void)
{
    const CAN_Bus_s*       bus   = start_board()->can2;
    const CAN_NodeConfig_s range = {0x7FFu, 0u, 0x7FFu};
    IMPL_STM32_CAN_CreateCtxRange_ExpectAndReturn(&hfdcan2, 0x7FFu, 0u, 0x7FFu, &contexts[0]);
    IMPL_STM32_CAN_GetOps_ExpectAndReturn(&can_ops);
    PLAT_CAN_Init_ExpectAndReturn(&can_instances[0], &can_ops, &contexts[0], true);
    TEST_ASSERT_TRUE(bus->init_node(bus->ctx, &can_instances[0], &range));
    IMPL_STM32_CAN_CreateCtxRange_ExpectAndReturn(&hfdcan2, 0x7FFu, 0u, 0x7FFu, NULL);
    TEST_ASSERT_FALSE(bus->init_node(bus->ctx, &can_instances[1], &range));
}

static void test_can1_and_can2_forward_handle_and_ids(void)
{
    const Board_Resources_s* board     = start_board();
    const CAN_NodeConfig_s   config    = {0x111u, 0x211u, 0x211u};
    const CAN_Bus_s*         buses[]   = {board->can1, board->can2};
    FDCAN_HandleTypeDef*     handles[] = {&hfdcan1, &hfdcan2};
    for (unsigned i = 0; i < 2; ++i)
    {
        IMPL_STM32_CAN_CreateCtx_ExpectAndReturn(handles[i], 0x111u, 0x211u, &contexts[i]);
        IMPL_STM32_CAN_GetOps_ExpectAndReturn(&can_ops);
        PLAT_CAN_Init_ExpectAndReturn(&can_instances[i], &can_ops, &contexts[i], true);
        TEST_ASSERT_TRUE(buses[i]->init_node(buses[i]->ctx, &can_instances[i], &config));
    }
}

static void test_can_null_context_short_circuits_before_ops_and_create(void)
{
    const CAN_Bus_s*       bus    = start_board()->can1;
    const CAN_NodeConfig_s config = {0x123u, 0x321u, 0x321u};
    IMPL_STM32_CAN_CreateCtx_ExpectAndReturn(&hfdcan1, 0x123u, 0x321u, NULL);
    TEST_ASSERT_FALSE(bus->init_node(bus->ctx, &can_instances[0], &config));
}

static void test_can_create_failure_is_returned(void)
{
    const CAN_Bus_s*       bus    = start_board()->can2;
    const CAN_NodeConfig_s config = {0x124u, 0x421u, 0x421u};
    IMPL_STM32_CAN_CreateCtx_ExpectAndReturn(&hfdcan2, 0x124u, 0x421u, &contexts[0]);
    IMPL_STM32_CAN_GetOps_ExpectAndReturn(&can_ops);
    PLAT_CAN_Init_ExpectAndReturn(&can_instances[0], &can_ops, &contexts[0], false);
    TEST_ASSERT_FALSE(bus->init_node(bus->ctx, &can_instances[0], &config));
}

int main(int argc, char** argv)
{
    APP_CASES_BEGIN();
    APP_CASE(accessors_are_null_before_first_init);
    APP_CASE(eight_devices_initialize_in_strict_table_order);
    APP_CASE(context_failure_0);
    APP_CASE(platform_failure_0);
    APP_CASE(context_failure_1);
    APP_CASE(platform_failure_1);
    APP_CASE(context_failure_2);
    APP_CASE(platform_failure_2);
    APP_CASE(context_failure_3);
    APP_CASE(platform_failure_3);
    APP_CASE(context_failure_4);
    APP_CASE(platform_failure_4);
    APP_CASE(context_failure_5);
    APP_CASE(platform_failure_5);
    APP_CASE(context_failure_6);
    APP_CASE(platform_failure_6);
    APP_CASE(context_failure_7);
    APP_CASE(platform_failure_7);
    APP_CASE(can_buses_persist_without_claiming_nodes);
    APP_CASE(can_range_forwarding_boundaries_and_failure);
    APP_CASE(can1_and_can2_forward_handle_and_ids);
    APP_CASE(can_null_context_short_circuits_before_ops_and_create);
    APP_CASE(can_create_failure_is_returned);
    APP_CASES_END();
}
