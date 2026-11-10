# ADC 接口说明

提供厂商无关的单次采样、中断采样和 DMA 连续采样。
公开头文件：[plat_adc.h](plat_adc.h)。

## 类型与构建

- `ADC_Instance_s` 保存后端 ops、ctx 和用户回调；ctx 由后端管理。
- `PLAT_ADC_Init(inst, ops, ctx)` 初始化调用方存储，成功返回 true，空参数返回 false。
- `PLAT_ADC_Create(ops, ctx)` 分配实例，失败返回 NULL。
- 两个构建接口仅在定义 `PLAT_ALLOW_CONSTRUCTION` 时可见，由 board 组合根调用。
- 实例、ops、ctx 必须覆盖全部使用期；没有公开 Destroy 接口，固定外设优先静态初始化。

## 采样接口

- `PLAT_ADC_Read(adc, timeout, out)` 阻塞读取原始码；成功 true，失败不修改输出。
- `PLAT_ADC_ReadVoltage(adc, timeout, vref_mv, resolution_bits, out_mv)` 返回毫伏；位宽为 1..16，必须匹配硬件配置。
- `timeout` 的单位由后端决定，通常为毫秒；电压按 `raw * vref_mv / (2^bits - 1)` 整数换算。
- `PLAT_ADC_OnComplete(adc, cb)` 设置 `PLAT_ADC_Callback`，NULL 清除；先注册再 `PLAT_ADC_StartIT(adc)`。
- `PLAT_ADC_StartIT` 返回启动结果；`PLAT_ADC_StopIT(adc)` 停止中断采样。
- `PLAT_ADC_OnBuffer(adc, full, half)` 设置 `PLAT_ADC_BufCallback`，允许任一回调为 NULL。
- `PLAT_ADC_StartDMA(adc, buf, len)` 启动 DMA，返回 bool；`len` 是 uint16_t 样本数，不是字节数。
- `PLAT_ADC_StopDMA(adc)` 停止 DMA；缓冲在停止前必须有效。

## 缓冲与并发

- DMA 缓冲按 [plat_dma_buf.h](../dma_buf/plat_dma_buf.h) 声明并放入 DMA 可达内存。
- 循环 DMA 的 half 回调表示 `[0, len/2)` 可处理，full 表示 `[len/2, len)`；回调参数仍为完整缓冲和长度。
- 回调运行于中断上下文，应短小、不可阻塞；先配置回调再启动传输。
- 平台不为实例增加互斥；调用方协调采样模式切换，停止前不要释放存储。
