# STM32F4 GPIO 接口说明

将一个 GPIO 端口和引脚封装为平台数字输入输出。
本目录为 STM32F4 参考后端，不参与当前 STM32H723 固件构建。
头文件：[impl_stm32_gpio.h](impl_stm32_gpio.h)。

## 入口

| 接口 | 说明 |
| --- | --- |
| `IMPL_STM32_GPIO_CreateCtx(port, pin)` | 创建不透明上下文；无效配置或创建失败返回 NULL。 |
| `IMPL_STM32_GPIO_GetOps()` | 返回只读操作表，供板级装配绑定平台实例。 |
| `IMPL_STM32_GPIO_DestroyCtx(ctx)` | 结束上下文生命周期，允许 NULL；具体资源行为见下。 |

## 参数与使用

- `port` 如 GPIOA；`pin` 为 GPIO_PIN_* 位掩码，不是引脚序号。
- 板级装配使用 GetOps 与 ctx 初始化平台实例，上层通过对应 PLAT 接口操作；HAL 句柄须持续有效。
- 引脚模式、上下拉和时钟由板级/CubeMX 预先配置；CreateCtx 不替代硬件初始化。
- ops 提供 set、reset、toggle、write、read；write 的零表示低电平，非零表示高电平。
- DestroyCtx 释放上下文，不恢复引脚模式；释放前停止所有使用者访问。
