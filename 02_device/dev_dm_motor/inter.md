# dev_dm_motor 接口说明

通过 CAN 实现达妙电机 MIT 五参数命令、单次模式命令和反馈解码。
公开头文件：[dev_dm_motor.h](dev_dm_motor.h)。

## 初始化

- `DEV_DMMotor_Init` 使用调用者存储，复制配置并绑定 CAN 和可选力矩控制器；初始化不发送、默认禁用。
- `tx_id` 对应电机 ESC_ID，`rx_id` 对应 MST_ID，二者不可相同。
- 映射范围须与电机实际寄存器一致；零范围选默认值，减速比零选 1。
- 初始化返回 false 时应检查参数；部分非法字段会被默认值替代，不能只凭实例字段判断配置正确。
- `DEV_DMMotor_SetFeedforward` 添加力矩前馈；`DEV_DMMotor_SetMeasurementSource` 绑定外部测量。
- 默认测量为位置；测量源为 NULL 时恢复默认，非 NULL 指针必须持续有效。

## 单次命令

- `DEV_DMMotor_Enable` / `DEV_DMMotor_Disable` 分别发送一次使能或禁用帧；禁用同时复位控制器。
- `DEV_DMMotor_SetZero` 把当前位置设为零；J4310 断电后不保留该零点。
- `DEV_DMMotor_ClearFault` 发送一次清故障帧，故障原因应由应用处理。
- 这些接口返回 true 表示帧已入队，不等于已收到硬件执行确认。

## 周期命令

- `DEV_DMMotor_SetMIT` 设置位置、速度、kp、kd、前馈力矩，按配置范围饱和。
- 位置单位 rad、速度 rad/s、力矩 N·m；运动量按输出轴约定，控制器输出为力矩。
- `DEV_DMMotor_SetTorque` 将其他 MIT 项清零后设置纯力矩。
- `DEV_DMMotor_SetPosition` 设置目标位置和刚度、阻尼；`DEV_DMMotor_SetTarget` 设置上位控制器目标。
- `DEV_DMMotor_Commit` 步进控制器并发送 MIT 帧，`dt_s` 为实际间隔秒数。
- 禁用或 dt 非正/非有限时不步进控制器；禁用状态仍可发送 MIT 帧。

## 反馈与寿命

- `DEV_DMMotor_OnFeedback` 接收按 rx_id 路由的至少 8 字节反馈，时间参数单位 ms，可在中断中调用。
- `DEV_DMMotor_IsOffline` 检查反馈超时；无历史反馈也判定离线。
- `DEV_DMMotor_HasFault` / `DEV_DMMotor_GetFault` 查询最近反馈故障码。
- `DEV_DMMotor_GetFeedback` 返回内部反馈引用；`DEV_DMMotor_IsEnabled` 查询驱动记录的使能状态。
- `DEV_DMMotor_GetTxFailCount` 查询入队失败累计数。
- CAN、控制器和实例存储由调用者维持；控制操作串行执行，反馈整组读取不是原子快照。
- 内联查询要求有效实例；内嵌 `wd` 由应用按需注册到设备看门狗。
