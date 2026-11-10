# STM32F4 FLASH 接口说明

把片内 Flash 的指定扇区区域映射为平台存储接口。
本目录为 STM32F4 参考后端，不参与当前 STM32H723 固件构建。
头文件：[impl_stm32_flash.h](impl_stm32_flash.h)。

## 入口

| 接口 | 说明 |
| --- | --- |
| `IMPL_STM32_FLASH_CreateCtx(first_sector, sector_count)` | 创建不透明上下文；无效配置或创建失败返回 NULL。 |
| `IMPL_STM32_FLASH_GetOps()` | 返回只读操作表，供板级装配绑定平台实例。 |
| `IMPL_STM32_FLASH_DestroyCtx(ctx)` | 结束上下文生命周期，允许 NULL；具体资源行为见下。 |

## 参数与使用

- 参数为起始扇区索引和连续扇区数，sector_count 至少为 1；区域必须位于固件镜像之外。
- 板级装配使用 GetOps 与 ctx 初始化平台实例，上层通过对应 PLAT 接口操作；HAL 句柄须持续有效。
- ops 的读写偏移以区域起点为基准，单位字节；写入前先擦除，并遵守 write_granularity。
- 上下文来自静态区域槽位池；区域重叠或槽位用尽返回 NULL。DestroyCtx 是空操作，不回收槽位或解除区域占用。
- 擦除可能阻塞取指和中断，须在初始化或明确的维护状态执行，不能放入电机控制周期。
- 1 MB F407 的扇区索引为 0..11、大小不等；参数扇区宏为 11，具体布局仍须核对链接映射。
