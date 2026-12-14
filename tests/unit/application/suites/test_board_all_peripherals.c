#include "case_runner.h"
#include "unity.h"

/* Compile the board once in this suite to exercise private binders without
 * adding optional devices or test configuration to the firmware. */
#include "board_stm32h7.c"
#include "mock_board_deps.h"

void setUp(void) { mock_board_deps_Init(); }

void tearDown(void)
{
    mock_board_deps_Verify();
    mock_board_deps_Destroy();
}

static void check_adc(bool ctx_ok, bool init_ok)
{
    ADC_Instance_s  instance = {0};
    const ADC_Ops_s ops      = {0};
    unsigned        context  = 0u;
    IMPL_STM32_ADC_CreateCtx_ExpectAndReturn(&hadc1, ADC_CHANNEL_0, ctx_ok ? &context : NULL);
    if (ctx_ok)
    {
        IMPL_STM32_ADC_GetOps_ExpectAndReturn(&ops);
        PLAT_ADC_Init_ExpectAndReturn(&instance, &ops, &context, init_ok);
    }
    TEST_ASSERT_EQUAL(
        ctx_ok && init_ok,
        init_adc(&instance, &(Board_ADC_Config_s) {.handle = &hadc1, .channel = ADC_CHANNEL_0}));
}

static void check_gpio(bool ctx_ok, bool init_ok)
{
    GPIO_Instance_s  instance = {0};
    const GPIO_Ops_s ops      = {0};
    unsigned         context  = 0u;
    IMPL_STM32_GPIO_CreateCtx_ExpectAndReturn(ACCEL_CS_GPIO_Port, ACCEL_CS_Pin,
                                              ctx_ok ? &context : NULL);
    if (ctx_ok)
    {
        IMPL_STM32_GPIO_GetOps_ExpectAndReturn(&ops);
        PLAT_GPIO_Init_ExpectAndReturn(&instance, &ops, &context, init_ok);
    }
    TEST_ASSERT_EQUAL(ctx_ok && init_ok,
                      init_gpio(&instance, &(Board_GPIO_Config_s) {.port = ACCEL_CS_GPIO_Port,
                                                                   .pin  = ACCEL_CS_Pin}));
}

static void check_iic(bool ctx_ok, bool init_ok)
{
    IIC_Instance_s  instance = {0};
    const IIC_Ops_s ops      = {0};
    unsigned        context  = 0u;
    IMPL_STM32_IIC_CreateCtx_ExpectAndReturn(&hi2c1, 0x68u, IIC_XFER_IT, ctx_ok ? &context : NULL);
    if (ctx_ok)
    {
        IMPL_STM32_IIC_GetOps_ExpectAndReturn(&ops);
        PLAT_IIC_Init_ExpectAndReturn(&instance, &ops, &context, init_ok);
    }
    TEST_ASSERT_EQUAL(
        ctx_ok && init_ok,
        init_iic(&instance,
                 &(Board_IIC_Config_s) {.handle = &hi2c1, .dev_addr = 0x68u, .mode = IIC_XFER_IT}));
}

static void check_can_single(bool ctx_ok, bool init_ok)
{
    CAN_Instance_s  instance = {0};
    const CAN_Ops_s ops      = {0};
    unsigned        context  = 0u;
    IMPL_STM32_CAN_CreateCtx_ExpectAndReturn(&hfdcan1, 0x200u, 0x201u, ctx_ok ? &context : NULL);
    if (ctx_ok)
    {
        IMPL_STM32_CAN_GetOps_ExpectAndReturn(&ops);
        PLAT_CAN_Init_ExpectAndReturn(&instance, &ops, &context, init_ok);
    }
    TEST_ASSERT_EQUAL(ctx_ok && init_ok,
                      init_can(&hfdcan1, &instance,
                               &(CAN_NodeConfig_s) {
                                   .tx_id = 0x200u, .rx_id_first = 0x201u, .rx_id_last = 0x201u}));
}

static void check_can_range(bool ctx_ok, bool init_ok)
{
    CAN_Instance_s  instance = {0};
    const CAN_Ops_s ops      = {0};
    unsigned        context  = 0u;
    IMPL_STM32_CAN_CreateCtxRange_ExpectAndReturn(&hfdcan2, 0x300u, 0x301u, 0x304u,
                                                  ctx_ok ? &context : NULL);
    if (ctx_ok)
    {
        IMPL_STM32_CAN_GetOps_ExpectAndReturn(&ops);
        PLAT_CAN_Init_ExpectAndReturn(&instance, &ops, &context, init_ok);
    }
    TEST_ASSERT_EQUAL(ctx_ok && init_ok,
                      init_can(&hfdcan2, &instance,
                               &(CAN_NodeConfig_s) {
                                   .tx_id = 0x300u, .rx_id_first = 0x301u, .rx_id_last = 0x304u}));
}

static void check_extra_pwm(bool ctx_ok, bool init_ok)
{
    PWM_Instance_s  instance = {0};
    const PWM_Ops_s ops      = {0};
    unsigned        context  = 0u;
    IMPL_STM32_PWM_CreateCtx_ExpectAndReturn(&htim12, TIM_CHANNEL_4, ctx_ok ? &context : NULL);
    if (ctx_ok)
    {
        IMPL_STM32_PWM_GetOps_ExpectAndReturn(&ops);
        PLAT_PWM_Init_ExpectAndReturn(&instance, &ops, &context, init_ok);
    }
    TEST_ASSERT_EQUAL(
        ctx_ok && init_ok,
        init_pwm(&instance, &(Board_PWM_Config_s) {.handle = &htim12, .channel = TIM_CHANNEL_4}));
}

static void test_adc(void) { check_adc(true, true); }
static void test_adc_context_failure(void) { check_adc(false, true); }
static void test_adc_platform_failure(void) { check_adc(true, false); }
static void test_gpio(void) { check_gpio(true, true); }
static void test_gpio_context_failure(void) { check_gpio(false, true); }
static void test_gpio_platform_failure(void) { check_gpio(true, false); }
static void test_iic(void) { check_iic(true, true); }
static void test_iic_context_failure(void) { check_iic(false, true); }
static void test_iic_platform_failure(void) { check_iic(true, false); }
static void test_can_single(void) { check_can_single(true, true); }
static void test_can_single_context_failure(void) { check_can_single(false, true); }
static void test_can_single_platform_failure(void) { check_can_single(true, false); }
static void test_can_range(void) { check_can_range(true, true); }
static void test_can_range_context_failure(void) { check_can_range(false, true); }
static void test_can_range_platform_failure(void) { check_can_range(true, false); }
static void test_extra_pwm(void) { check_extra_pwm(true, true); }
static void test_extra_pwm_context_failure(void) { check_extra_pwm(false, true); }
static void test_extra_pwm_platform_failure(void) { check_extra_pwm(true, false); }

int main(int argc, char** argv)
{
    APP_CASES_BEGIN();
    APP_CASE(adc);
    APP_CASE(adc_context_failure);
    APP_CASE(adc_platform_failure);
    APP_CASE(gpio);
    APP_CASE(gpio_context_failure);
    APP_CASE(gpio_platform_failure);
    APP_CASE(iic);
    APP_CASE(iic_context_failure);
    APP_CASE(iic_platform_failure);
    APP_CASE(can_single);
    APP_CASE(can_single_context_failure);
    APP_CASE(can_single_platform_failure);
    APP_CASE(can_range);
    APP_CASE(can_range_context_failure);
    APP_CASE(can_range_platform_failure);
    APP_CASE(extra_pwm);
    APP_CASE(extra_pwm_context_failure);
    APP_CASE(extra_pwm_platform_failure);
    APP_CASES_END();
}
