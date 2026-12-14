# FreeRTOS 配置与故障接口说明

本目录负责内核配置、系统异常及运行时 hook；任务、锁、信号量、内存接口位于各子目录。
入口文件：[FreeRTOSConfig.h](FreeRTOSConfig.h)、[rtos_fault.h](rtos_fault.h)、[rtos_hooks.c](rtos_hooks.c)。

## 接口

| 入口 | 说明 |
| --- | --- |
| `RTOS_FaultInit()` | 启用 MemManage、BusFault、UsageFault 和整数除零陷阱；可重复调用，可在调度前调用。 |
| `RTOS_AssertFailed(file, line)` | configASSERT 失败路径，记录位置并停止运行。 |
| `vApplicationGetIdleTaskMemory` | 为内核提供静态 Idle 任务 TCB 与栈。 |
| `vApplicationStackOverflowHook` | 栈溢出时记录任务句柄地址并停止；不解引用可能损坏的任务名。 |
| `vApplicationMallocFailedHook` | 堆分配失败时记录原因并停止。 |
| `SysTick_Handler` | 向 FreeRTOS 转发系统 tick；HAL 时基独立。 |
| `HardFault_Handler` / `MemManage_Handler` / `BusFault_Handler` / `UsageFault_Handler` | 异常入口，输出故障上下文并停止。 |
| `RTOS_FaultRead(out)` / `RTOS_FaultClear()` | 校验并读取保留的崩溃记录；取走后可显式清除。仅限启动诊断或停机状态，不与故障写入并发。 |
| `RTOS_FaultPanic(kind, detail, value)` | 特权上下文的内部致命错误入口；切换应急栈，保存原因与地址参数，不返回。 |

## 故障路径

- 汇编入口在调用 C 前保存 MSP、PSP、EXC_RETURN 和屏蔽状态，关闭可屏蔽中断，切换到 2 KiB 独立应急栈；重复进入时直接停住。
- 先保存最小寄存器记录并关闭本板局部输出，再检查旧栈；仅读取完整位于 DTCM 的基本/浮点扩展核心帧。入栈、退栈或浮点延迟保存错误时不读取旧栈。
- `frame_valid` 表示通过范围检查并完成读取，不保证业务数据未被破坏。BFAR/MMFAR 只有有效位为 1 才作为故障地址输出。
- 崩溃记录位于 DTCM 的 `.fault_record`，含版本和校验值；启动代码不清零，复位是否保留取决于复位源，断电不保留。
- 故障文本使用 RTT 上行通道 **1（Fault）**；普通日志仍是通道 0。故障通道非阻塞，文本可能丢失，内存记录独立于日志等级和调试器连接。
- 保持停机，不自动复位。板级实现复位 DMA1/2、TIM3/12、FDCAN，并将 PB1 加热器、PB15 蜂鸣器输出拉低。外部电机仍需驱动器超时/硬件急停，不能把停止 CAN 发送等同于停转。
- 读取方法、验证命令及限制见 [故障诊断说明](../../../docs/build/fault-handling.md)。

## 配置约束

- 当前 tick 为 1000 Hz、优先级数为 7、堆大小为 24576 字节；支持静态及动态分配。
- 普通业务通过 PLAT_Task_FaultInit 等平台入口访问，不直接调用 hook 或异常处理器。
- 可调用 FreeRTOS API 的中断，其数值优先级不得小于 configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY，当前为 5。
- SEGGER_RTT_MAX_INTERRUPT_PRIORITY 必须与 configMAX_SYSCALL_INTERRUPT_PRIORITY 一致，rtos_hooks.c 编译期检查。
- SVC/PendSV/SysTick 和故障处理器只能有一个有效实现；CubeMX 再生成时注意重复定义。
- 端口背景说明见 [PORTING.md](PORTING.md)；具体数值以当前配置头文件为准。
