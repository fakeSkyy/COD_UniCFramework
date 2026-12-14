# Board 板级外设装配

CubeMX 配置硬件，Board 将后端的 ops 和 context 绑定到静态平台实例。
[app_tasks.c](../tasks/app_tasks.c) 在启动时调用一次 `Board_GetResources()`，
把需要的实例交给各模块。业务任务不包含 `board.h`，也不保存整张表。

| 模块 | 启动时注入 |
| --- | --- |
| Indicator | 状态灯 SPI、蜂鸣器 PWM |
| Health | 与设备看门狗共用的 DWT 时基 |
| IMU | 两路 SPI、DWT、加热 PWM、参数 Flash |
| Telemetry | 调试 UART |
| Chassis | DWT 和物理总线 `board->can1` |

## 如何修改

- 调整已有外设的接线时，在 CubeMX 配置硬件并修改 [board_stm32h7.c](board_stm32h7.c) 的 `bind_resources()`。
- 给已有任务换用另一个实例时，修改 [app_tasks.c](../tasks/app_tasks.c) 的实参。
- 增加固定外设时，先在 [board.h](board.h) 的 `Board_Resources_s` 增加平台指针字段。新增类型还需要前置声明。
  在 `bind_resources()` 中按依赖顺序绑定实例，最后从启动入口传给使用方。

例如，增加 `PWM_Instance_s* extra_pwm` 后，在 `bind_resources()` 返回成功前加入下列代码。
示例使用测试夹具的定时器和通道，实际接线需按板卡选择。

```c
static PWM_Instance_s extra_pwm;
if (!init_pwm(&extra_pwm, &(Board_PWM_Config_s) {.handle = &htim12, .channel = TIM_CHANNEL_4}))
{
    return "extra_pwm";
}
resources->extra_pwm = &extra_pwm;
```

## 支持的外设

| 类型 | 绑定函数 | 配置字段 |
| --- | --- | --- |
| ADC | `init_adc` | `handle`, `channel` |
| GPIO | `init_gpio` | `port`, `pin` |
| IIC | `init_iic` | `handle`, `dev_addr`, `mode` |
| CAN | `init_can` | `CAN_Bus_s` 提供硬件上下文，节点配置包含 `tx_id`, `rx_id_first`, `rx_id_last` |
| DWT | `init_dwt` | `core_clock_hz`，填写时钟变量地址 |
| SPI | `init_spi` | `handle`, `cs_port`, `cs_pin`, `mode` |
| UART | `init_uart` | `handle`, `mode` |
| PWM | `init_pwm` | `handle`, `channel` |
| Flash | `init_flash` | `first_sector`, `sector_count` |

- ADC 后端目前每个硬件 ADC 只允许一个实例，不支持通过多条记录实现多通道扫描。
- GPIO 保留 CubeMX 配置的引脚模式，不要重复注册 SPI 已占用的片选引脚。
- IIC 使用未左移的七位地址，例如 `0x68u`。当前板卡未配置 I2C 控制器，启用记录前需由 CubeMX 生成相应初始化代码和 `i2c.h`。
- SPI 无片选设备使用 `.cs_port = NULL, .cs_pin = 0u`。SPI、UART、IIC 的传输模式需使用各自的 `*_XFER_IT` 或 `*_XFER_DMA`，DMA 还需满足硬件及缓冲区可访问性要求。
- Flash 区域必须预留，避免与程序或其他存储用途重叠。

`dma_buf` 是内存辅助设施，不是可注册实例；RTOS 对象及设备驱动由所属模块创建。
完整硬件限制见 [外设与硬件说明](../../docs/build/board-peripherals.md)。

## 初始化与生命周期

单线程启动期间，CubeMX 完成初始化后调用 `Board_Init()`。第一次结果保留至复位。
任一绑定失败即停止，`Board_FailedDevice()` 返回首个失败名称。
初始化前或失败后，`Board_GetResources()` 返回 `NULL`，应用不能使用部分成功的实例。
成功后资源表只读，平台实例为静态存储，后端 context 仍在启动时分配，保留到复位。
实例各自的并发访问规则保持不变。

## CAN 节点

Board 提供静态只读总线 `can1`、`can2`，板级初始化期间不占用接收 ID。
`app_tasks.c` 调用 `App_Chassis_StartTask(PRIO_CHASSIS, board->timebase, board->can1)`。
底盘在启动时调用 `PLAT_CAN_CreateNode(can_bus, &config)`，负责节点 ID、回调和启动顺序。
如需切换总线，只需在启动入口将参数换为 `board->can2`。

所有 ID 均为标准 11 位 ID。`rx_id_first == rx_id_last` 表示单 ID，递增端点表示包含两端的范围；
同一总线的接收 ID 不得被固定节点或应用节点重复占用。
创建节点后检查返回值，通过 `PLAT_CAN_OnReceive` 注册回调，再调用 `PLAT_CAN_Start` 并检查启动结果。
