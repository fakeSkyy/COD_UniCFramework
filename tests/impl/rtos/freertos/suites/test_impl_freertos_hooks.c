/**
 * @file test_impl_freertos_hooks.c
 * @author Gao Xing
 * @date 2026/8/24
 * @version 1.0
 */

#include "rtos_fault.h"
#include "rtos_test_support.h"

#include <string.h>

void vApplicationGetIdleTaskMemory(StaticTask_t** tcb_buffer, StackType_t** stack_buffer,
                                   uint32_t* stack_size);
void vApplicationStackOverflowHook(TaskHandle_t task, char* name);
void vApplicationMallocFailedHook(void);
void RTOS_AssertFailed(const char* file, unsigned long line);
void SysTick_Handler(void);

void setUp(void)
{
    RTOS_Test_MockInit();
    RTOS_FaultClear();
}

void tearDown(void) { RTOS_Test_MockVerify(); }

void test_idle_hook_returns_stable_static_storage_and_word_count(void)
{
    StaticTask_t* first_tcb;
    StackType_t*  first_stack;
    uint32_t      first_size;
    StaticTask_t* second_tcb;
    StackType_t*  second_stack;
    uint32_t      second_size;

    vApplicationGetIdleTaskMemory(&first_tcb, &first_stack, &first_size);
    vApplicationGetIdleTaskMemory(&second_tcb, &second_stack, &second_size);

    TEST_ASSERT_NOT_NULL(first_tcb);
    TEST_ASSERT_NOT_NULL(first_stack);
    TEST_ASSERT_EQUAL_PTR(first_tcb, second_tcb);
    TEST_ASSERT_EQUAL_PTR(first_stack, second_stack);
    TEST_ASSERT_EQUAL_UINT32(configMINIMAL_STACK_SIZE, first_size);
    TEST_ASSERT_EQUAL_UINT32(first_size, second_size);
}

void test_stack_overflow_hook_logs_name_then_disables_interrupts(void)
{
    RTOS_Test_ArmFatalJump();

    if (setjmp(rtos_test_fatal_jump) == 0)
    {
        vApplicationStackOverflowHook((TaskHandle_t) 0x1234, (char*) 0xDEADBEEF);
        TEST_FAIL_MESSAGE("stack overflow hook returned");
    }

    TEST_ASSERT_EQUAL_UINT(1u, RTOS_Test_GetDisableCount());
    TEST_ASSERT_NOT_NULL(strstr(RTOS_Test_GetOutput(), "STACK OVERFLOW"));
    RTOS_FaultRecord_s record;
    TEST_ASSERT_TRUE(RTOS_FaultRead(&record));
    TEST_ASSERT_EQUAL_UINT32(RTOS_FAULT_STACK, record.kind);
    TEST_ASSERT_EQUAL_UINT32(0x1234u, record.detail);
}

void test_malloc_failed_hook_logs_heap_size_then_disables_interrupts(void)
{
    RTOS_Test_ArmFatalJump();

    if (setjmp(rtos_test_fatal_jump) == 0)
    {
        vApplicationMallocFailedHook();
        TEST_FAIL_MESSAGE("malloc failed hook returned");
    }

    TEST_ASSERT_EQUAL_UINT(1u, RTOS_Test_GetDisableCount());
    TEST_ASSERT_NOT_NULL(strstr(RTOS_Test_GetOutput(), "heap exhausted"));
    TEST_ASSERT_NOT_NULL(strstr(RTOS_Test_GetOutput(), "24576"));
}

void test_assert_hook_logs_location_then_disables_interrupts(void)
{
    RTOS_Test_ArmFatalJump();
    RTOS_Test_SetRTTDrop(true);

    if (setjmp(rtos_test_fatal_jump) == 0)
    {
        RTOS_AssertFailed((const char*) 0x08001234u, 73u);
        TEST_FAIL_MESSAGE("assert hook returned");
    }

    TEST_ASSERT_EQUAL_UINT(1u, RTOS_Test_GetDisableCount());
    RTOS_FaultRecord_s record;
    TEST_ASSERT_TRUE(RTOS_FaultRead(&record));
    TEST_ASSERT_EQUAL_UINT32(RTOS_FAULT_ASSERT, record.kind);
    TEST_ASSERT_EQUAL_UINT32(0x08001234u, record.detail);
    TEST_ASSERT_EQUAL_UINT32(73u, record.value);
}

void test_systick_is_ignored_before_start_and_forwarded_after_start(void)
{
    xTaskGetSchedulerState_ExpectAndReturn(taskSCHEDULER_NOT_STARTED);
    SysTick_Handler();

    xTaskGetSchedulerState_ExpectAndReturn(taskSCHEDULER_RUNNING);
    xPortSysTickHandler_Expect();
    SysTick_Handler();

    xTaskGetSchedulerState_ExpectAndReturn(taskSCHEDULER_SUSPENDED);
    xPortSysTickHandler_Expect();
    SysTick_Handler();
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_idle_hook_returns_stable_static_storage_and_word_count);
    RUN_TEST(test_stack_overflow_hook_logs_name_then_disables_interrupts);
    RUN_TEST(test_malloc_failed_hook_logs_heap_size_then_disables_interrupts);
    RUN_TEST(test_assert_hook_logs_location_then_disables_interrupts);
    RUN_TEST(test_systick_is_ignored_before_start_and_forwarded_after_start);
    return UNITY_END();
}
