# dev_motor_pid 接口说明

将 `UTIL_PID` 适配成 DJI 或达妙电机控制器，支持单环与双环串级。
公开头文件：[dev_motor_pid.h](dev_motor_pid.h)。

## 初始化与绑定

- `DEV_MotorPID_Init(ctrl, cfg, form)` 初始化单环，配置被复制，支持位置式或增量式形式。
- `DEV_MotorPID_InitCascade(ctrl, outer, inner, inner_meas)` 初始化双环，两环均采用位置式。
- 串级中外环输出成为内环目标，两环使用同一个 `dt_s`；内环测量指针不可为 NULL。
- 初始化返回 false 表示空参数或底层 PID 修正了非法配置，应检查参数后再使用。
- `DEV_MotorPID_AsDJI` 返回 DJI 控制器接口，传给电机 Attach 或 SetFeedforward。
- `DEV_MotorPID_AsDM` 返回达妙控制器接口，传给电机 Init 或 SetFeedforward。
- 适配接口引用同一实例内的状态；不能将两个类型的接口强制转换替代这些函数。

## 调参与观测

- `DEV_MotorPID_Outer` 返回单环或串级外环，可使用 `UTIL_PID` 接口调参和复位。
- `DEV_MotorPID_Inner` 返回内环，仅串级模式有意义。
- `DEV_MotorPID_GetInnerTarget` 返回最近外环输出，单环模式为 0。
- 外环输出限幅必须使用内环目标单位，例如角度外环控制转速内环时使用 rpm。
- 内环输出限幅使用最终驱动命令单位：DJI 为 ESC 原生单位，达妙为 N·m。

## 生命周期与并发

- 实例由调用者分配，无动态内存；PID 配置复制后不必保留原配置对象。
- 实例必须长于电机对适配接口的引用；`inner_meas` 必须长于控制器使用期。
- 一个实例只由一个上下文步进，通常为控制任务，不能在 CAN 中断同时执行。
- 调参及查询内部状态须与步进协调；内联访问函数要求非 NULL 实例。
