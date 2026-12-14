# CAN 接口说明

一个实例表示总线上的一个逻辑节点，绑定发送 ID 和接收 ID；多个节点可共用外设。
公开头文件：[plat_can.h](plat_can.h)。

## 构建与启动

- `CAN_Bus_s` 是 Board 提供的物理总线，业务模块只接收 `const CAN_Bus_s*`。
- 单线程启动时调用 `PLAT_CAN_CreateNode(bus, &config)`。配置类型为 `CAN_NodeConfig_s`，包含发送 ID 和接收范围。配置可在栈上，节点保留到复位。
- 平台先校验标准帧 ID，再分配节点并绑定后端。失败返回 `NULL`。创建成功后先注册接收回调，再启动节点。
- `CAN_Instance_s` 保存 ops、后端 ctx、收帧及错误回调。
- `PLAT_CAN_Init(inst, ops, ctx)` 使用调用方存储，成功 true，失败 false。
- `PLAT_CAN_Create(ops, ctx)` 分配实例，失败 NULL；两者仅向定义 `PLAT_ALLOW_CONSTRUCTION` 的组合根开放。
- 构建会连接后端回调，但不会启动总线；实例、ops、ctx 必须长期有效。
- `PLAT_CAN_Start(can)` 安装本节点过滤器并按需启动外设，失败返回 false。
- 同总线启动具有幂等性，但每个节点仍需调用 Start 来安装自己的过滤器。
- 当前无公开 Stop/Destroy 接口，固定节点优先静态初始化。

## 发送与事件

- `PLAT_CAN_Send(can, data, len)` 使用节点发送 ID 入队。
- `PLAT_CAN_SendTo(can, id, data, len)` 使用显式 ID 入队。
- 长度以字节计，超过 `IMPL_CAN_MAX_DLC` 会截断；数据入队时复制，调用后可复用。
- 发送返回 true 仅代表成功入队，false 表示未启动、邮箱满等失败；不代表总线发送完成。
- `PLAT_CAN_TxFree(can)` 返回空闲邮箱数，只是瞬时快照，发送仍须检查返回值。
- `PLAT_CAN_OnReceive(can, cb)` 注册 `PLAT_CAN_RxCallback`，参数为实例、帧 ID、数据和字节数。
- `PLAT_CAN_OnError(can, cb)` 注册 `PLAT_CAN_ErrCallback`，错误为 `IMPL_CAN_ERR_*` 位或。
- 两个注册接口均允许 NULL 清除回调。

## 并发约束

- 先注册回调，再启动节点，避免收到帧时无处理者。
- 接收和错误回调运行于中断上下文；接收数据仅在回调期间有效，需要留存时复制。
- 总线错误会通知共享该外设的各实例；回调不可阻塞。
