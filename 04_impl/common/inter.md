# 公共后端契约接口说明

本目录定义平台与具体后端共享的 ops 操作表，不包含 HAL 类型。
外设操作通过只读 ops 和不透明 ctx 绑定；具体句柄仅由后端解释。

## BSP 契约

| 头文件 / 操作表 | 能力与关键约束 |
| --- | --- |
| [impl_adc.h](impl_adc.h) / `ADC_Ops_s` | read、attach_isr、start_it/stop_it、attach_dma、start_dma/stop_dma；DMA 长度为 uint16_t 样本数。 |
| [impl_can.h](impl_can.h) / `CAN_Ops_s` | send/send_to、attach_cb、start、tx_free；标准 ID、最多 8 字节，发送 true 仅表示入队。 |
| [impl_dwt.h](impl_dwt.h) / `DWT_Ops_s` | get_cycle/get_cycle64、get_freq_hz、get_us、delay_us；周期频率为 Hz，延时为忙等微秒。 |
| [impl_flash.h](impl_flash.h) / `Flash_Ops_s` | read/write/erase、sector_of/sector_base/sector_size、size/is_erased/write_granularity；偏移相对区域起点，单位字节。 |
| [impl_gpio.h](impl_gpio.h) / `GPIO_Ops_s` | set/reset/toggle/write/read；写入 0 为低电平，非零为高电平。 |
| [impl_iic.h](impl_iic.h) / `IIC_Ops_s` | mem_write/mem_read、transmit/receive 及对应 async、is_ready、attach_cb、seq_transfer；IIC_Seq_Step_s 数组须保留到传输结束。 |
| [impl_pwm.h](impl_pwm.h) / `PWM_Ops_s` | start/stop、set_compare、get_period、set_frequency；比较值为计数、频率为 Hz。 |
| [impl_spi.h](impl_spi.h) / `SPI_Ops_s` | transmit/receive/transmit_receive 及对应 async、attach_cb、cs_assert/cs_deassert、is_busy；持有片选同时占用总线。 |
| [impl_uart.h](impl_uart.h) / `UART_Ops_s` | transmit/receive/transmit_async、attach_cb、start_rx/stop_rx；异步缓冲区须保持有效。 |

## RTOS 契约

| 头文件 / 入口 | 能力与关键约束 |
| --- | --- |
| [impl_memory.h](impl_memory.h) / `IMPL_Memory_GetOps` | IMPL_Memory_Ops_s 的 alloc/free 需支持并发任务与 free(NULL)；实现层使用 IMPL_malloc/IMPL_free。 |
| [impl_mutex.h](impl_mutex.h) / `IMPL_Mutex_GetOps` | IMPL_Mutex_Ops_s 的 init/lock/unlock、lock_forbidden 及 recursive 变体；调用者持有存储，获取锁不得在 ISR 中阻塞。 |
| [impl_sem.h](impl_sem.h) / `IMPL_Sem_GetOps` | IMPL_Sem_Ops_s 的 init_counting/init_binary、take/give/count；二值信号量初始为空，give 支持 ISR。 |
| [impl_task.h](impl_task.h) / `IMPL_Task_GetOps` | IMPL_Task_Ops_s 的创建、通知、周期等待、诊断、挂起恢复、删除、调度及故障初始化；栈/TCB 长度均为字节。 |

## 共同约定

- 平台层只依赖本目录，具体 MCU/RTOS 后端实现操作表；后端不得反向调用平台层。
- 超时按各签名的毫秒参数传入；RTOS 的 IMPL_*_WAIT_FOREVER 为 0xFFFFFFFFu。
- 回调携带调用者 arg；中断回调不得阻塞，借用的接收数据需要长期保留时应复制。
- 异步启动成功不代表操作完成；缓冲区与 ctx 的生命期必须覆盖在途传输和回调。
- 可选 ops 成员及具体返回语义以对应头文件为准；创建/销毁规则见各后端 inter.md。
