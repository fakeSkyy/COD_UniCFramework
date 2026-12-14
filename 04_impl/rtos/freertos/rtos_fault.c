/**
 * @file rtos_fault.c
 * @author Gao Xing
 * @date 2026/8/7
 * @version 1.0
 */

#include "rtos_fault_internal.h"

#include <stddef.h>

#include "SEGGER_RTT.h"
#include "board_fault.h"
#include "stm32h7xx.h"

#define FAULT_MAGIC 0x4641554Cu
#define FAULT_VERSION 1u
#define FAULT_CHANNEL 1u

/* DTCM is uncached. Keep the record outside startup's zeroed BSS, but reset the
 * entry guard on every boot. No allocation, RTOS state or peripheral is needed. */
volatile RTOS_FaultRecord_s rtos_fault_record __attribute__((section(".fault_record"), used));
volatile uint32_t           rtos_fault_active;
uint8_t     rtos_fault_stack[RTOS_FAULT_STACK_BYTES] __attribute__((aligned(8), used));
static char fault_output[1024];

_Static_assert(sizeof(RTOS_FaultEntry_s) == RTOS_FAULT_ENTRY_BYTES, "assembly entry size");
_Static_assert(offsetof(RTOS_FaultEntry_s, primask) == 16, "assembly mask offset");
_Static_assert(offsetof(RTOS_FaultEntry_s, ipsr) == 32, "assembly IPSR offset");
_Static_assert(offsetof(RTOS_FaultEntry_s, value) == 40, "assembly argument offset");
_Static_assert(RTOS_FAULT_HARD == 0 && RTOS_FAULT_MEMMANAGE == 1 && RTOS_FAULT_BUS == 2 &&
                   RTOS_FAULT_USAGE == 3,
               "assembly fault kinds");

/** @brief Detect partial writes and stale/corrupted retained data, not malicious changes. */
static uint32_t record_checksum(const volatile RTOS_FaultRecord_s* record)
{
    const volatile unsigned char* bytes = (const volatile unsigned char*) record;
    uint32_t                      sum   = 2166136261u;
    for (size_t i = offsetof(RTOS_FaultRecord_s, kind); i < sizeof(*record); ++i)
    {
        sum = (sum ^ bytes[i]) * 16777619u;
    }
    return sum;
}

/** @brief Publish only after the record payload has reached DTCM. */
static void commit_record(void)
{
    rtos_fault_record.checksum = record_checksum(&rtos_fault_record);
    __DSB();
    rtos_fault_record.magic = FAULT_MAGIC;
    __DSB();
}

bool RTOS_FaultRead(RTOS_FaultRecord_s* out)
{
    if (out == NULL || rtos_fault_record.magic != FAULT_MAGIC ||
        rtos_fault_record.version != FAULT_VERSION ||
        rtos_fault_record.checksum != record_checksum(&rtos_fault_record))
    {
        return false;
    }
    *out = rtos_fault_record;
    return true;
}

void RTOS_FaultClear(void)
{
    rtos_fault_record.magic = 0u;
    __DSB();
}

/** @brief Accept only the six Armv7-M EXC_RETURN encodings used by this port. */
static bool exception_return_valid(uint32_t value)
{
    return value == 0xFFFFFFF1u || value == 0xFFFFFFF9u || value == 0xFFFFFFFDu ||
           value == 0xFFFFFFE1u || value == 0xFFFFFFE9u || value == 0xFFFFFFEDu;
}

/** @brief This firmware puts both task stacks and MSP in always-on DTCM.
 * Reject other banks, even if a peripheral or RAM bank happens to be mapped there.
 * This range check cannot prove the contents are uncorrupted or survive a DTCM ECC error.
 */
static bool frame_address_valid(uint32_t sp, uint32_t bytes)
{
    return (sp & 7u) == 0u && sp >= 0x20000000u && sp <= 0x20020000u - bytes;
}

/** @brief Keep the minimum record intact if reading the old stack itself faults. */
static void capture_frame(const RTOS_FaultEntry_s* entry)
{
    const uint32_t stack_errors = SCB_CFSR_MSTKERR_Msk | SCB_CFSR_MUNSTKERR_Msk |
                                  SCB_CFSR_STKERR_Msk | SCB_CFSR_UNSTKERR_Msk |
                                  SCB_CFSR_MLSPERR_Msk | SCB_CFSR_LSPERR_Msk;
    if (!exception_return_valid(entry->exc_return) || (rtos_fault_record.cfsr & stack_errors) != 0u)
    {
        return;
    }
    const uint32_t sp       = (entry->exc_return & 4u) != 0u ? entry->psp : entry->msp;
    const uint32_t fp_bytes = (entry->exc_return & 16u) != 0u ? 0u : 18u * 4u;
    const uint32_t bytes    = fp_bytes + sizeof(RTOS_FaultFrame_s);
    if (!frame_address_valid(sp, bytes))
    {
        return;
    }

    /* Volatile scalar loads avoid FP instructions and speculative library copies.
     * FP storage can be lazy/unwritten; only the core frame is read. */
    /* Arm DUI0646 Figure 2.2: core frame is always at SP; FP storage follows it. */
    const volatile uint32_t* words = (const volatile uint32_t*) (uintptr_t) sp;
    RTOS_FaultFrame_s        frame;
    frame.r0  = words[0];
    frame.r1  = words[1];
    frame.r2  = words[2];
    frame.r3  = words[3];
    frame.r12 = words[4];
    frame.lr  = words[5];
    frame.pc  = words[6];
    frame.psr = words[7];
    /* INVSTATE can itself explain a clear Thumb bit; retain that diagnostic. */
    if (!frame_address_valid(sp, bytes + ((frame.psr & (1u << 9)) != 0u ? 4u : 0u)))
    {
        return;
    }

    rtos_fault_record.magic       = 0u;
    rtos_fault_record.frame       = frame;
    rtos_fault_record.frame_valid = 1u;
    commit_record();
}

/** @brief Best-effort output on a dedicated, explicitly nonblocking RTT channel.
 * The retained record is authoritative; this channel may be full or disconnected.
 */
static void report(void)
{
    if (SEGGER_RTT_ConfigUpBuffer(FAULT_CHANNEL, "Fault", fault_output, sizeof fault_output,
                                  SEGGER_RTT_MODE_NO_BLOCK_SKIP) < 0)
    {
        return;
    }
    static const char* const           names[] = {"HardFault",    "MemManage",      "BusFault",
                                                  "UsageFault",   "STACK OVERFLOW", "heap exhausted",
                                                  "assert failed"};
    const volatile RTOS_FaultRecord_s* r       = &rtos_fault_record;
    const char* name = r->kind < sizeof names / sizeof names[0] ? names[r->kind] : "unknown fault";
    SEGGER_RTT_printf(FAULT_CHANNEL, "\r\n*** %s ***\r\n", name);
    SEGGER_RTT_printf(FAULT_CHANNEL, "CFSR %08X HFSR %08X ABFSR %08X\r\n", r->cfsr, r->hfsr,
                      r->abfsr);
    SEGGER_RTT_printf(FAULT_CHANNEL, "MSP %08X PSP %08X EXC_RETURN %08X\r\n", r->msp, r->psp,
                      r->exc_return);
    SEGGER_RTT_printf(FAULT_CHANNEL, "PRIMASK %X BASEPRI %X FAULTMASK %X CONTROL %X IPSR %u\r\n",
                      r->primask, r->basepri, r->faultmask, r->control, r->ipsr);
    if (r->frame_valid != 0u)
    {
        SEGGER_RTT_printf(FAULT_CHANNEL, "pc %08X lr %08X psr %08X r12 %08X\r\n", r->frame.pc,
                          r->frame.lr, r->frame.psr, r->frame.r12);
        SEGGER_RTT_printf(FAULT_CHANNEL, "r0 %08X r1 %08X r2 %08X r3 %08X\r\n", r->frame.r0,
                          r->frame.r1, r->frame.r2, r->frame.r3);
    }
    else
    {
        SEGGER_RTT_printf(FAULT_CHANNEL, "core frame unavailable or untrusted\r\n");
    }
    if ((r->cfsr & SCB_CFSR_BFARVALID_Msk) != 0u)
    {
        SEGGER_RTT_printf(FAULT_CHANNEL, "BFAR %08X\r\n", r->bfar);
    }
    if ((r->cfsr & SCB_CFSR_MMARVALID_Msk) != 0u)
    {
        SEGGER_RTT_printf(FAULT_CHANNEL, "MMFAR %08X\r\n", r->mmfar);
    }
    SEGGER_RTT_printf(FAULT_CHANNEL, "detail address %08X value %u\r\n", r->detail, r->value);
    if ((r->hfsr & SCB_HFSR_FORCED_Msk) != 0u)
    {
        SEGGER_RTT_printf(FAULT_CHANNEL, "FORCED: escalated configurable fault\r\n");
    }
    if ((r->hfsr & SCB_HFSR_VECTTBL_Msk) != 0u)
    {
        SEGGER_RTT_printf(FAULT_CHANNEL, "VECTTBL: vector fetch failed\r\n");
    }
    static const struct
    {
        uint32_t    mask;
        const char* text;
    } reasons[] = {
        {SCB_CFSR_IACCVIOL_Msk, "IACCVIOL: instruction access denied"},
        {SCB_CFSR_DACCVIOL_Msk, "DACCVIOL: data access denied; MMFAR requires MMARVALID"},
        {SCB_CFSR_MUNSTKERR_Msk, "MUNSTKERR: memory fault during unstacking"},
        {SCB_CFSR_MSTKERR_Msk, "MSTKERR: memory fault during stacking"},
        {SCB_CFSR_MLSPERR_Msk, "MLSPERR: memory fault during lazy FP save"},
        {SCB_CFSR_IBUSERR_Msk, "IBUSERR: instruction fetch failed"},
        {SCB_CFSR_PRECISERR_Msk, "PRECISERR: precise bus fault; BFAR requires BFARVALID"},
        {SCB_CFSR_IMPRECISERR_Msk, "IMPRECISERR: async bus fault; PC may not identify its cause"},
        {SCB_CFSR_UNSTKERR_Msk, "UNSTKERR: bus fault during unstacking"},
        {SCB_CFSR_STKERR_Msk, "STKERR: bus fault during stacking"},
        {SCB_CFSR_LSPERR_Msk, "LSPERR: bus fault during lazy FP save"},
        {SCB_CFSR_UNDEFINSTR_Msk, "UNDEFINSTR: undefined instruction"},
        {SCB_CFSR_INVSTATE_Msk, "INVSTATE: invalid execution state"},
        {SCB_CFSR_INVPC_Msk, "INVPC: exception return integrity check failed"},
        {SCB_CFSR_NOCP_Msk, "NOCP: coprocessor unavailable or disabled"},
        {SCB_CFSR_UNALIGNED_Msk, "UNALIGNED: unsupported unaligned access"},
        {SCB_CFSR_DIVBYZERO_Msk, "DIVBYZERO: integer division by zero"},
    };
    for (size_t i = 0; i < sizeof reasons / sizeof reasons[0]; ++i)
    {
        if ((r->cfsr & reasons[i].mask) != 0u)
        {
            SEGGER_RTT_printf(FAULT_CHANNEL, "%s\r\n", reasons[i].text);
        }
    }
}

void rtos_fault_dispatch(const RTOS_FaultEntry_s* entry)
{
    __disable_irq();
    rtos_fault_record.magic      = 0u;
    rtos_fault_record.version    = FAULT_VERSION;
    rtos_fault_record.kind       = entry->kind;
    rtos_fault_record.msp        = entry->msp;
    rtos_fault_record.psp        = entry->psp;
    rtos_fault_record.exc_return = entry->exc_return;
    rtos_fault_record.primask    = entry->primask;
    rtos_fault_record.basepri    = entry->basepri;
    rtos_fault_record.faultmask  = entry->faultmask;
    rtos_fault_record.control    = entry->control;
    rtos_fault_record.ipsr       = entry->ipsr;
    /* Address first, validity second, per PM0253. Keep raw addresses for debugger
     * inspection but never label them as valid without the corresponding bit. */
    rtos_fault_record.bfar        = SCB->BFAR;
    rtos_fault_record.mmfar       = SCB->MMFAR;
    rtos_fault_record.cfsr        = SCB->CFSR;
    rtos_fault_record.hfsr        = SCB->HFSR;
    rtos_fault_record.dfsr        = SCB->DFSR;
    rtos_fault_record.shcsr       = SCB->SHCSR;
    rtos_fault_record.icsr        = SCB->ICSR;
    rtos_fault_record.abfsr       = SCB->ABFSR;
    rtos_fault_record.detail      = entry->detail;
    rtos_fault_record.value       = entry->value;
    rtos_fault_record.frame_valid = 0u;
    rtos_fault_record.frame       = (RTOS_FaultFrame_s) {0};
    commit_record();
    Board_FaultStop();
    capture_frame(entry);
    report();
    for (;;)
    {
        __WFI();
    }
}

void RTOS_FaultInit(void)
{
    SCB->SHCSR |= SCB_SHCSR_MEMFAULTENA_Msk | SCB_SHCSR_BUSFAULTENA_Msk | SCB_SHCSR_USGFAULTENA_Msk;
    SCB->CCR |= SCB_CCR_DIV_0_TRP_Msk;
    __DSB();
    __ISB();
}
