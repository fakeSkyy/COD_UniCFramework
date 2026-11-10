# STM32H7 SPI 接口说明

封装 SPI 从设备及片选，多个从设备共享同一外设的总线仲裁。
本目录为当前 STM32H7 固件的具体后端。
头文件：[impl_stm32_spi.h](impl_stm32_spi.h)。

## 入口

| 接口 | 说明 |
| --- | --- |
| `IMPL_STM32_SPI_CreateCtx(hspi, cs_port, cs_pin, mode)` | 创建不透明上下文；无效配置或创建失败返回 NULL。 |
| `IMPL_STM32_SPI_GetOps()` | 返回只读操作表，供板级装配绑定平台实例。 |
| `IMPL_STM32_SPI_DestroyCtx(ctx)` | 结束上下文生命周期，允许 NULL；具体资源行为见下。 |

## 参数与使用

- `cs_pin` 为 GPIO 位掩码，`mode` 选择异步 IT/DMA；波特率、CPOL/CPHA 由 CubeMX 配置。
- 板级装配使用 GetOps 与 ctx 初始化平台实例，上层通过对应 PLAT 接口操作；HAL 句柄须持续有效。
- 创建后片选置高；ops 提供阻塞/异步收发、忙状态与手动片选保持。
- cs_assert 成功后同时持有总线，必须配对 cs_deassert；同一设备的操作也须串行。
- 异步缓冲区保留至完成/错误回调；销毁前结束传输并释放片选，总线共享记录不会随上下文销毁。
- H7 支持 cs_port 为 NULL 的无片选设备，此时忽略 cs_pin；适用于独占总线的 LED 等目标。
