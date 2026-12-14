/**
 * @file rtos_fault_entry.S
 * @author Gao Xing
 * @date 2026/11/20
 * @version 1.0
 */

#include "rtos_fault_internal.h"         /* 预处理时引入汇编和 C 共用的栈大小、记录大小。 */
.syntax unified                          /* 使用统一的 Arm/Thumb 汇编语法。 */
.thumb                                   /* 为 Cortex-M 生成 Thumb 指令。 */
.section .text.rtos_fault_entry,"ax",%progbits /* 把入口放进代码段；a 表示占用内存，x 表示可执行。 */

.macro FAULT_HANDLER name, kind          /* 定义汇编模板；name 是入口名，kind 是故障编号。 */
.global \name                            /* 导出入口名，供向量表在链接时引用。 */
.type \name, %function                   /* 把这个符号标记为函数，供链接器和调试器识别。 */
.thumb_func                              /* 标记下一个入口为 Thumb 函数。 */
\name:                                   /* 用宏参数生成标签；硬件从这里开始执行。 */
    mov r2, lr                           /* 复制 LR 到 R2，保存硬件写入的 EXC_RETURN。 */
    movs r3, #\kind                      /* 把本次故障的编号放入 R3；# 表示立即数。 */
    movs r6, #0                          /* R6 = 0：硬件故障没有软件 panic 的 detail 参数。 */
    movs r7, #0                          /* R7 = 0：硬件故障没有软件 panic 的 value 参数。 */
    b .Lcapture                          /* 跳到公共入口；B 不会改写 LR。 */
.size \name, .-\name                     /* 当前位置减去入口地址，得到此函数的字节数。 */
.endm                                    /* 结束宏定义。 */

FAULT_HANDLER HardFault_Handler, 0       /* 生成 HardFault 入口，记录编号 0。 */
FAULT_HANDLER MemManage_Handler, 1       /* 生成内存管理故障入口，记录编号 1。 */
FAULT_HANDLER BusFault_Handler, 2        /* 生成总线故障入口，记录编号 2。 */
FAULT_HANDLER UsageFault_Handler, 3      /* 生成用法故障入口，记录编号 3。 */

.global RTOS_FaultPanic                  /* 导出软件 panic 入口，供 C 代码调用。 */
.type RTOS_FaultPanic, %function         /* 把软件入口标记为函数。 */
.thumb_func                              /* 标记下一个标签为 Thumb 函数入口。 */
RTOS_FaultPanic:                         /* 软件主动报告故障时从这里进入。 */
    mov r3, r0                           /* 第一个参数 kind 从 R0 移到 R3，腾出 R0 记录 MSP。 */
    mov r6, r1                           /* 第二个参数 detail 从 R1 移到 R6，腾出 R1 记录 PSP。 */
    mov r7, r2                           /* 第三个参数 value 从 R2 移到 R7。 */
    movs r2, #0                          /* 软件调用没有异常返回值，用 0 标记。 */
    b .Lcapture                          /* 与硬件故障共用下面的现场采集代码。 */
.size RTOS_FaultPanic, .-RTOS_FaultPanic /* 记录软件入口的字节数。 */

.Lcapture:                               /* 两个入口在此汇合；此时尚未切栈。 */
    mrs r0, msp                          /* 读 MSP 到 R0，保留切栈前的主栈地址。 */
    mrs r1, psp                          /* 读 PSP 到 R1，保留进程栈地址。 */
    mrs r4, primask                      /* 先保存 PRIMASK，以便记录进入时的中断屏蔽状态。 */
    cpsid i                              /* 设置 PRIMASK，屏蔽可配置优先级的异常和中断。 */
    /* 已有处理程序使用故障栈时，不能再次把 MSP 重置到栈顶。 */
    ldr r12, =rtos_fault_active          /* 让 R12 保存处理标志的地址，相当于 &rtos_fault_active。 */
    ldr r5, [r12]                        /* 方括号表示访问内存：从该地址读出标志值到 R5。 */
    cbnz r5, .Lhalt                      /* 若标志非零，说明已在处理故障，跳到停机处。 */
    movs r5, #1                          /* 准备标志值 1，表示正在处理故障。 */
    str r5, [r12]                        /* 将 1 写回 R12 指向的标志变量。 */
    mrs r8, control                      /* 把此时的 CONTROL 读到 R8，保留修改前的值。 */
    ldr r5, =rtos_fault_stack + RTOS_FAULT_STACK_BYTES /* 故障栈首地址加容量，得到向下增长的栈的初始栈顶。 */
    msr msp, r5                          /* 用 R5 设置 MSP；旧 MSP 已保存在 R0 中。 */
    /* 硬件异常在处理程序模式使用 MSP；软件 panic 也可能来自使用 PSP 的线程。 */
    bic r5, r8, #2                       /* 复制 CONTROL 到 R5 并清除位 1（SPSEL），选择 MSP。 */
    msr control, r5                      /* 写回 CONTROL，使在线程模式发起的 panic 也使用 MSP。 */
    isb                                  /* 指令同步屏障，使后续指令按更新后的设置执行。 */
    sub sp, sp, #RTOS_FAULT_ENTRY_BYTES  /* SP 减去 48，在故障栈上为 RTOS_FaultEntry_s 留出空间。 */
    stmia sp, {r0-r3}                    /* 从 SP 起依次写入 msp、psp、exc_return、kind，各占 4 字节。 */
    str r4, [sp, #16]                    /* 在 SP + 16 处写入 primask，即屏蔽中断前的值。 */
    mrs r4, basepri                      /* 读取中断屏蔽的优先级阈值 BASEPRI。 */
    str r4, [sp, #20]                    /* 在 SP + 20 处写入 basepri。 */
    mrs r4, faultmask                    /* 读取故障屏蔽寄存器 FAULTMASK。 */
    str r4, [sp, #24]                    /* 在 SP + 24 处写入 faultmask。 */
    str r8, [sp, #28]                    /* 在 SP + 28 处写入先前保存在 R8 的 control。 */
    mrs r4, ipsr                         /* 读取 IPSR：当前异常编号，线程模式下为 0。 */
    str r4, [sp, #32]                    /* 在 SP + 32 处写入 ipsr。 */
    str r6, [sp, #36]                    /* 在 SP + 36 处写入 detail，来源为软件参数或 0。 */
    str r7, [sp, #40]                    /* 在 SP + 40 处写入 value，来源为软件参数或 0。 */
    movs r4, #0                          /* 准备写入保留字段的值 0。 */
    str r4, [sp, #44]                    /* 在 SP + 44 处将 reserved 字段清零。 */
    mov r0, sp                           /* 把记录首地址放入 R0，作为 C 函数的第一个参数。 */
    b rtos_fault_dispatch                /* 跳到不返回的 C 处理函数，继续使用故障栈。 */
.Lhalt:                                  /* 重复进入故障处理时的停机标签。 */
    b .Lhalt                             /* 跳回同一标签，停在循环中。 */

.section .note.GNU-stack,"",%progbits    /* 声明本汇编文件无需可执行栈，供链接器使用。 */
