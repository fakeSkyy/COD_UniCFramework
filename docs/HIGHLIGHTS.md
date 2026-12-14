# COD_UniCFramework 亮点

STM32H723 机器人固件框架。核心目标是让**换芯片、换 RTOS、换外设**都不必碰应用代码。

可从 [板级外设](build/board-peripherals.md)、[故障处理](build/fault-handling.md) 和
[RL 推理后端](build/rl-backend.md) 进入对应的构建与验证说明。

## 1. 硬件依赖集中在 Board

应用层中，[board_stm32h7.c](../01_application/board/board_stm32h7.c) 绑定平台实例和 STM32 后端。
[board_fault_stm32h7.c](../01_application/board/board_fault_stm32h7.c) 独立实现
`Board_FaultStop()`，在资源表尚未发布时也能执行。业务任务通过启动参数取得外设。

```bash
rg -l 'impl_stm32_' -g '*.c' 01_application 02_device
rg -n 'Board_GetResources\(' 01_application/tasks
```

## 2. 各层职责

| 目录 | 职责 |
| --- | --- |
| `01_application` | 板级装配、资源分配和任务 |
| `02_device` | BMI088、DJI/DM 电机、WS2812 等设备驱动 |
| `03_platform` | 中立的外设和 RTOS 接口 |
| `04_impl` | 共享契约、芯片与 RTOS 后端、可选 Cube.AI 适配器 |
| `05_vender` | CubeMX 生成代码和第三方依赖 |
| `06_utils` | 数学算法、RL 推理管线及通用服务 |

依赖方向和例外见 [分层规范](rules/structure.md)。

## 3. ops 契约：平台层与后端通过函数表解耦

`04_impl/common/` 下的外设契约头定义每类外设的 vtable。例如 SPI：

```c
typedef struct
{
    bool (*transmit)(void* ctx, const uint8_t* tx, uint16_t len, uint32_t timeout);
    bool (*transmit_receive_async)(void* ctx, const uint8_t* tx, uint8_t* rx, uint16_t len);
    bool (*cs_assert)(void* ctx);      /* 声明总线归属，多传输事务才能原子 */
    void (*cs_deassert)(void* ctx);
    bool (*is_busy)(void* ctx);
    ...
} SPI_Ops_s;
```

契约头**同时是文档**：每个函数指针旁写清了返回 false 的确切含义、谁负责片选、并发时的行为。写新后端时照着实现即可，不必读现有后端的代码。

平台类共 14 个：

```
bsp:  adc can dma_buf dwt flash gpio iic pwm spi uart
rtos: memory mutex sem task
```

---

## 4. 两个芯片后端共享平台接口

```bash
$ diff <(ls 04_impl/bsp/stm32h7) <(ls 04_impl/bsp/stm32f4)
(无差异)
```

两个芯片暴露完全相同的类集合，每个类的 `CreateCtx` / `GetOps` / `DestroyCtx` 三件套同名同形。

**对称的是签名，不是实现**，而且这正是这一层该做的事。CAN 的"一个节点认领一段 id"就是个例子：
FDCAN 有 `FDCAN_FILTER_RANGE`，H7 后端一个滤波元件覆盖整段；bxCAN 根本没有精确范围滤波器，而
`0x201..0x204` 既不是 2 的幂长度也不对齐，用掩码会**多收**（最窄的掩码同时放进 `0x200..0x207`，
把 DJI 的控制 id 和三个 GM6020 的反馈一起收了），所以 F4 后端把整段展开成逐 id 的滤波槽和注册表
条目。调用方拿到的仍然是一个节点、一个回调、一次 teardown —— **差异被吸收在后端里，而不是泄漏
成两套 API**。每个后端的头文件都写了自己这么做的硬件理由。

换芯片时需要同时检查板级装配、故障停机、启动文件、链接脚本和后端选择。
当前构建在 [Framework.cmake](../cmake/Framework.cmake) 中选择 H7 实现。F4 目录保留作参考。

业务模块通过启动参数取得平台实例，芯片替换不会影响任务的接口。

---

## 5. 板级装配和任务分配

`board_stm32h7.c` 的 `bind_resources()` 按依赖顺序初始化静态实例。各类型的绑定函数负责
创建后端 context、取得 ops 并调用平台初始化函数。首个失败会中止装配并记录名称。
`Board_Init()` 缓存首次结果直至复位，只有完整成功才发布资源表。

`app_tasks.c` 读取一次资源表，再将必要的指针传给任务。例如，健康检查与 IMU 共用
`board->timebase`，遥测单独接收 `board->debug_uart`。底盘使用注入的总线调用 `PLAT_CAN_CreateNode()`，
总线选择留在启动入口。具体步骤见 [Board 说明](../01_application/board/README.md)，
硬件约束见 [外设说明](build/board-peripherals.md)。

---

## 6. 构造受编译期管控

所有 `PLAT_*_Init` / `PLAT_*_Create` 都藏在一道门后：

```c
#define PLAT_ALLOW_CONSTRUCTION   /* 应用层里只有组合根定义它 */
#include "board.h"
```

应用或驱动里误调构造函数是**编译错误**，不是 code review 意见。

准确地说，定义这个宏的有十个文件：`board_stm32h7.c`，以及九个 `03_platform/bsp/*/plat_*.c`
—— 后者是**构造函数自身所在的翻译单元**，给自己开门，头文件里就写了这个理由。门要挡住的是
应用层与设备层，那里确实只有组合根定义它，可以机械检查：

```bash
$ grep -rl "define PLAT_ALLOW_CONSTRUCTION" --include=*.c 01_application 02_device
01_application/board/board_stm32h7.c
```

总线结构体定义同样受构造宏保护。任务可持有 `const CAN_Bus_s*`，
通过平台接口创建逻辑节点，硬件句柄和绑定函数仅由 Board 维护。

---

## 7. 物理总线和逻辑节点

`Board_Init()` 发布静态的 `can1` 和 `can2`。物理总线由 Board 持有，初始化时不占用接收 ID。
[底盘](../01_application/chassis/app_chassis.c) 在任务创建前通过
`PLAT_CAN_CreateNode()` 申请发送节点和反馈节点。平台先检查 ID、分配存储，再调用后端绑定。
底盘注册反馈回调，先启动接收节点，再启动发送节点。周期控制循环复用已创建的节点。

固定外设的实例使用静态存储，后端 context 仍可在启动时分配。分配与所有权见
[平台接口说明](rules/ops-vtable.md)。

## 8. 启动入口分配资源，任务管理栈和周期

[App_StartTasks()](../01_application/tasks/app_tasks.c) 获取一次完整资源表，并按下表启动各模块。

| 模块 | 传入资源 | 失败处理 |
| --- | --- | --- |
| Indicator | 状态灯 SPI、蜂鸣器 PWM | 任务创建失败时中止启动 |
| Health | 与设备看门狗共用的 DWT | 任务创建失败时中止启动 |
| IMU | 两路 SPI、DWT、加热 PWM、参数 Flash | 传感器初始化失败时上报故障，任务创建失败时中止启动 |
| Telemetry | 调试 UART | 记录警告，继续启动 |
| Chassis | DWT、`board->can1` | 上报底盘故障，继续启动 |

具体任务负责栈、周期和循环体。优先级由启动入口统一分配。

---

## 9. 状态指示灯：图案是数据

一个 WS2812，多个子系统要用。做法不是每个子系统一个任务，而是它们上报**条件**，由指示器决定长什么样：

```c
static const indicator_pattern_s patterns[INDICATOR_CONDITION_COUNT] = {
    [INDICATOR_HEARTBEAT]   = {.g = 80, .flashes = 2, .name = "alive"},
    [INDICATOR_CAN_LOST]    = {.r = 80, .g = 40, .flashes = 3, .name = "CAN lost"},
    [INDICATOR_LOW_BATTERY] = {.r = 80, .g = 20, .flashes = 4, .name = "low battery"},
    [INDICATOR_FAULT]       = {.r = 80, .flashes = 0, .name = "fault"},
};
```

心跳**不是特例**，是同一张表里排名最低的一行。排名就是 enum 顺序，加一个条件 = 一个 enumerator + 一行 designated initializer，漏了会编译失败（表按 `INDICATOR_CONDITION_COUNT` 定长）。

所有图案共享 1 s 拍长，因为拍长是观察者形成预期的单位 —— 每个图案自带周期会让"灯停了"和"灯在显示更慢的东西"无法区分。

上报接口 ISR 安全、幂等、电平触发：

```c
App_Indicator_Set(INDICATOR_CAN_LOST, true);
App_Indicator_SetFault(3u);   /* 闪 3 下 */
```

---

## 10. 注释写的是"为什么"，不是"是什么"

全仓库 37717 行，其中**代码 15252 行，注释与空行 22465 行（59.6%）**。（2026/9/1 实测，
统计范围是 `01/02/03/04/06` 五层的 `.c` 与 `.h`。）

这个比例在别处会是坏味道，这里不是 —— 注释内容主要是**硬件事故记录**，也就是"改这一行之前必须知道的事"。例：

> **SPI2 预分频器必须是 32 而不是 8。** BMI088 上限 10 MHz，内核时钟 240 MHz，所以 32 给出 7.5 MHz，而 8 给出 24 MHz，超限 2.4 倍。
>
> 这个故障不像时钟问题：陀螺仪照样答对 `0x0F`，加速度计返回一个**稳定且合理**的 `0x23`（正确值 `0x1E`），重试结果一致，不像噪声。每次 SPI 调用都报成功，只有数据是错的。两个 die 的差别在于加速度计每次读多插一个 dummy byte，需要多一次总线翻转才能撑住。
>
> **所以"一个器件答对了"不能证明总线速率合法。**

同类记录还有：DMA1/DMA2 无法访问 DTCM（`.bss` 在那里）所以遥测只能用中断模式；CYCCNT 在 550 MHz 下每 7.8 s 回绕（F407 是 25.6 s）所以时间线重建必须更频繁地轮询；SPI6 的三个 CubeMX 参数（HSE 24 MHz、/4 预分频、Data Size 8）是承重的且都不会报错。

---

## 11. 构建：CubeMX 与手写部分结构性分离

根 `CMakeLists.txt` **include** vendor 的 CMake，而不是复制它的源文件列表：

```cmake
set(VENDOR_DIR ${CMAKE_CURRENT_SOURCE_DIR}/05_vender/stm32cubemx)
add_subdirectory(${VENDOR_DIR}/cmake/stm32cubemx)
```

在 CubeMX 里启用一个外设，构建自动跟上，这个文件不用动。之前的做法是根目录一个手写 Makefile 同时列出两边的源文件，而一次 Generate Code 静默替换了 vendor 那半、把框架源文件列表一起带走了 —— 这就是现在这个结构的由来。

构建守卫会区分三种失败原因并分别报告：链接脚本路径没被重定向、脚本文件不存在、配置时漏了 `-DCMAKE_TOOLCHAIN_FILE`（最后这条会导致 flags 为空，是最容易误诊的一个）。

查看 `./build.sh` 的链接摘要可以取得当前固件的 Flash 和 RAM 占用。
加入可选模型时，结合 [ELF 符号检查](build/rl-backend.md) 确认链接器保留了目标代码。

默认构建类型是 **RelWithDebInfo**(`-O2 -g`),2026-09-03 从 `Debug`(`-O0 -g3`)改过来 ——
`-O0` 对这个架构不是中性选择:平台层每次调用都是一次 vtable 转发,`-O0` 下编成 14 条指令带栈帧,
`-O2` 下是 7 条尾调用。text 从 176500 降到 106248,**省了 68.6 KB flash**。

没有选 `Release`(`-Os -g0`,text 91912)是因为 `-g0` 会破坏这个仓库真正依赖的调试方法
(`reset halt` 之后看栈回溯,见 `docs/debugging/tim2-timebase.md`)。保留 `-g` 只让 ELF 变大,
`.bin`/`.hex` 不含调试段,设备上不占空间。

三种类型都可用:`BUILD_TYPE=Debug ./build.sh` / `BUILD_TYPE=Release ./build.sh`。


---

## 12. 可在主机测试的算法与服务

`06_utils` 中的算法和服务可独立测试。依赖 RTOS 或 RTT 的服务使用相应的测试替身。

```
util_ahrs        姿态解算（四元数 + 陀螺零偏的卡尔曼滤波）
util_kf          通用卡尔曼，带新息门控和自动复位
util_lpf         一阶 / 二阶 biquad（TDF-II），带 Jury 稳定性判据
util_td          Han 跟踪微分器（ADRC 组件）
util_traj_limit  轨迹限制器（给定最大速度/加速度做运动学约束平滑）
util_seq         步骤序列器
util_msgbus      模块间消息总线
util_rl          RL 管线、观测构建和动作解码
util_pid / util_rls / util_maf / util_fast_math / util_crc / util_ringbuf /
util_registry / util_log / util_assert
```

`util_ahrs` 已在硬件上验证：把加速度计原始值独立解算出的姿态与滤波器输出对比，**roll/pitch 差 0.1° 以内**（-0.90° / -4.26° 对 -0.98° / -4.13°），异常计数器全为 0。

---

## 13. 可选 RL 推理后端

[util_rl](../06_utils/util_rl/) 用 `UTIL_RL_Policy_s` 将模型与编解码器配对。
`UTIL_RL_RequestPolicy()` 接受切换请求，`UTIL_RL_ActivePolicy()` 查询已经生效的策略。
默认固件没有推理任务。配置模型、核对链接结果和验证急停语义见
[RL 推理后端与 Cube.AI](build/rl-backend.md)。

## 已知边界

诚实记录，避免误导：

- **yaw 无界漂移**，实测约 3.8°/min。没有磁力计，没有任何东西观测绕重力轴的旋转，所以 yaw 是纯陀螺积分。roll/pitch 有重力做参考，不漂。
- **蜂鸣器 PB15 / TIM12_CH2 已确认**（2026/8/26，对着厂商例程 `CtrBoard-H7_BUZZER` 的 `.ioc`），并已在硬件上听到声音。仍然**推断**的是 IMU 在 SPI2、PC0/PC3 做片选 —— PC0/PC3 在 `.ioc` 里带 `ACCEL_CS`/`GYRO_CS` 标签，但选错的失败形式是设备超时，不指名任何东西。
- **STM32F4 后端未在硬件上回归**。代码对称、能编译，但当前只有 H7 板子。CAN 的范围认领在两个后端里**实现方式不同**（H7 用 FDCAN 的 `FDCAN_FILTER_RANGE` 一个元件覆盖整段；bxCAN 没有精确范围滤波器，F4 把整段展开成逐 id 的滤波槽和注册表条目），所以这一处 F4 的行为只被主机测试覆盖过。
- **底盘依赖四个 ESC id 连号**（`CHASSIS_FIRST_ESC_ID` 起，给出 `0x201..0x204` 这一段）。拨成 1/2/5/6 就需要更宽的范围（会放进本模块并不拥有的 id）或者一个轮子一个节点。**编译期没有任何东西能发现这件事**，硬件上的拨码就是契约；`chassis_init` 只能在运行时检查这一段是否连续并拒绝启动。
- **本仓库没有 `ref/` 目录**，git 历史里也从未有过。这份文档早先版本说重构前的旧代码树在那里，但那棵树从未提交进来 —— 别去找。真正存在的参考实现是 `04_impl/bsp/stm32f4/`（F407 后端，在树里、不参与构建）。
- **六个 `06_utils` 模块和五个 `02_device` 驱动不在链接产物里**（无调用者，被 `--gc-sections` 丢弃）：`util_crc`、`util_maf`、`util_msgbus`、`util_rls`、`util_td`、`util_traj_limit`；`dev_dm_motor`、`dev_motor_pid`、`dev_power_limit`、`dev_remote`、`dev_steer_chassis`。它们**只被主机测试执行过**，没有在目标上跑过。（2026/9/4 实测。比早先的清单短了三项：`app_chassis` 一个调用者就把 `dev_dji_motor`、平台 `can` 和 `util_registry` 一起带进了镜像 —— 所以这种清单是关于**当下调用图**的断言，要重测而不是沿用。）
