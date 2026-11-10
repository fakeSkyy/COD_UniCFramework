# IIC 接口说明

一个 `IIC_Instance_s` 表示某条 I2C 总线上的一个从设备，地址及异步模式在后端上下文中确定。
公开头文件：[plat_iic.h](plat_iic.h)。

## 构建与生命周期

- `PLAT_IIC_Init(inst, ops, ctx)` 初始化调用方存储，返回 bool，并绑定后端回调。
- `PLAT_IIC_Create(ops, ctx)` 分配实例，失败返回 NULL。
- 两者只对定义 `PLAT_ALLOW_CONSTRUCTION` 的组合根可见；无公开 Destroy/异步取消接口。
- 实例、ops、ctx 须覆盖全部使用期；固定设备优先静态初始化。

## 阻塞接口

- `PLAT_IIC_MemWrite` / `PLAT_IIC_MemRead`：设备寄存器写/读。
- `PLAT_IIC_Transmit` / `PLAT_IIC_Receive`：不带寄存器地址阶段的原始发送/接收。
- `PLAT_IIC_IsReady(iic, trials, timeout)`：尝试地址应答，trials 为重试次数。
- `mem_addr` 为设备内寄存器地址，`mem_addr_size` 为地址字节数，只用 1 或 2。
- `len` 为字节数，timeout 由后端定义，通常毫秒；返回 true 成功，NACK、超时或错误返回 false。

## 异步接口与回调

- `PLAT_IIC_MemWriteAsync` / `PLAT_IIC_MemReadAsync`：启动寄存器写/读。
- `PLAT_IIC_TransmitAsync` / `PLAT_IIC_ReceiveAsync`：启动原始发送/接收。
- `PLAT_IIC_SeqTransfer(iic, steps, count)`：按 `IIC_Seq_Step_s` 数组执行复合事务，count 为段数。
- 序列通过每段 `IIC_Frame_e` 控制重复 START 等边界，作为一次原子总线操作执行。
- 异步 true 仅表示已启动；忙或启动失败返回 false；完成通知按最后一段的方向选择。
- `PLAT_IIC_OnWriteComplete` 注册 `PLAT_IIC_TxCallback`；`PLAT_IIC_OnReadComplete` 注册 `PLAT_IIC_RxCallback`。
- `PLAT_IIC_OnError` 注册 `PLAT_IIC_ErrCallback`，错误参数为 `IIC_ERR_*` 位或；注册 NULL 清除。

## 缓冲与并发

- 异步数据缓冲使用 [PLAT_DMA_BUF](../dma_buf/plat_dma_buf.h)，步骤数组和所有缓冲保持有效至完成。
- 先注册回调再启动；回调在中断上下文执行，不可阻塞。
- 平台不提供事务队列；共享总线竞争按后端返回结果处理，不得在完成前复用传输缓冲。
