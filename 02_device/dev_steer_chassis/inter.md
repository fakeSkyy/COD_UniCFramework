# dev_steer_chassis 接口说明

四舵轮底盘的正逆运动学求解器，不持有电机或总线实例。
公开头文件：[dev_steer_chassis.h](dev_steer_chassis.h)。

## 几何与单位

- 轮组数组固定按 `DEV_STEER_LF`、`DEV_STEER_LB`、`DEV_STEER_RB`、`DEV_STEER_RF` 排列。
- 车体坐标 +x 向右、+y 向前，从上往下看 +vw 为逆时针。
- 平移速度为 mm/s，角速度为 rad/s，几何尺寸为 mm，舵向角为 deg，驱动转速为 rpm。
- `drive_gear_ratio` 表示电机转数/轮子转数，轮周长与减速比必须符合实际机构。

## 主要接口

- `DEV_SteerChassis_Create` 复制机械配置和每轮零偏，参数非法或分配失败返回 NULL。
- `zero_offset` 是各舵向电机指向正前方时的角度，可为 NULL 表示全零。
- `DEV_SteerChassis_Solve` 根据车体速度和当前舵角输出四轮目标角度及驱动转速。
- 求解会选较短转向路径；超过 90° 时翻转轮向并反转驱动速度。
- 零速度命令保持当前舵角并将驱动转速置零；输出角度已包括零偏，可交给位置控制器。
- `DEV_SteerChassis_Estimate` 从四轮当前舵角和驱动转速反推车体速度。
- `DEV_SteerChassis_GetSteerError` 返回当前舵角相对最后一次求解目标的最大绝对误差。
- `DEV_SteerChassis_IsAligned` 按 `tol_deg` 判断所有轮组是否到位，可供应用决定何时驱动。
- `DEV_SteerChassis_RotateTwist` 按坐标系夹角转换速度命令，输入和输出允许为同一对象。

## 调用约束

- 反馈和输出数组均需容纳 4 个元素，反馈舵角采用电机自身坐标系。
- 先 Solve 更新目标，再用误差或对齐接口评估；它们不会替调用者等待电机运动。
- 实例包含上次目标状态，应由同一上下文串行调用；反馈采集和电机命令由应用负责。
- Create 使用动态存储，公开 API 没有销毁函数，适合启动创建后持续持有。
