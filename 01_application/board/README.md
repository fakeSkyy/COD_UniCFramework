# Board 板级外设装配说明

`board` 将 STM32H7 后端绑定到平台层接口，向应用提供不含 HAL 类型的 `Board_*` 接口。
应用通过 `board.h` 获取实例，通过 `plat_*.h` 使用外设。引脚、时钟、中断和 DMA 的硬件配置仍由 CubeMX 负责。

## 文件职责

| 文件 | 职责 | 何时修改 |
| --- | --- | --- |
| [board_peripherals.def](board_peripherals.def) | 固定外设清单，按顺序声明实例和配置 | 新增、删除实例或调整硬件绑定 |
| [board.h](board.h) | 初始化、失败查询、自动生成的访问器及 CAN 创建接口 | 修改公共契约或增加 CAN 总线选择项 |
| [board_stm32h7.c](board_stm32h7.c) | 配置类型、后端绑定函数和初始化实现 | 新增外设类型或调整板级适配 |
| [board_peripherals_clangd.h](board_peripherals_clangd.h) | 为独立编辑 `.def` 提供 clangd 上下文 | 调整编辑器支持，不参与固件构建 |

## 新增一个外设实例

1. 在 CubeMX 中配置硬件，确认句柄、引脚和通道存在且未被其他实例占用。
2. 在 `board_peripherals.def` 添加对应类型的记录。
3. 在 `Board_Init()` 成功后，通过自动生成的 `Board_*()` 访问器取得实例。

例如，为已配置且空闲的 TIM12 通道 4 添加 PWM：

```c
BOARD_DEVICE(PWM, extra_pwm, ExtraPWM, init_pwm,
             .handle = &htim12, .channel = TIM_CHANNEL_4)
```

该记录自动生成配置、静态实例、初始化调用及 `Board_ExtraPWM()`，无需再修改 `board.h` 或 `Board_Init()`。
应用使用示例：

```c
#include "board.h"
#include "plat_pwm.h"

/* 在 Board_Init() 成功后获取，随后交给需要 PWM 的设备驱动。 */
PWM_Instance_s* pwm = Board_ExtraPWM();
```

## 清单书写规则

```c
BOARD_DEVICE(Class, storage_name, Getter, binding_function, config_members...)
```

| 参数 | 规则 |
| --- | --- |
| `Class` | 使用下表中的类型名称，区分大小写，尤其是 `Flash` |
| `storage_name` | 唯一 C 标识符，建议小写下划线；初始化失败时返回此名称 |
| `Getter` | 唯一访问器后缀；`ExtraPWM` 生成 `Board_ExtraPWM()` |
| `binding_function` | 使用该类型对应的 `init_*` 函数 |
| `config_members...` | C 指定成员初始化语法，如 `.handle = &htim12`，成员之间用逗号分隔 |

清单是 C 的 X-macro 文件，并非独立配置语言。每条调用末尾不写分号，记录之间不加逗号。
配置需满足静态初始化要求；DWT 保存 `SystemCoreClock` 的地址，在初始化时读取时钟值。
文件中只放清单记录和注释，不添加普通声明、`#include`、头文件保护宏或 `#pragma once`。
同一清单会展开三次，分别生成公开声明、私有配置与实例、初始化调用。

## 支持的外设

| 类型 | 绑定函数 | 配置字段 |
| --- | --- | --- |
| ADC | `init_adc` | `handle`, `channel` |
| GPIO | `init_gpio` | `port`, `pin` |
| IIC | `init_iic` | `handle`, `dev_addr`, `mode` |
| CAN | `init_can` | `bus`, `tx_id`, `rx_id_first`, `rx_id_last` |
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

启动顺序为：CubeMX `MX_*_Init()` 完成、`Board_Init()`、`App_StartTasks()`。
`Board_Init()` 只能在单线程启动阶段调用，不支持并发或中断调用。

- 清单顺序即初始化顺序，依赖的实例应排在前面。
- 首次调用执行 `CreateCtx -> GetOps -> PLAT_*_Init`，任一失败立即停止。
- `Board_FailedDevice()` 返回第一个失败实例的 `storage_name`；尚未失败时返回 `NULL`。
- 未初始化或初始化失败的访问器返回 `NULL`；失败前已成功的实例仍可获取。应将整体初始化失败视为致命错误，避免继续启动依赖外设的任务。
- 首次成功或失败结果都会缓存，重复调用不会重新创建实例。失败后需要修正问题并复位。
- 平台实例使用静态存储，后端 context 仍在创建时分配并保留至复位；不生成销毁或失败回滚流程。

## CAN 节点的两种方式

固定节点可在清单中使用 `BOARD_DEVICE(CAN, ...)`，由 `Board_Init()` 绑定；
由应用决定数量和 ID 的节点使用 `Board_CANCreate(&config)`，现有底盘采用此方式。
两者共享配置验证和后端 context 创建逻辑。

所有 ID 均为标准 11 位 ID。`rx_id_first == rx_id_last` 表示单 ID，递增端点表示包含两端的范围；
同一总线的接收 ID 不得被固定节点或应用节点重复占用。
两种方式均不自动启动节点：检查返回值、通过 `PLAT_CAN_OnReceive` 注册回调，再调用 `PLAT_CAN_Start` 并检查启动结果。

## 编辑器支持

以仓库根目录打开 VS Code，并运行一次 `./build.sh` 生成编译数据库。
[工作区设置](../../.vscode/settings.json) 将清单识别为 C；
[代码模板](../../.vscode/board-peripherals.code-snippets) 提供 `board-adc`、`board-gpio`、`board-iic`、`board-can`、`board-dwt`、`board-spi`、`board-uart`、`board-pwm`、`board-flash`。
输入前缀后按 Tab 插入并逐项填写，也可通过 Ctrl+Space 选择模板。模板默认值需按实际硬件调整。

[.clangd](../../.clangd) 仅在独立解析生产清单时强制包含 `board_peripherals_clangd.h`。
该文件引入真实板级实现并提供检查用宏，支持悬停、跳转及配置字段、绑定类型诊断。
宏参数补全受解析和索引状态影响，可优先使用模板填写。

该辅助头文件可以移除，但必须同时移除 `.clangd` 中匹配生产清单的配置段。
移除不影响固件、高亮和模板，但独立打开 `.def` 时可能因缺少宏上下文而报错。
不要在固件源码中包含该辅助文件，也不要将其添加到构建目标。

## 扩展与验证

新增已有类型的实例只修改清单；新增外设类型则需在 `board_stm32h7.c` 中补配置类型、后端头文件和绑定函数，
按需更新 [固件源文件清单](../../cmake/Framework.cmake) 并添加绑定测试。
换 MCU 时应提供对应的板级实现，构建中只选择一个组合根。
测试或板型变体可通过 `BOARD_PERIPHERALS_FILE` 替换清单，但所有使用 `board.h` 的编译单元必须选择同一份清单。

在仓库根目录执行：

```sh
./build.sh
./tests/run_tests.sh /tmp/COD_UniCFramework-build-host
./tests/run_quality.sh
clangd --check=01_application/board/board_peripherals.def --compile-commands-dir=build
```

`test_board_stm32h7` 验证默认初始化和 CAN 创建，`test_board_extension` 验证追加声明，
`test_board_all_peripherals` 验证新增类型及失败路径，`integration_board_platform` 验证真实平台层绑定和回调路由。
主机测试和交叉编译不能代替实板的引脚、时序、中断及 DMA 验证。
