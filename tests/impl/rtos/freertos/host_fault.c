/**
 * @file host_fault.c
 * @author Gao Xing
 * @date 2026/11/20
 * @version 1.0
 */

#include "board_fault.h"
#include "rtos_fault_internal.h"
#include "rtos_test_support.h"

static bool record_present_at_stop;

void Board_FaultStop(void)
{
    RTOS_FaultRecord_s record;
    record_present_at_stop = RTOS_FaultRead(&record) && record.frame_valid == 0u;
}

bool RTOS_Test_RecordPresentAtStop(void) { return record_present_at_stop; }

/* The actual assembly entry is validated separately against the ARM ELF. */
void RTOS_FaultPanic(RTOS_FaultKind_e kind, uintptr_t detail, uint32_t value)
{
    const RTOS_FaultEntry_s entry = {.msp    = __get_MSP(),
                                     .psp    = __get_PSP(),
                                     .kind   = kind,
                                     .detail = (uint32_t) detail,
                                     .value  = value};
    rtos_fault_dispatch(&entry);
}
