/**
 * @file rtos_fault.h
 * @author Gao Xing
 * @date 2026/8/11
 * @version 1.0
 */

#ifndef RTOS_FAULT_H
#define RTOS_FAULT_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    RTOS_FAULT_HARD,
    RTOS_FAULT_MEMMANAGE,
    RTOS_FAULT_BUS,
    RTOS_FAULT_USAGE,
    RTOS_FAULT_STACK,
    RTOS_FAULT_MALLOC,
    RTOS_FAULT_ASSERT
} RTOS_FaultKind_e;

typedef struct
{
    uint32_t r0, r1, r2, r3, r12, lr, pc, psr;
} RTOS_FaultFrame_s;

typedef struct
{
    uint32_t          magic, version, checksum;
    uint32_t          kind, msp, psp, exc_return;
    uint32_t          primask, basepri, faultmask, control, ipsr;
    uint32_t          cfsr, hfsr, dfsr, shcsr, icsr, abfsr;
    uint32_t          bfar, mmfar;
    uint32_t          detail, value;
    uint32_t          frame_valid;
    RTOS_FaultFrame_s frame;
} RTOS_FaultRecord_s;

/** @brief Enable configurable faults and integer division-by-zero trapping.
 * Idempotent; does not erase the previous crash record. Called through PLAT_Task_FaultInit.
 */
void RTOS_FaultInit(void);

/** @brief Copy a checksum-validated record, or return false without modifying out.
 * Call at boot or while stopped; not concurrently with a fatal exception. DTCM retention
 * across reset depends on the reset source. Power loss and debugger downloads can erase it.
 */
bool RTOS_FaultRead(RTOS_FaultRecord_s* out);

/** @brief Invalidate the saved record after retrieval. Startup never clears it implicitly. */
void RTOS_FaultClear(void);

/** @brief Fatal hook entry; masks IRQs, changes to an emergency stack and never returns.
 * Privileged contexts only, including FreeRTOS hooks. detail is an opaque address, never
 * dereferenced (a damaged TCB/name must not cause another fault); value is a line/size/id.
 */
__attribute__((noreturn)) void RTOS_FaultPanic(RTOS_FaultKind_e kind, uintptr_t detail,
                                               uint32_t value);

#endif /* RTOS_FAULT_H */
