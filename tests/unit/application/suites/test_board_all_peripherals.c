#include "unity.h"

#include "adc.h"
#include "board.h"
#include "case_runner.h"
#include "fdcan.h"
#include "i2c.h"
#include "main.h"
#include "mock_board_deps.h"

enum
{
    DEVICE_COUNT = 5
};
static unsigned          contexts[DEVICE_COUNT];
static void*             bound_instances[DEVICE_COUNT];
static ADC_Ops_s         adc_ops;
static GPIO_Ops_s        gpio_ops;
static IIC_Ops_s         iic_ops;
static CAN_Ops_s         can_ops;
static const char* const names[DEVICE_COUNT] = {
    "analog", "output", "sensor", "can_single", "can_range",
};

void setUp(void) { mock_board_deps_Init(); }
void tearDown(void)
{
    mock_board_deps_Verify();
    mock_board_deps_Destroy();
}

static void* accessor(unsigned index)
{
    switch (index)
    {
    case 0:
        return Board_Analog();
    case 1:
        return Board_Output();
    case 2:
        return Board_Sensor();
    case 3:
        return Board_CanSingle();
    case 4:
        return Board_CanRange();
    default:
        return NULL;
    }
}

static void expect_device(unsigned index, bool ctx_ok, bool init_ok)
{
    void* ctx = ctx_ok ? &contexts[index] : NULL;
    switch (index)
    {
    case 0:
        IMPL_STM32_ADC_CreateCtx_ExpectAndReturn(&hadc1, ADC_CHANNEL_0, ctx);
        if (ctx_ok)
        {
            IMPL_STM32_ADC_GetOps_ExpectAndReturn(&adc_ops);
            PLAT_ADC_Init_ExpectAndReturn(NULL, &adc_ops, ctx, init_ok);
            PLAT_ADC_Init_IgnoreArg_inst();
        }
        break;
    case 1:
        IMPL_STM32_GPIO_CreateCtx_ExpectAndReturn(ACCEL_CS_GPIO_Port, ACCEL_CS_Pin, ctx);
        if (ctx_ok)
        {
            IMPL_STM32_GPIO_GetOps_ExpectAndReturn(&gpio_ops);
            PLAT_GPIO_Init_ExpectAndReturn(NULL, &gpio_ops, ctx, init_ok);
            PLAT_GPIO_Init_IgnoreArg_inst();
        }
        break;
    case 2:
        IMPL_STM32_IIC_CreateCtx_ExpectAndReturn(&hi2c1, 0x68u, IIC_XFER_IT, ctx);
        if (ctx_ok)
        {
            IMPL_STM32_IIC_GetOps_ExpectAndReturn(&iic_ops);
            PLAT_IIC_Init_ExpectAndReturn(NULL, &iic_ops, ctx, init_ok);
            PLAT_IIC_Init_IgnoreArg_inst();
        }
        break;
    case 3:
    case 4:
        if (index == 3)
        {
            IMPL_STM32_CAN_CreateCtx_ExpectAndReturn(&hfdcan1, 0x200u, 0x201u, ctx);
        }
        else
        {
            IMPL_STM32_CAN_CreateCtxRange_ExpectAndReturn(&hfdcan2, 0x300u, 0x301u, 0x304u, ctx);
        }
        if (ctx_ok)
        {
            IMPL_STM32_CAN_GetOps_ExpectAndReturn(&can_ops);
            PLAT_CAN_Init_ExpectAndReturn(NULL, &can_ops, ctx, init_ok);
            PLAT_CAN_Init_IgnoreArg_inst();
        }
        break;
    default:
        TEST_FAIL_MESSAGE("unknown device");
    }
}

static bool capture_adc(ADC_Instance_s* inst, const ADC_Ops_s* ops, void* ctx, int call)
{
    (void) ops;
    (void) ctx;
    (void) call;
    bound_instances[0] = inst;
    return true;
}
static bool capture_gpio(GPIO_Instance_s* inst, const GPIO_Ops_s* ops, void* ctx, int call)
{
    (void) ops;
    (void) ctx;
    (void) call;
    bound_instances[1] = inst;
    return true;
}
static bool capture_iic(IIC_Instance_s* inst, const IIC_Ops_s* ops, void* ctx, int call)
{
    (void) ops;
    (void) ctx;
    (void) call;
    bound_instances[2] = inst;
    return true;
}
static bool capture_can(CAN_Instance_s* inst, const CAN_Ops_s* ops, void* ctx, int call)
{
    (void) ops;
    (void) call;
    unsigned index         = ctx == &contexts[3] ? 3u : 4u;
    bound_instances[index] = inst;
    return true;
}

static void test_accessors_before_init(void)
{
    for (unsigned i = 0; i < DEVICE_COUNT; ++i)
    {
        TEST_ASSERT_NULL(accessor(i));
    }
    TEST_ASSERT_NULL(Board_FailedDevice());
}

static void test_ordered_binding_and_idempotence(void)
{
    for (unsigned i = 0; i < DEVICE_COUNT; ++i)
    {
        expect_device(i, true, true);
    }
    PLAT_ADC_Init_AddCallback(capture_adc);
    PLAT_GPIO_Init_AddCallback(capture_gpio);
    PLAT_IIC_Init_AddCallback(capture_iic);
    PLAT_CAN_Init_AddCallback(capture_can);
    TEST_ASSERT_TRUE(Board_Init());
    TEST_ASSERT_NULL(Board_FailedDevice());
    mock_board_deps_Verify();
    mock_board_deps_Destroy();
    mock_board_deps_Init();
    TEST_ASSERT_TRUE(Board_Init());
    for (unsigned i = 0; i < DEVICE_COUNT; ++i)
    {
        TEST_ASSERT_NOT_NULL(bound_instances[i]);
        TEST_ASSERT_EQUAL_PTR(bound_instances[i], accessor(i));
        for (unsigned j = 0; j < i; ++j)
        {
            TEST_ASSERT_NOT_EQUAL((uintptr_t) accessor(i), (uintptr_t) accessor(j));
        }
    }
}

static void assert_failure(unsigned failed, bool ctx_failure)
{
    for (unsigned i = 0; i <= failed; ++i)
    {
        expect_device(i, i != failed || !ctx_failure, i != failed);
    }
    TEST_ASSERT_FALSE(Board_Init());
    TEST_ASSERT_EQUAL_STRING(names[failed], Board_FailedDevice());
    mock_board_deps_Verify();
    mock_board_deps_Destroy();
    mock_board_deps_Init();
    TEST_ASSERT_FALSE(Board_Init());
    for (unsigned i = 0; i < DEVICE_COUNT; ++i)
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

int main(int argc, char** argv)
{
    APP_CASES_BEGIN();
    APP_CASE(accessors_before_init);
    APP_CASE(ordered_binding_and_idempotence);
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
    APP_CASES_END();
}
