# STM32F4 CAN 接口说明

为同一 CAN 外设上的逻辑节点提供发送、接收路由和错误回调。
本目录为 STM32F4 参考后端，不参与当前 STM32H723 固件构建。
头文件：[impl_stm32_can.h](impl_stm32_can.h)。

## 入口

| 接口 | 说明 |
| --- | --- |
| `IMPL_STM32_CAN_CreateCtx(handle, tx_id, rx_id)` | 创建不透明上下文；无效配置或创建失败返回 NULL。 |
| `IMPL_STM32_CAN_CreateCtxRange(handle, tx_id, rx_id_first, rx_id_last)` | 申领包含两端的连续接收 ID 范围，失败返回 NULL。 |
| `IMPL_STM32_CAN_GetOps()` | 返回只读操作表，供板级装配绑定平台实例。 |
| `IMPL_STM32_CAN_DestroyCtx(ctx)` | 结束上下文生命周期，允许 NULL；具体资源行为见下。 |

## 参数与使用

- 发送和接收 ID 均为 11 位标准标识符；接收 ID 或范围不得与同总线其他节点重叠。
- 板级装配使用 GetOps 与 ctx 初始化平台实例，上层通过对应 PLAT 接口操作；HAL 句柄须持续有效。
- 创建上下文不会启动总线；由平台绑定回调后调用 Start，每个节点都需要启动。
- 发送成功只表示入队，非总线发送完成；帧载荷最多 8 字节。
- DestroyCtx 撤销节点接收路由并释放上下文；共享总线记录和已安装的硬件过滤器保留。释放须与调用及中断回调协调。
- F4 使用 CAN_HandleTypeDef；bxCAN 把范围展开为逐 ID 过滤项，不节省硬件过滤槽。
