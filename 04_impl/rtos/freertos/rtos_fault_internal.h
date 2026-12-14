/**
 * @file rtos_fault_internal.h
 * @author Gao Xing
 * @date 2026/11/20
 * @version 1.0
 */

#ifndef RTOS_FAULT_INTERNAL_H
#define RTOS_FAULT_INTERNAL_H

#define RTOS_FAULT_STACK_BYTES 2048
#define RTOS_FAULT_ENTRY_BYTES 48

#ifndef __ASSEMBLER__
#include "rtos_fault.h"

/* Fixed 32-bit ABI shared with rtos_fault_entry.S. */
typedef struct
{
    uint32_t msp, psp, exc_return, kind;
    uint32_t primask, basepri, faultmask, control;
    uint32_t ipsr, detail, value, reserved;
} RTOS_FaultEntry_s;

/** @brief Consume the entry snapshot on the emergency stack; never return. */
__attribute__((noreturn)) void rtos_fault_dispatch(const RTOS_FaultEntry_s* entry);
#endif

#endif /* RTOS_FAULT_INTERNAL_H */
