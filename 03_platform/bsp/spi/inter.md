# SPI 接口说明

一个 `SPI_Instance_s` 对应一个从设备及片选；后端协调同总线多个设备的传输。
公开头文件：[plat_spi.h](plat_spi.h)。

## 构建

- `PLAT_SPI_Init(inst, ops, ctx)` 初始化调用方存储并连接回调，返回 bool。
- `PLAT_SPI_Create(ops, ctx)` 分配实例，失败 NULL；两者仅对定义 `PLAT_ALLOW_CONSTRUCTION` 的组合根可见。
- 实例、ops、ctx 必须长期有效；无公开 Destroy/取消接口，固定设备优先静态初始化。

## 数据接口

- `PLAT_SPI_Send(spi, tx, len, timeout)` / `PLAT_SPI_Receive(spi, rx, len, timeout)`：阻塞收发。
- `PLAT_SPI_Transfer(spi, tx, rx, len, timeout)`：阻塞全双工，每个方向 len 字节，tx/rx 不可重叠。
- len 单位为字节；timeout 由后端定义，通常为毫秒；返回 false 表示忙、超时或错误。
- `PLAT_SPI_SendAsync` / `PLAT_SPI_ReceiveAsync` / `PLAT_SPI_TransferAsync`：启动对应异步操作，无 timeout 参数。
- 异步模式在后端创建时确定；true 仅表示启动成功，失败 false。
- `PLAT_SPI_OnSendComplete` 注册 `PLAT_SPI_TxCallback`。
- `PLAT_SPI_OnReceive` 注册 `PLAT_SPI_RxCallback`，提供接收缓冲与字节数；全双工完成也走接收回调。
- `PLAT_SPI_OnError` 注册 `PLAT_SPI_ErrCallback`，错误为 `IMPL_SPI_ERR_*` 位或。
- 回调注册传 NULL 可清除；回调在中断上下文运行，不可阻塞。

## 片选与并发

- `PLAT_SPI_Select(spi)` 预留总线并持续拉住片选，成功 true；其他设备占用时 false。
- `PLAT_SPI_Deselect(spi)` 释放预留和片选，未持有时无操作；跨多次传输的事务必须成对调用。
- 传输错误会由后端强制释放片选和总线，错误后调用 Deselect 仍安全。
- `PLAT_SPI_IsBusy(spi)` 查询共享总线是否正在传输，只是快照，启动操作仍需检查返回值。
- 保持片选区间应短小；同实例的多调用者仍需协调完整事务。
- 异步缓冲使用 [PLAT_DMA_BUF](../dma_buf/plat_dma_buf.h)，完成前保持有效且不得复用。
