/**
 * @file test_impl_freertos_fault.c
 * @author Gao Xing
 * @date 2026/8/24
 * @version 1.0
 */

#include "rtos_fault_internal.h"
#include "rtos_test_support.h"

#include <string.h>
#include <sys/mman.h>

extern volatile RTOS_FaultRecord_s rtos_fault_record;
static uint8_t*                    stack;

void setUp(void)
{
    RTOS_Test_MockInit();
    RTOS_FaultClear();
    stack = mmap((void*) 0x20000000u, 0x20000u, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    TEST_ASSERT_EQUAL_PTR((void*) 0x20000000u, stack);
}

void tearDown(void)
{
    TEST_ASSERT_EQUAL_INT(0, munmap(stack, 0x20000u));
    RTOS_Test_MockVerify();
}

static RTOS_FaultRecord_s dispatch(RTOS_FaultEntry_s entry)
{
    RTOS_Test_ArmFatalJump();
    if (setjmp(rtos_test_fatal_jump) == 0)
    {
        rtos_fault_dispatch(&entry);
    }
    RTOS_FaultRecord_s record;
    TEST_ASSERT_TRUE(RTOS_FaultRead(&record));
    TEST_ASSERT_TRUE(RTOS_Test_RecordPresentAtStop());
    TEST_ASSERT_EQUAL_UINT(1u, RTOS_Test_GetDisableCount());
    return record;
}

static void put_frame(unsigned offset)
{
    const RTOS_FaultFrame_s frame = {1u, 2u, 3u, 4u, 12u, 0x08001235u, 0x08005678u, 0x21000000u};
    memcpy(stack + offset, &frame, sizeof frame);
}

void test_init_preserves_crash_and_enables_traps(void)
{
    RTOS_FaultRecord_s record;
    TEST_ASSERT_FALSE(RTOS_FaultRead(&record));
    dispatch((RTOS_FaultEntry_s) {.kind = RTOS_FAULT_MALLOC});
    RTOS_FaultInit();
    TEST_ASSERT_TRUE(RTOS_FaultRead(&record));
    TEST_ASSERT_BITS_HIGH(0x70000u, SCB->SHCSR);
    TEST_ASSERT_BITS_HIGH(0x10u, SCB->CCR);
    TEST_ASSERT_EQUAL_UINT(1u, RTOS_Test_GetISBCount());
}

void test_msp_uses_entry_snapshot_not_current_stack_pointer(void)
{
    put_frame(0x100u);
    RTOS_Test_SetStackPointers(0x20000100u - 24u, 0u);
    const RTOS_FaultRecord_s r = dispatch((RTOS_FaultEntry_s) {.msp        = 0x20000100u,
                                                               .exc_return = 0xFFFFFFF1u,
                                                               .primask    = 1u,
                                                               .basepri    = 0x50u,
                                                               .faultmask  = 0u,
                                                               .ipsr       = 3u});
    TEST_ASSERT_EQUAL_UINT32(0x08005678u, r.frame.pc);
    TEST_ASSERT_EQUAL_UINT32(0x08001235u, r.frame.lr);
    TEST_ASSERT_EQUAL_UINT32(12u, r.frame.r12);
    TEST_ASSERT_EQUAL_UINT32(0x20000100u, r.msp);
    TEST_ASSERT_EQUAL_UINT32(0x50u, r.basepri);
    TEST_ASSERT_EQUAL_UINT32(1u, r.primask);
    TEST_ASSERT_EQUAL_UINT32(3u, r.ipsr);
    TEST_ASSERT_EQUAL_UINT32(1u, r.frame_valid);
}

void test_psp_basic_frame_selected(void)
{
    put_frame(0x200u);
    const RTOS_FaultRecord_s r = dispatch(
        (RTOS_FaultEntry_s) {.msp = 0xDEADBEEFu, .psp = 0x20000200u, .exc_return = 0xFFFFFFFDu});
    TEST_ASSERT_EQUAL_UINT32(1u, r.frame_valid);
    TEST_ASSERT_EQUAL_UINT32(0x08005678u, r.frame.pc);
}

void test_fp_extended_frame_keeps_core_at_sp_and_ignores_fp_context(void)
{
    /* Arm DUI0646 Figure 2.2: R0 at +0, PC at +0x18, S0 at +0x20.
     * Lazy FP storage may contain stale values and must not be read as core state. */
    put_frame(0x200u);
    memset(stack + 0x220u, 0xA5, 72u);
    const RTOS_FaultRecord_s r =
        dispatch((RTOS_FaultEntry_s) {.psp = 0x20000200u, .exc_return = 0xFFFFFFEDu});
    TEST_ASSERT_EQUAL_UINT32(1u, r.frame_valid);
    TEST_ASSERT_EQUAL_UINT32(0x08005678u, r.frame.pc);
}

void test_untrusted_stacks_are_never_read(void)
{
    const uint32_t bad_sp[] = {0u, 0xDEADBEEFu, 0x2001FFF0u, 0x20000001u, 0x24000000u};
    for (unsigned i = 0; i < sizeof bad_sp / sizeof bad_sp[0]; ++i)
    {
        RTOS_Test_ResetHost();
        const RTOS_FaultRecord_s r =
            dispatch((RTOS_FaultEntry_s) {.psp = bad_sp[i], .exc_return = 0xFFFFFFFDu});
        TEST_ASSERT_EQUAL_UINT32(0u, r.frame_valid);
    }
    const uint32_t errors[] = {SCB_CFSR_MSTKERR_Msk,  SCB_CFSR_STKERR_Msk,  SCB_CFSR_MUNSTKERR_Msk,
                               SCB_CFSR_UNSTKERR_Msk, SCB_CFSR_MLSPERR_Msk, SCB_CFSR_LSPERR_Msk};
    TEST_ASSERT_EQUAL_INT(0, mprotect(stack, 0x20000u, PROT_NONE));
    for (unsigned i = 0; i < sizeof errors / sizeof errors[0]; ++i)
    {
        RTOS_Test_ResetHost();
        SCB->CFSR = errors[i];
        const RTOS_FaultRecord_s r =
            dispatch((RTOS_FaultEntry_s) {.psp = 0x20000000u, .exc_return = 0xFFFFFFFDu});
        TEST_ASSERT_EQUAL_UINT32(0u, r.frame_valid);
    }
}

void test_extended_frame_bounds_and_invalid_exception_return(void)
{
    RTOS_FaultRecord_s r =
        dispatch((RTOS_FaultEntry_s) {.psp = 0x2001FFC0u, .exc_return = 0xFFFFFFEDu});
    TEST_ASSERT_EQUAL_UINT32(0u, r.frame_valid);
    RTOS_Test_ResetHost();
    TEST_ASSERT_EQUAL_INT(0, mprotect(stack, 0x20000u, PROT_NONE));
    r = dispatch((RTOS_FaultEntry_s) {.psp = 0x20000000u, .exc_return = 4u});
    TEST_ASSERT_EQUAL_UINT32(0u, r.frame_valid);
}

void test_address_validity_controls_output(void)
{
    SCB->CFSR  = SCB_CFSR_PRECISERR_Msk | SCB_CFSR_DACCVIOL_Msk;
    SCB->BFAR  = 0xDEADBEEFu;
    SCB->MMFAR = 0x20001234u;
    dispatch((RTOS_FaultEntry_s) {0});
    TEST_ASSERT_NULL(strstr(RTOS_Test_GetOutput(), "DEADBEEF"));
    TEST_ASSERT_NULL(strstr(RTOS_Test_GetOutput(), "20001234"));
    RTOS_Test_ResetHost();
    SCB->CFSR  = SCB_CFSR_BFARVALID_Msk | SCB_CFSR_MMARVALID_Msk;
    SCB->BFAR  = 0xDEADBEEFu;
    SCB->MMFAR = 0x20001234u;
    dispatch((RTOS_FaultEntry_s) {0});
    TEST_ASSERT_NOT_NULL(strstr(RTOS_Test_GetOutput(), "BFAR DEADBEEF"));
    TEST_ASSERT_NOT_NULL(strstr(RTOS_Test_GetOutput(), "MMFAR 20001234"));
}

void test_invalid_thumb_state_still_preserves_stacked_pc(void)
{
    put_frame(0u);
    ((RTOS_FaultFrame_s*) stack)->psr = 0u;
    SCB->CFSR                         = SCB_CFSR_INVSTATE_Msk;
    const RTOS_FaultRecord_s r =
        dispatch((RTOS_FaultEntry_s) {.psp = 0x20000000u, .exc_return = 0xFFFFFFFDu});
    TEST_ASSERT_EQUAL_UINT32(1u, r.frame_valid);
    TEST_ASSERT_EQUAL_UINT32(0x08005678u, r.frame.pc);
    TEST_ASSERT_EQUAL_UINT32(0u, r.frame.psr);
}

void test_dropped_rtt_keeps_record_and_corruption_is_detected(void)
{
    put_frame(0u);
    RTOS_Test_SetRTTDrop(true);
    SCB->ABFSR = 0x108u;
    const RTOS_FaultRecord_s r =
        dispatch((RTOS_FaultEntry_s) {.psp = 0x20000000u, .exc_return = 0xFFFFFFFDu});
    TEST_ASSERT_EQUAL_STRING("", RTOS_Test_GetOutput());
    TEST_ASSERT_EQUAL_UINT32(0x08005678u, r.frame.pc);
    TEST_ASSERT_EQUAL_UINT32(0x108u, r.abfsr);
    RTOS_FaultRecord_s copy;
    TEST_ASSERT_FALSE(RTOS_FaultRead(NULL));
    rtos_fault_record.frame.pc ^= 1u;
    TEST_ASSERT_FALSE(RTOS_FaultRead(&copy));
    rtos_fault_record.frame.pc ^= 1u;
    TEST_ASSERT_TRUE(RTOS_FaultRead(&copy));
    RTOS_FaultClear();
    TEST_ASSERT_FALSE(RTOS_FaultRead(&copy));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_init_preserves_crash_and_enables_traps);
    RUN_TEST(test_msp_uses_entry_snapshot_not_current_stack_pointer);
    RUN_TEST(test_psp_basic_frame_selected);
    RUN_TEST(test_fp_extended_frame_keeps_core_at_sp_and_ignores_fp_context);
    RUN_TEST(test_untrusted_stacks_are_never_read);
    RUN_TEST(test_extended_frame_bounds_and_invalid_exception_return);
    RUN_TEST(test_address_validity_controls_output);
    RUN_TEST(test_invalid_thumb_state_still_preserves_stacked_pc);
    RUN_TEST(test_dropped_rtt_keeps_record_and_corruption_is_detected);
    return UNITY_END();
}
