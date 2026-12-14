# STM32H723 故障诊断与停机

本实现适用于当前 Cortex-M7、非 MPU FreeRTOS 端口，依赖 C 运行时已完成初始化。
处理目标是留下诊断现场并停止本地执行，不尝试从任意内存破坏中恢复。

## 执行顺序

1. `rtos_fault_entry.S` 捕获入口 MSP/PSP/EXC_RETURN、PRIMASK/BASEPRI/FAULTMASK/CONTROL/IPSR，
   设置 PRIMASK，切换到 2 KiB 应急 MSP。致命 RTOS hook 也使用此入口。
2. 保存 SCB 状态、原始故障地址和原因参数，计算校验值，最后写有效标记。
3. 调用 `Board_FaultStop()`，复位 DMA1/2、TIM3/12 和 FDCAN，将 PB1、PB15 切为推挽低电平。
   无 HAL、锁、堆分配、延时或 RTOS 调用。
4. 检查 EXC_RETURN、DTCM 范围、对齐及 CFSR 入栈/退栈/延迟保存错误标志。
   仅对可读取的栈帧补充 R0-R3、R12、LR、PC、xPSR；基本帧与浮点扩展帧的核心寄存器
   均从 SP 开始，扩展帧额外检查其后 18 个字的存储范围。
   未执行浮点指令，也不读取可能尚未保存的浮点寄存器。
5. 尝试通过 RTT 通道 1（名称 `Fault`）输出，保持 IRQ 屏蔽并停机。普通日志仍使用通道 0。

`frame_valid == 1` 只表示帧通过结构/范围检查并成功读取，不能证明栈内容未遭破坏。
异步总线错误的 PC 不一定是出错指令。BFAR/MMFAR 必须结合各自有效位解释。
非法执行状态、入栈失败等消息只报告硬件状态，不武断归因于某一种软件错误。

## 保留与读取

`rtos_fault_record` 位于不清零的 DTCM `.fault_record`，不与普通日志共享缓冲区。
记录含版本、校验值和完成标记；一次新故障会替换旧记录。
格式化输出失败、RTT 无连接或关闭 `UTIL_LOG_LEVEL` 均不影响已完成的记录。

调试器停止 CPU 后，在对应 ELF 的 GDB 中查看：

```gdb
p rtos_fault_record
p/x rtos_fault_record.frame.pc
p/x rtos_fault_record.cfsr
```

启动诊断代码可调用 `RTOS_FaultRead(&record)` 验证并复制记录，读取后调用
`RTOS_FaultClear()` 清除。初始化陷阱不会清除记录。断言的 `detail` 是文件字符串地址，
`value` 是行号；栈溢出的 `detail` 是任务句柄，禁止假设该 TCB/任务名仍然完整；
分配失败的 `value` 是配置堆大小，不表示失败一定由堆配置过小造成。

`.fault_record` 由 `cmake/fault_record.ld` 插入构建目录中的链接脚本副本，
位置在 BSS 清零范围之外、Newlib `_end` 之前。原始 CubeMX 脚本不修改。
复位是否保留 DTCM 由复位源决定，断电、重新下载或调试器初始化可能使记录丢失。
使用同一固件 ELF 解码地址；记录不是 Flash 持久化日志。

## 不能保证的情况

- 所有现用任务栈和 MSP 均在 DTCM；移植到其他 RAM 时必须重新审查范围与可访问性。
- DTCM/ECC、总线、应急栈或记录区本身损坏，或者在硬件完成异常入口前就发生 Lockup，
  软件不能保证输出。处理器允许再次进入处理函数时，入口保护会直接停住，保留已完成记录；
  HardFault 内再次故障仍可能由硬件直接 Lockup。
- PRIMASK 不屏蔽 NMI/HardFault；本路径不把 FAULTMASK 当作恢复机制。
- 停止 FDCAN 发送不保证外部电机立即停转。驱动器通信超时和独立急停必须按实机验证。
  当前未启用硬件看门狗，不新增自动复位/自动重新使能电机的行为。
- [停机接口](../../04_impl/common/board_fault.h) 由故障处理代码和板级实现共享。
  即使 `Board_Init()` 尚未执行，停机也必须能直接操作寄存器，不能依赖资源表、HAL 或调度器。
- 更改 `board_stm32h7.c` 的 `bind_resources()` 或 CubeMX 的 TIM3/PB1、TIM12/PB15 接线时，
  同步核对 [板级停机实现](../../01_application/board/board_fault_stm32h7.c)。

## 验证

主机测试覆盖原始 MSP、PSP、浮点扩展帧、保护页上的不可信栈、地址有效位、
RTT 丢弃、记录校验、日志关闭时的致命 hook 和板级寄存器操作。

在安装 `unicorn`、`pyelftools` 的独立 Python 环境中执行真实链接后的 ARM 入口指令：

```sh
python tests/impl/rtos/freertos/check_fault_entry.py <build-dir>/COD_UniFramework_H7.elf
```

该检查覆盖入口快照、切栈、重复进入保护和保留区链接位置，不模拟 MCU 总线、
真实异常入栈或物理执行器。板上仍需分别注入线程/ISR 故障、浮点上下文故障、
RTT 断连及栈损坏，验证记录、输出电平和驱动器停机时间。

栈帧布局、CFSR 地址有效位与错误标志依据
[Arm DUI0646 Figure 2.2](https://documentation-service.arm.com/static/61efd6602dd99944d051417b)
及 [ST PM0253](https://www.st.com/resource/en/programming_manual/pm0253-stm32f7-series-and-stm32h7-series-cortexm7-processor-programming-manual-stmicroelectronics.pdf)。
