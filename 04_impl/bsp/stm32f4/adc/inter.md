# STM32F4 ADC 接口说明

将一个 ADC 规则组通道绑定到平台采样接口。
本目录为 STM32F4 参考后端，不参与当前 STM32H723 固件构建。
头文件：[impl_stm32_adc.h](impl_stm32_adc.h)。

## 入口

| 接口 | 说明 |
| --- | --- |
| `IMPL_STM32_ADC_CreateCtx(hadc, channel)` | 创建不透明上下文；无效配置或创建失败返回 NULL。 |
| `IMPL_STM32_ADC_GetOps()` | 返回只读操作表，供板级装配绑定平台实例。 |
| `IMPL_STM32_ADC_DestroyCtx(ctx)` | 结束上下文生命周期，允许 NULL；具体资源行为见下。 |

## 参数与使用

- `hadc` 为已配置的 HAL 句柄；`channel` 使用 ADC_CHANNEL_* 宏。
- 板级装配使用 GetOps 与 ctx 初始化平台实例，上层通过对应 PLAT 接口操作；HAL 句柄须持续有效。
- ops 提供阻塞采样、单次中断采样与 DMA 流式采样；不要并行混用采样模式。
- DMA 长度以 uint16_t 样本数计，缓冲区须在停止采样前保持有效；回调在中断上下文执行。
- 释放前停止采样并确保不再进入回调；DestroyCtx 只释放上下文，不负责撤销中断路由。
