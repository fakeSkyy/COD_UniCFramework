# RL 推理后端与 Cube.AI

UniC 提供通用推理管线、观测构建、动作解码和可选的 Cube.AI 后端。默认固件没有 RL 任务，
不会采集模型输入或把动作发送给电机。接入新模型时，先验证生成文件和运行库能否链接，再检查策略的输入输出约定。

## 文件与职责

| 要做的事 | 入口 |
| --- | --- |
| 管理状态、切换策略、撤销动作 | [util_rl_pipeline.h](../../06_utils/util_rl/util_rl_pipeline.h) 和 [实现](../../06_utils/util_rl/util_rl_pipeline.c) |
| 拼接观测、映射动作通道 | [util_rl_io.h](../../06_utils/util_rl/util_rl_io.h) 和 [实现](../../06_utils/util_rl/util_rl_io.c) |
| 管理 Cube.AI 网络句柄、激活区和张量缓冲区 | [impl_cube_ai.c](../../04_impl/ai/cube_ai/impl_cube_ai.c) |
| 配置生成模型、ST 运行库和符号 | [CubeAI.cmake](../../cmake/CubeAI.cmake) 和 [绑定模板](../../04_impl/ai/cube_ai/model_binding.h.in) |

`UTIL_Model_s` 描述模型接口和张量元数据。`UTIL_RL_Policy_s` 将模型与一套
`UTIL_RL_Codec_s` 配对。两个策略可以共享同一个模型并使用不同的编解码规则。
`UTIL_RL_Pipeline_s` 保存当前策略、待切换策略、状态和动作历史。

## 新增模型

1. 在外部目录放入 Cube.AI Legacy C 生成的完整文件集。以 `rl_policy` 为例，保留
   `rl_policy.c/.h`、`rl_policy_data.c/.h` 以及它们引用的配置和参数文件。
   构建脚本会自动加入存在的 `rl_policy_data_params.c`。
2. 准备对应的 ST 运行库目录，包含 `Inc/ai_platform.h` 和 `Lib/` 下适配目标 CPU、浮点 ABI
   和生成器版本的静态库。默认库名为 `NetworkRuntime1020_CM7_GCC.a`，可通过
   `CUBE_AI_RUNTIME_LIBRARY` 指定其他文件名。
3. 将模型的 C 符号前缀传入 `CUBE_AI_MODEL`。同一目录的多个模型可写为
   `-DCUBE_AI_MODEL="walk;stand"`。每个模型有独立的静态句柄和激活区。
4. CMake 在构建目录生成 `cube_ai/<name>/model_binding.h` 和
   `cube_ai/<name>/include/<name>_model.h`。调用方只需包含后者即可引用
   `const UTIL_Model_s <name>_model`。重新配置会覆盖生成文件。

### 验证模型链接

在 UniC 仓库根目录执行。以下示例假定同级目录有 `wheelleg`，用新的构建目录隔离 CMake 缓存。

```bash
mkdir -p ../codex_area/COD_UniCFramework
out=$(mktemp -d "$PWD/../codex_area/COD_UniCFramework/rl-check-XXXXXX")
cmake -S . -B "$out/model" \
  -DCMAKE_TOOLCHAIN_FILE=05_vender/stm32cubemx/cmake/gcc-arm-none-eabi.cmake \
  -DCUBE_AI_MODEL=rl_policy \
  -DCUBE_AI_MODEL_DIR="$PWD/../wheelleg/X-CUBE-AI/App" \
  -DCUBE_AI_RUNTIME_DIR="$PWD/../wheelleg/Middlewares/ST/AI" \
  -DCMAKE_EXE_LINKER_FLAGS_RELWITHDEBINFO=-Wl,-u,rl_policy_model,-u,UTIL_RL_Step,-u,UTIL_RL_BuildObservation,-u,UTIL_RL_DecodeActions
./build.sh "$out/model"
arm-none-eabi-nm "$out/model/COD_UniFramework_H7.elf" | grep -E ' (rl_policy_model|ai_rl_policy_run|UTIL_RL_Step|UTIL_RL_BuildObservation|UTIL_RL_DecodeActions)$'
```

默认构建类型是 `RelWithDebInfo`。上面的 `-u` 参数仅用于链接验证，强制保留尚无调用者的符号。
换模型时同步修改描述符名和检查命令。正常构建可省略最后一个 CMake 参数，链接器会移除未使用的代码。
默认 `CUBE_AI_MODEL` 为空，不需要 ST AI 运行库。

输出应包含上述五个符号。这项检查能验证模型、运行库和管线进入 ELF。推理数值、耗时和任务栈余量需要另行测量。

## 观测和动作

以 `wheelleg` 当前生成的 `rl_policy` 为例，输入为 35 个 float32，输出为 6 个 float32。
对应的张量长度分别是 140 和 24 **字节**。其他模型应读取各自的 `model->info`。

- `UTIL_RL_BuildObservation()` 按字段顺序拼接数据。每个字段先减偏置、乘方向，再按需限幅，
  最后乘缩放系数。来源可以是信号索引、`UTIL_RL_PREVIOUS_ACTION` 或 `UTIL_RL_ZEROS`。
- `UTIL_RL_DecodeActions()` 按通道索引取值，执行缩放和偏移。省略通道表时要求输入输出等长。
  越界或结果非有限时返回 `false`，调用方应丢弃这次结果。
- 两个工具函数的长度按 float 元素计。张量的 `bytes` 和解码后动作的 `action_bytes` 按字节计。
  原始模型输出与解码后的动作长度可以不同。
- 编解码器负责输入和输出的顺序、类型、单位与缓冲区。管线检查张量数量和字节数。
  Cube.AI 直接使用外部缓冲区时还会检查对齐，要求见 `external_buffer_alignment`。

## 状态与切换

将管线零初始化，设置 `active`、`history`、`scratch` 和 `action_bytes`。两个动作缓冲区
须互不重叠、按动作类型对齐，且各自至少有 `action_bytes` 字节。策略、编解码器和缓冲区
在管线引用期间必须保持有效。

| 状态 | 行为与转换 |
| --- | --- |
| `UTIL_RL_INIT` | 调用 `UTIL_RL_Init()` 初始化待选或默认模型。成功进入 STOP，失败进入 EMERGENCY。 |
| `UTIL_RL_STOP` | 拒绝观测。调用 `UTIL_RL_SetRunning(p, true)` 进入 RUNNING。 |
| `UTIL_RL_RUNNING` | `UTIL_RL_Step()` 同步编码、推理、解码并提交动作。普通停止会清除历史并撤销输出。 |
| `UTIL_RL_EMERGENCY` | 拒绝观测和切换请求。显式调用 `UTIL_RL_ResetEmergency()` 回到 INIT，再初始化并启用。 |

`UTIL_RL_RequestPolicy(p, next)` 返回 `true` 表示已接受请求。初始化时优先采用待选策略。
运行中切换时，下一次 Step 会重置历史，模型变化时还会初始化新模型。该步成功后
`UTIL_RL_ActivePolicy(p)` 才返回新策略。普通停止保留待选请求，急停清除请求。
模型切换不会自动释放旧模型，所有使用者停止后才可调用其可选的 `deinit`。

同一管线的 Init 和 Step 由一个执行者串行调用，共享模型也要串行访问。并发控制时同时提供
`lock` 和 `unlock`。可选的 `publish` 在锁内执行，回调应复制动作并避免重入。

**急停边界**　`UTIL_RL_EmergencyStop()` 使本轮结果失效，清除历史，并通过已配置的
`publish(NULL)` 通知接收端撤销动作。已经开始的同步推理可能继续执行，返回值会被丢弃。
外部动作队列由接收端清空。芯片异常时的 [Board_FaultStop()](fault-handling.md) 是独立路径。

## 主机回归

以下测试使用模拟模型，不需要模型文件、ST 运行库或开发板。在 UniC 根目录执行。

```bash
mkdir -p ../codex_area/COD_UniCFramework
host=$(mktemp -d "$PWD/../codex_area/COD_UniCFramework/rl-host-XXXXXX")
cmake -S tests -B "$host"
cmake --build "$host" --target test_util_rl_pipeline test_util_rl_io test_impl_cube_ai
ctest --test-dir "$host" -R '^(test_util_rl_pipeline|test_util_rl_io|test_impl_cube_ai)$' --output-on-failure
```

[管线测试](../../tests/unit/utils/suites/test_util_rl_pipeline.c) 覆盖策略切换和推理中急停，
[I/O 测试](../../tests/unit/utils/suites/test_util_rl_io.c) 覆盖字段映射和非法输入，
[适配器测试](../../tests/impl/ai/cube_ai/test_impl_cube_ai.c) 覆盖初始化重试和内外部缓冲区。
