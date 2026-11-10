# STM32H7 UART 接口说明

将一个 UART 外设绑定到阻塞发送、异步发送与后台接收接口。
本目录为当前 STM32H7 固件的具体后端。
头文件：[impl_stm32_uart.h](impl_stm32_uart.h)。

## 入口

| 接口 | 说明 |
| --- | --- |
| `IMPL_STM32_UART_CreateCtx(huart, mode)` | 创建不透明上下文；无效配置或创建失败返回 NULL。 |
| `IMPL_STM32_UART_GetOps()` | 返回只读操作表，供板级装配绑定平台实例。 |
| `IMPL_STM32_UART_DestroyCtx(ctx)` | 结束上下文生命周期，允许 NULL；具体资源行为见下。 |

## 参数与使用

- `huart` 为 HAL 外设句柄；`mode` 选择 IT 或 DMA，波特率和 DMA 配置由 CubeMX 完成。
- 板级装配使用 GetOps 与 ctx 初始化平台实例，上层通过对应 PLAT 接口操作；HAL 句柄须持续有效。
- 异步发送缓冲区保持有效至完成回调；后台 RX 缓冲区保持有效至停止接收。
- 接收和错误回调在中断上下文执行；数据需跨回调保存时应复制。
- DestroyCtx 仅释放上下文，不撤销中断路由；先停止接收、等待发送完成并隔离回调后才能释放。
- 同一 UART 重复创建会失败；循环 DMA 按游标交付新增数据，不保证一次回调就是完整协议帧。
