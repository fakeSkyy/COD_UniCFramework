# STM32F4 IIC 接口说明

为 I2C 总线上的一个从设备提供阻塞、异步及多段传输。
本目录为 STM32F4 参考后端，不参与当前 STM32H723 固件构建。
头文件：[impl_stm32_iic.h](impl_stm32_iic.h)。

## 入口

| 接口 | 说明 |
| --- | --- |
| `IMPL_STM32_IIC_CreateCtx(hi2c, dev_addr, mode)` | 创建不透明上下文；无效配置或创建失败返回 NULL。 |
| `IMPL_STM32_IIC_GetOps()` | 返回只读操作表，供板级装配绑定平台实例。 |
| `IMPL_STM32_IIC_DestroyCtx(ctx)` | 结束上下文生命周期，允许 NULL；具体资源行为见下。 |

## 参数与使用

- `dev_addr` 是未左移的 7 位地址，如 0x68；`mode` 选择异步传输使用 IT 或 DMA。
- 板级装配使用 GetOps 与 ctx 初始化平台实例，上层通过对应 PLAT 接口操作；HAL 句柄须持续有效。
- 同一外设上的设备共享仲裁记录，总线忙时调用可能失败；检查返回值。
- 序列描述与异步缓冲区须持续有效至完成或错误回调；回调在中断上下文执行。
- DestroyCtx 只释放设备上下文，保留共享总线记录；销毁前确保无在途传输和回调。
