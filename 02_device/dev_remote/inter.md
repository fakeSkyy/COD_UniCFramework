# dev_remote 接口说明

接收 DR16 DBUS 帧，提供遥控通道、鼠标、键盘状态及按键边沿和锁存状态。
公开头文件：[dev_remote.h](dev_remote.h)。

## 创建与更新

- `DEV_Remote_Create` 绑定 UART、分配实例及接收缓存，并启动后台接收；失败返回 NULL。
- UART 的线路配置由板级完成；设备占用 UART 的 `id` 和接收回调，该实例不可共享。
- `short_ticks`、`long_ticks`、`lost_ticks` 均为 Tick 次数，长按阈值须大于短按阈值。
- `DEV_Remote_Tick` 从固定周期任务调用，发布输入快照、更新按键状态并检查掉线。
- DBUS 每帧 18 字节；失联阈值应明显长于正常约 14 ms 的帧间隔。

## 输入查询

- `DEV_Remote_GetInput` 返回最近 Tick 的快照引用，有效至下一次 Tick 更新。
- 五个通道以零为中心，范围 ±660；两路开关值为 1～3，失联时为 0。
- `DEV_Remote_IsLinkLost` 查询失联；失联输入被归零、按键释放，避免保留最后操作。
- `DEV_Remote_GetKeyState` 查询 UP、PRESSED、DOWN、HELD、LONG_HELD 或 RELEASED。
- `DEV_Remote_IsKeyDown` 查询按住状态；`DEV_Remote_IsKeyPressed` / `DEV_Remote_IsKeyReleased` 查询单 Tick 边沿。
- `DEV_Remote_GetKeyToggle` 返回每次按下翻转的锁存值；`DEV_Remote_SetKeyToggle` 主动设置锁存值。
- 键索引包含 16 个键盘键和鼠标左右键；越界状态查询返回 UP。

## 诊断与生命周期

- `DEV_Remote_GetFrameCount` 返回创建以来接受的有效帧数。
- `DEV_Remote_GetErrorCount` 返回重同步丢弃的字节数，不是错误帧数。
- 公开 API 没有销毁入口，按启动创建、长期运行使用；UART 须始终有效。
- Tick 和消费者应协调运行，跨任务读取不得与快照修改无保护重叠。
- 同一 Tick 内重复读取不会消费边沿；需要单次执行的业务应每周期处理一次。
