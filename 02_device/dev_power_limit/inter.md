# dev_power_limit 接口说明

用电机功率模型预测总功耗，以统一比例缩放多电机命令，保持各命令之间的比例。
公开头文件：[dev_power_limit.h](dev_power_limit.h)。

## 初始化与模型

- `DEV_PowerLimit_Init` 复制配置到调用者提供的实例，失败返回 false，不能使用全零配置。
- 电机数为 1～8，功率预算为正数 W；铜损系数必须大于 0。
- `torque_per_output` 将 ESC 输出单位转换成 N·m；`rate_per_velocity` 将反馈速度转换成 rad/s。
- 速度为 rpm 时换算因子约 0.10472；必须保证电流反馈与控制器输出采用一致的量纲。
- 每台电机模型为铜损、速度平方损耗及机械功率之和，总功率另加一份静态损耗。
- `DEV_PowerLimit_SetBudget` 修改预算，忽略非正或非有限值。
- `DEV_PowerLimit_SetModel` 替换当前模型，非法模型整体拒绝。

## 周期处理

- `DEV_PowerLimit_Update` 接收反馈和原始命令，输出缩放后命令；数组至少含 motor_count 项。
- 目标输出数组可与 requests 相同；预算充足时直接通过，超限时统一乘 0～1 的系数。
- 必须检查返回值，失败后不要发送未经验证的原始请求；空指针也不保证有可写的归零目标。
- `DEV_PowerLimit_Predict` 计算一组候选命令的总预测功率，单位 W。
- `DEV_PowerLimit_FeedMeasured` 输入实测总功率 W，利用最近 Update 的反馈辨识损耗系数。
- FeedMeasured 应在对应周期 Update 之后调用；负值、非有限值或尚无 Update 时拒绝。
- 不提供实测功率也可工作，此时采用已配置模型；预测限幅不能替代实际电源保护。

## 诊断与调用约束

- `DEV_PowerLimit_GetScale` 返回最近缩放系数。
- `DEV_PowerLimit_GetRequestedPower` / `DEV_PowerLimit_GetLimitedPower` 分别返回限幅前后预测功率 W。
- `DEV_PowerLimit_GetModel` 返回当前模型内部引用；`DEV_PowerLimit_GetLimitRatio` 返回限幅周期占比。
- 实例无动态分配，只允许一个拥有者上下文更新；读取模型时避免并发修改。
- 内联 getter 要求有效实例；输入数组只需在本次调用期间有效。
