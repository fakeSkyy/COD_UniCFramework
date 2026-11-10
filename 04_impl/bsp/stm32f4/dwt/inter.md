# STM32F4 DWT 接口说明

封装 Cortex-M 周期计数器，提供周期、微秒时间及忙等延时。
本目录为 STM32F4 参考后端，不参与当前 STM32H723 固件构建。
头文件：[impl_stm32_dwt.h](impl_stm32_dwt.h)。

## 入口

| 接口 | 说明 |
| --- | --- |
| `IMPL_STM32_DWT_CreateCtx(cpu_freq_hz)` | 创建不透明上下文；无效配置或创建失败返回 NULL。 |
| `IMPL_STM32_DWT_GetOps()` | 返回只读操作表，供板级装配绑定平台实例。 |
| `IMPL_STM32_DWT_DestroyCtx(ctx)` | 结束上下文生命周期，允许 NULL；具体资源行为见下。 |

## 参数与使用

- CPU 时钟单位 Hz，必须为非零且为 1 MHz 的整数倍，不能误传总线时钟。
- 板级装配使用 GetOps 与 ctx 初始化平台实例，上层通过对应 PLAT 接口操作；HAL 句柄须持续有效。
- 上下文为文件内静态单例，CreateCtx 再次调用会重置所有使用者的时间轴；板级初始化调用一次。
- DestroyCtx 是空操作，NULL 可传；不停止计数器。
- 64 位时间依靠软件累计回绕，每个 32 位计数回绕周期内至少调用一次 get_cycle64 或 get_us；只读 get_cycle 不会维护扩展时间。delay_us 是忙等。
