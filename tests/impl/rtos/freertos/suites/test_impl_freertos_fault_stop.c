/**
 * @file test_impl_freertos_fault_stop.c
 * @author Gao Xing
 * @date 2026/11/20
 * @version 1.0
 */

#include "board_fault.h"
#include "rtos_test_support.h"

static RCC_TypeDef  rcc;
static GPIO_TypeDef gpiob;
RCC_TypeDef*        RCC   = &rcc;
GPIO_TypeDef*       GPIOB = &gpiob;

void setUp(void) { RTOS_Test_MockInit(); }
void tearDown(void) { RTOS_Test_MockVerify(); }

void test_fatal_stop_disables_local_outputs_without_waiting(void)
{
    rcc = (RCC_TypeDef) {
        .AHB1RSTR = 0x100u, .APB1LRSTR = 0x100u, .APB1HRSTR = 0x200u, .AHB4ENR = 0x10u};
    gpiob = (GPIO_TypeDef) {.MODER = 0xAAAAAAAAu, .OTYPER = 0xFFFFu};
    Board_FaultStop();
    TEST_ASSERT_EQUAL_HEX32(0x103u, rcc.AHB1RSTR);
    TEST_ASSERT_EQUAL_HEX32(0x142u, rcc.APB1LRSTR);
    TEST_ASSERT_EQUAL_HEX32(0x300u, rcc.APB1HRSTR);
    TEST_ASSERT_EQUAL_HEX32(0x12u, rcc.AHB4ENR);
    TEST_ASSERT_EQUAL_HEX32(0x80020000u, gpiob.BSRR);
    TEST_ASSERT_EQUAL_HEX32(0x7FFDu, gpiob.OTYPER);
    TEST_ASSERT_EQUAL_HEX32(0x6AAAAAA6u, gpiob.MODER);
    TEST_ASSERT_EQUAL_UINT(1u, RTOS_Test_GetDSBCount());
    Board_FaultStop();
    TEST_ASSERT_EQUAL_HEX32(0x6AAAAAA6u, gpiob.MODER);
    TEST_ASSERT_EQUAL_UINT(2u, RTOS_Test_GetDSBCount());
}

void test_fatal_stop_before_board_init(void)
{
    rcc   = (RCC_TypeDef) {0};
    gpiob = (GPIO_TypeDef) {.MODER = 0xFFFFFFFFu};
    Board_FaultStop();
    TEST_ASSERT_EQUAL_HEX32(0x03u, rcc.AHB1RSTR);
    TEST_ASSERT_EQUAL_HEX32(0x42u, rcc.APB1LRSTR);
    TEST_ASSERT_EQUAL_HEX32(0x100u, rcc.APB1HRSTR);
    TEST_ASSERT_EQUAL_HEX32(0x02u, rcc.AHB4ENR);
    TEST_ASSERT_EQUAL_HEX32(0x80020000u, gpiob.BSRR);
    TEST_ASSERT_EQUAL_HEX32(0u, gpiob.OTYPER);
    TEST_ASSERT_EQUAL_HEX32(0x7FFFFFF7u, gpiob.MODER);
    TEST_ASSERT_EQUAL_UINT(1u, RTOS_Test_GetDSBCount());
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_fatal_stop_disables_local_outputs_without_waiting);
    RUN_TEST(test_fatal_stop_before_board_init);
    return UNITY_END();
}
