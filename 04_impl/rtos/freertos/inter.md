# FreeRTOS 配置与故障接口说明

本目录负责内核配置、系统异常及运行时 hook；任务、锁、信号量、内存接口位于各子目录。
入口文件：[FreeRTOSConfig.h](FreeRTOSConfig.h)、[rtos_fault.h](rtos_fault.h)、[rtos_hooks.c](rtos_hooks.c)。

## 接口

| 入口 | 说明 |
| --- | --- |
| `RTOS_FaultInit()` | 启用 MemManage、BusFault、UsageFault 和整数除零陷阱；可重复调用，可在调度前调用。 |
| `RTOS_AssertFailed(file, line)` | configASSERT 失败路径，记录位置并停止运行。 |
| `vApplicationGetIdleTaskMemory` | 为内核提供静态 Idle 任务 TCB 与栈。 |
| `vApplicationStackOverflowHook` | 栈溢出时记录任务并停止。 |
| `vApplicationMallocFailedHook` | 堆分配失败时记录原因并停止。 |
| `SysTick_Handler` | 向 FreeRTOS 转发系统 tick；HAL 时基独立。 |
| `HardFault_Handler` / `MemManage_Handler` / `BusFault_Handler` / `UsageFault_Handler` | 异常入口，输出故障上下文并停止。 |

## 配置约束

- 当前 tick 为 1000 Hz、优先级数为 7、堆大小为 24576 字节；支持静态及动态分配。
- 普通业务通过 PLAT_Task_FaultInit 等平台入口访问，不直接调用 hook 或异常处理器。
- 可调用 FreeRTOS API 的中断，其数值优先级不得小于 configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY，当前为 5。
- SEGGER_RTT_MAX_INTERRUPT_PRIORITY 必须与 configMAX_SYSCALL_INTERRUPT_PRIORITY 一致，rtos_hooks.c 编译期检查。
- SVC/PendSV/SysTick 和故障处理器只能有一个有效实现；CubeMX 再生成时注意重复定义。
- 端口背景说明见 [PORTING.md](PORTING.md)；具体数值以当前配置头文件为准。
