# UART 接口说明

提供串口阻塞收发、异步发送、后台接收和可选接收环形缓冲。
公开头文件：[plat_uart.h](plat_uart.h)。

## 构建与生命周期

- `UART_Instance_s` 保存后端和回调，以及可选的接收 ring 状态。
- `PLAT_UART_Init(inst, ops, ctx)` 初始化调用方存储并绑定回调，返回 bool。
- `PLAT_UART_Create(ops, ctx)` 分配实例，失败 NULL；两者仅对定义 `PLAT_ALLOW_CONSTRUCTION` 的组合根可见。
- 实例、ops、ctx 持续有效；无公开 Destroy 接口，优先静态实例。

## 收发接口

- `PLAT_UART_Send(uart, data, len, timeout)` 阻塞发送，返回成功/失败。
- `PLAT_UART_Receive(uart, data, len, timeout)` 返回实际收到的字节数，超时可返回部分数据，错误可返回 0。
- len 单位为字节，timeout 单位由后端定义，通常毫秒。
- `PLAT_UART_SendAsync(uart, data, len)` 启动异步发送，true 表示已启动。
- `PLAT_UART_OnReceive` 注册 `PLAT_UART_RxCallback`；`PLAT_UART_OnSendComplete` 注册 `PLAT_UART_TxCallback`。
- `PLAT_UART_OnError` 注册 `PLAT_UART_ErrCallback`，错误为 `UART_ERR_*` 位或；注册 NULL 清除。
- `PLAT_UART_StartReceive(uart, buf, size)` 启动空闲线/流式后台接收，size 为字节数，返回 bool。
- `PLAT_UART_StopReceive(uart)` 停止后台接收；调用前接收缓冲必须一直有效。

## 环形缓冲

- `PLAT_UART_AttachRxRing(uart, storage, capacity)` 在启动接收前绑定存储，capacity 为 2 的幂次字节数。
- `PLAT_UART_Read(uart, data, len)` 立即取出最多 len 字节，返回实际数量。
- `PLAT_UART_Available(uart)` 返回当前可读字节数；未绑定 ring 时两个查询/读取接口返回 0。
- ring 满时保留旧数据，丢弃放不下的新数据；绑定后仍可同时执行接收回调。

## 缓冲与并发

- 异步发送与后台接收缓冲使用 [PLAT_DMA_BUF](../dma_buf/plat_dma_buf.h)；发送完成前不得修改。
- 后台缓冲由后端持续复用，不要直接读取；使用回调或 ring，回调数据只在本次调用有效。
- 一次接收回调不保证一帧，可能合并或分割协议帧，解析器须自行识别边界。
- 回调运行于中断上下文，不可阻塞；ring 仅支持单生产者 ISR、单消费者任务，存储覆盖实例使用期。
