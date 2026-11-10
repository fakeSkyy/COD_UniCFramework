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
        return Board_Timebase();
    case DEVICE_IMU_ACCEL:
        return Board_ImuAccel();
    case DEVICE_IMU_GYRO:
        return Board_ImuGyro();
    case DEVICE_STATUS_LED:
        return Board_StatusLed();
    case DEVICE_DEBUG_UART:
        return Board_DebugUart();
    case DEVICE_BUZZER_PWM:
        return Board_BuzzerPWM();
    case DEVICE_IMU_HEATER:
        return Board_ImuHeater();
    case DEVICE_PARAM_FLASH:
        return Board_ParamFlash();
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
    for (unsigned i = 0u; i < DEVICE_COUNT; i++)
    {
        TEST_ASSERT_NULL(accessor(i));
    }
    TEST_ASSERT_NULL(Board_FailedDevice());
}

static void test_eight_devices_initialize_in_strict_table_order(void)
{
    for (unsigned i = 0u; i < DEVICE_COUNT; i++)
    {
        expect_device(i, true, true);
    }
    TEST_ASSERT_TRUE(Board_Init());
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
    for (unsigned i = 0u; i < DEVICE_COUNT; i++)
    {
        if (i < failed)
        {
            TEST_ASSERT_NOT_NULL(accessor(i));
        }
        else
        {
            TEST_ASSERT_NULL(accessor(i));
        }
    }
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

static void test_can_rejects_invalid_config_without_backend_calls(void)
{
    TEST_ASSERT_NULL(Board_CANCreate(NULL));
    const Board_CAN_Config_s invalid[] = {
        {.bus = (Board_CANBus_e) -1, .tx_id = 0x200u, .rx_id_first = 0x201u, .rx_id_last = 0x201u},
        {.bus = BOARD_CAN_COUNT, .tx_id = 0x200u, .rx_id_first = 0x201u, .rx_id_last = 0x201u},
        {.bus = BOARD_CAN1, .tx_id = 0x200u, .rx_id_first = 0x204u, .rx_id_last = 0x201u},
        {.bus = BOARD_CAN1, .tx_id = 0x800u, .rx_id_first = 0x201u, .rx_id_last = 0x201u},
        {.bus = BOARD_CAN1, .tx_id = 0x200u, .rx_id_first = 0x800u, .rx_id_last = 0x800u},
        {.bus = BOARD_CAN1, .tx_id = 0x200u, .rx_id_first = 0x201u, .rx_id_last = 0x800u},
    };
    for (unsigned i = 0u; i < sizeof invalid / sizeof invalid[0]; i++)
    {
        TEST_ASSERT_NULL(Board_CANCreate(&invalid[i]));
    }
}

static void test_can_range_forwarding_boundaries_and_failure(void)
{
    const Board_CAN_Config_s range = {
        .bus         = BOARD_CAN2,
        .tx_id       = 0x7FFu,
        .rx_id_first = 0u,
        .rx_id_last  = 0x7FFu,
    };
    IMPL_STM32_CAN_CreateCtxRange_ExpectAndReturn(&hfdcan2, 0x7FFu, 0u, 0x7FFu, &contexts[0]);
    IMPL_STM32_CAN_GetOps_ExpectAndReturn(&can_ops);
    PLAT_CAN_Create_ExpectAndReturn(&can_ops, &contexts[0], &can_instances[0]);
    TEST_ASSERT_EQUAL_PTR(&can_instances[0], Board_CANCreate(&range));
    IMPL_STM32_CAN_CreateCtxRange_ExpectAndReturn(&hfdcan2, 0x7FFu, 0u, 0x7FFu, NULL);
    TEST_ASSERT_NULL(Board_CANCreate(&range));
}

static void test_can1_and_can2_forward_handle_and_ids(void)
{
    IMPL_STM32_CAN_CreateCtx_ExpectAndReturn(&hfdcan1, 0x111u, 0x211u, &contexts[0]);
    IMPL_STM32_CAN_GetOps_ExpectAndReturn(&can_ops);
    PLAT_CAN_Create_ExpectAndReturn(&can_ops, &contexts[0], &can_instances[0]);
    TEST_ASSERT_EQUAL_PTR(&can_instances[0], Board_CANCreate(&(Board_CAN_Config_s) {
                                                 BOARD_CAN1, 0x111u, 0x211u, 0x211u}));

    IMPL_STM32_CAN_CreateCtx_ExpectAndReturn(&hfdcan2, 0x122u, 0x222u, &contexts[1]);
    IMPL_STM32_CAN_GetOps_ExpectAndReturn(&can_ops);
    PLAT_CAN_Create_ExpectAndReturn(&can_ops, &contexts[1], &can_instances[1]);
    TEST_ASSERT_EQUAL_PTR(&can_instances[1], Board_CANCreate(&(Board_CAN_Config_s) {
                                                 BOARD_CAN2, 0x122u, 0x222u, 0x222u}));
}

static void test_can_null_context_short_circuits_before_ops_and_create(void)
{
    IMPL_STM32_CAN_CreateCtx_ExpectAndReturn(&hfdcan1, 0x123u, 0x321u, NULL);
    TEST_ASSERT_NULL(Board_CANCreate(&(Board_CAN_Config_s) {BOARD_CAN1, 0x123u, 0x321u, 0x321u}));
}

static void test_can_create_failure_is_returned(void)
{
    IMPL_STM32_CAN_CreateCtx_ExpectAndReturn(&hfdcan2, 0x124u, 0x421u, &contexts[0]);
    IMPL_STM32_CAN_GetOps_ExpectAndReturn(&can_ops);
    PLAT_CAN_Create_ExpectAndReturn(&can_ops, &contexts[0], NULL);
    TEST_ASSERT_NULL(Board_CANCreate(&(Board_CAN_Config_s) {BOARD_CAN2, 0x124u, 0x421u, 0x421u}));
}

#ifdef BOARD_TEST_EXTENSION
static void test_extra_declaration_creates_accessor_and_initializes(void)
{
    TEST_ASSERT_NULL(Board_ExtraPWM());
    for (unsigned i = 0u; i < DEVICE_COUNT; i++)
    {
        expect_device(i, true, true);
    }
    unsigned extra_context;
    IMPL_STM32_PWM_CreateCtx_ExpectAndReturn(&htim12, TIM_CHANNEL_4, &extra_context);
    IMPL_STM32_PWM_GetOps_ExpectAndReturn(&pwm_ops);
    PLAT_PWM_Init_ExpectAndReturn(NULL, &pwm_ops, &extra_context, true);
    PLAT_PWM_Init_IgnoreArg_inst();
    TEST_ASSERT_TRUE(Board_Init());
    PWM_Instance_s* extra = Board_ExtraPWM();
    TEST_ASSERT_NOT_NULL(extra);
    TEST_ASSERT_NULL(Board_FailedDevice());
    reset_mocks();
    TEST_ASSERT_TRUE(Board_Init());
    TEST_ASSERT_EQUAL_PTR(extra, Board_ExtraPWM());
}

static void test_extra_declaration_reports_failure(void)
{
    for (unsigned i = 0u; i < DEVICE_COUNT; i++)
    {
        expect_device(i, true, true);
    }
    IMPL_STM32_PWM_CreateCtx_ExpectAndReturn(&htim12, TIM_CHANNEL_4, NULL);
    TEST_ASSERT_FALSE(Board_Init());
    TEST_ASSERT_EQUAL_STRING("extra_pwm", Board_FailedDevice());
    TEST_ASSERT_NULL(Board_ExtraPWM());
    TEST_ASSERT_NOT_NULL(Board_ParamFlash());
    reset_mocks();
    TEST_ASSERT_FALSE(Board_Init());
}
#endif

int main(int argc, char** argv)
{
    APP_CASES_BEGIN();
#ifdef BOARD_TEST_EXTENSION
    APP_CASE(extra_declaration_creates_accessor_and_initializes);
    APP_CASE(extra_declaration_reports_failure);
#endif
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
    APP_CASE(can_rejects_invalid_config_without_backend_calls);
    APP_CASE(can_range_forwarding_boundaries_and_failure);
    APP_CASE(can1_and_can2_forward_handle_and_ids);
    APP_CASE(can_null_context_short_circuits_before_ops_and_create);
    APP_CASE(can_create_failure_is_returned);
    APP_CASES_END();
}
