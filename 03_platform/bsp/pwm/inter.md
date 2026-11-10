# PWM 接口说明

提供 PWM 输出启停、占空比及频率设置，实例缓存最近一次百分比占空比。
公开头文件：[plat_pwm.h](plat_pwm.h)。

## 构建与状态

- `PWM_Instance_s` 保存 ops、ctx、`duty_percent` 与 `running`。
- `PLAT_PWM_Init(inst, ops, ctx)` 初始化调用方存储，初始缓存占空比 0%、running 为 false。
- `PLAT_PWM_Create(ops, ctx)` 分配实例，失败 NULL；Init 返回 bool。
- 两者仅对定义 `PLAT_ALLOW_CONSTRUCTION` 的组合根可见；没有公开 Destroy 接口。
- 实例、ops、ctx 必须持续有效；固定输出优先静态初始化。

## 输出接口

- `PLAT_PWM_Start(pwm)` 启用输出，返回 bool；已运行时直接返回 true。
- `PLAT_PWM_Stop(pwm)` 关闭输出，重复停止无操作。
- `PLAT_PWM_IsRunning(pwm)` 返回平台缓存的运行状态。
- `PLAT_PWM_SetDuty(pwm, duty)` 设置原始比较计数，限制到 `[0, period]`。
- `PLAT_PWM_SetDutyPercent(pwm, percent)` 设置百分比并缓存，有限越界值限制到 `[0, 100]`。
- `PLAT_PWM_SetFrequency(pwm, freq_hz)` 设置 Hz 频率，后端拒绝时 false；成功后按缓存百分比重算比较值。
- `PLAT_PWM_SetFreqAndDuty(pwm, freq_hz, percent)` 同时设置频率和百分比，返回 bool。

## 使用约束

- 原始 SetDuty 不更新百分比缓存，之后改频率会恢复最近一次百分比调用对应的占空比。
- 传入有效有限的百分比数值；接口不负责处理 NaN 等特殊值。
- 热路径不检查实例 NULL；必须先成功构建并完成后端硬件配置。
- 平台不加锁；启停、频率、占空比由同一控制方协调，避免缓存和硬件状态交错。
- 共用定时器通道的频率耦合由后端硬件决定，组合根应管理共享资源。
