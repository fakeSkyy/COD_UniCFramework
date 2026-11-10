# dev_dji_motor 接口说明

管理 M3508、M2006、GM6020 反馈与控制，将最多四台电机的命令打包为一帧 CAN。
公开头文件：[dev_dji_motor.h](dev_dji_motor.h)。

## 建立总线与电机

- `DEV_DJIMotor_ControlIdFor` 根据类型和配置 ID 求控制帧 ID；无效组合返回 0。
- `DEV_DJIMotor_FeedbackIdFor` 在创建电机前求反馈 ID；`DEV_DJIMotor_FeedbackId` 查询实例的反馈 ID。
- `DEV_DJIMotor_BusInit` 绑定 CAN 实例及 0x200、0x1FF 或 0x2FF 控制帧 ID。
- `DEV_DJIMotor_Attach` 初始化调用者提供的电机存储并占用对应槽位；冲突或总线不匹配返回 false。
- GM6020 的协议真实 ID 比配置 ID 大 4；须避免不同型号反馈 ID 在同一 CAN 总线上冲突。
- 控制器可为 NULL，表示由调用者直接设置输出；实例、总线和控制器均须持续有效。

## 控制周期

- `DEV_DJIMotor_SetTarget` 设置控制器目标，单位由所选反馈和控制器决定。
- `DEV_DJIMotor_SetOutput` 设置 ESC 原生单位的直接输出，并按型号限幅。
- `DEV_DJIMotor_SetFeedforward` 绑定可选前馈控制器，NULL 解除绑定。
- `DEV_DJIMotor_SetMeasurementSource` 选择测量指针；NULL 恢复内部包络角，外部存储须长于使用期。
- `DEV_DJIMotor_SetReverse` 同时反转命令与反馈运动方向。
- `DEV_DJIMotor_SetEnabled` 控制使能；禁用时仍在控制帧中发送零命令。
- `DEV_DJIMotor_CommitBus` 执行控制、前馈、限幅并发送整帧；`dt_s` 为实际周期秒数。
- Commit 返回 true 只表示成功入发送队列；false 时检查 CAN 状态和发送失败计数。

## 反馈与诊断

- `DEV_DJIMotor_OnFeedback` 解码已经按 ID 路由的帧，长度至少 8 字节，`now_ms` 单位毫秒。
- `DEV_DJIMotor_IsOffline` 按毫秒时间戳和超时检测失联；未收到反馈也视为失联。
- `DEV_DJIMotor_GetFeedback` 返回内部反馈引用：输出轴角度 deg、转速 rpm、电流为原始 ESC 单位。
- `DEV_DJIMotor_GetOutput` 返回最终命令；`DEV_DJIMotor_GetTxFailCount` 返回总线入队失败累计数。
- 包络角为 [-180, 180)，累计角保留转数；GM6020 输出上限 25000，其余两型为 16384。

## 并发约束

- OnFeedback 可在 CAN 中断调用；反馈各字段可独立读取，但整组数据不是原子快照。
- 控制、绑定和参数修改应由同一控制上下文串行执行；内联 getter 要求有效实例。
- 内嵌 `wd` 可交给 `DEV_Watchdog_Register` 统一监督，应用须主动注册。
