# STM32F4 PWM 接口说明

将定时器输出通道绑定到平台 PWM 接口。
本目录为 STM32F4 参考后端，不参与当前 STM32H723 固件构建。
头文件：[impl_stm32_pwm.h](impl_stm32_pwm.h)。

## 入口

| 接口 | 说明 |
| --- | --- |
| `IMPL_STM32_PWM_CreateCtx(htim, channel)` | 创建不透明上下文；无效配置或创建失败返回 NULL。 |
| `IMPL_STM32_PWM_GetOps()` | 返回只读操作表，供板级装配绑定平台实例。 |
| `IMPL_STM32_PWM_DestroyCtx(ctx)` | 结束上下文生命周期，允许 NULL；具体资源行为见下。 |

## 参数与使用

- `htim` 为 HAL 定时器句柄，`channel` 使用 TIM_CHANNEL_1 至 TIM_CHANNEL_4 宏。
- 板级装配使用 GetOps 与 ctx 初始化平台实例，上层通过对应 PLAT 接口操作；HAL 句柄须持续有效。
- 输出模式、GPIO 复用和初始 PSC/ARR 由 CubeMX 配置；后端自行推导定时器时钟。
- ops 提供启动、停止、比较值和频率设置；频率单位 Hz，比较值为 CCR 计数。
- 同一定时器的通道共享周期，修改频率会影响其他通道；DestroyCtx 释放上下文，需先停止使用。
