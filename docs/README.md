# UniC 工程知识库

## 常用入口

| 目标 | 文档 |
| --- | --- |
| 了解工程和各层职责 | [项目目标](product.md)、[框架亮点](HIGHLIGHTS.md)、[目录与命名](rules/structure.md) |
| 添加或切换 RL 模型、检查推理后端 | [RL 推理后端与 Cube.AI](build/rl-backend.md) |
| 修改接线、分配外设、切换 CAN 总线 | [Board 资源表](../01_application/board/README.md)、[绑定与硬件约束](build/board-peripherals.md) |
| 开发平台接口和芯片后端 | [ops 与 context](rules/ops-vtable.md) |
| 检查异常记录和本地输出停机 | [故障诊断与停机](build/fault-handling.md) |
| 核对函数是否进入固件 | [链接产物检查](ai-memory/gc-sections-linkage-audit.md) |

## 目录

| 目录 | 内容 | 谁在维护 |
|---|---|---|
| [`rules/`](rules/) | 权威设计与命名规范。**改任何一层之前先读** | 人 + agent |
| [`ai-memory/`](ai-memory/) | 多个 AI agent 协同维护的项目记忆 —— 代码里看不见的事实 | agent |
| [`build/`](build/) | 板级绑定、异常处理、RL 模型与构建验证 | agent |
| [`debug/`](debug/) | IMU 调试与实测记录 | 人 + agent |
| [`debugging/`](debugging/) | 排查记录与方法论 | agent |
| [`reviews/`](reviews/) | 各层的性能与稳定性评审 | agent |
| [`reference/`](reference/) | 对外部代码的分析笔记,不描述本仓库 | 人 |
| [`superpowers/`](superpowers/) | 由 superpowers 技能生成的规格、计划、执行台账 | agent(工具生成) |

`superpowers/` 是**执行当时的记录**,不随代码更新 —— 里面的测试数、覆盖率、构建产物尺寸都是
当次的值。唯一例外是**文件路径**:2026-09-01 已把其中的测试路径校正到实际位置
(`tests/unit/utils/suites/`、`build-tests/unit/utils/`),因为一个指不到东西的路径对读者没有
任何记录价值,只会浪费一次查找。

[TIM2 排查记录](debugging/tim2-timebase.md) 和 [早期 HardFault 处理说明](debugging/hardfault.md)
保留当时的调试过程。当前异常入口、应急栈、记录格式和 RTT 通道以 [故障诊断与停机](build/fault-handling.md) 为准。

## 关于 `ai-memory` 与其他目录的分工

`ai-memory` 只放**代码、git 历史和其他文档都无法告出的事实** —— 硬件实测数字、被否决的替代
方案、走错的排查方向。判据是:**如果读代码能得到,就不写在那里。** 详见
[`ai-memory/README.md`](ai-memory/README.md)。

`reviews/` 与 `ai-memory` 的区别:评审是**某个时间点的一次系统性测量**(有表格、有方法说明、
标注了是编译期推断还是硬件实测),记忆是**一条持续有效的教训**。

## 文档的时效性

`reviews/` 下三份文档写于 **2026-07-31,当时目标是 STM32F407 + 手写 Makefile**,现在是
H723 + CMake —— 它们顶部有失效横幅,末尾有 2026-09-01 的「复核记录」列出每条已失效的 claim。
**正文刻意没有改**:那是当次测量的记录,方法说明("按 Cortex-M4 @168 MHz 估算")和数字必须配套,
只换数字会得到一份看起来可信而实际自相矛盾的文档。理由记在
[`ai-memory/docs-drift-audit-method.md`](ai-memory/docs-drift-audit-method.md)。

项目目标、框架亮点、分层规范和构建指南随当前代码维护。评审和调试记录中的数字仅适用于对应版本。

## Skill

`.claude/skills/` 下有三个给 agent 的流程 skill,都是从这个仓库实际踩过的坑提炼的:

| Skill | 什么时候用 |
|---|---|
| `verify-change` | 声称"改好了/能编/测试过"之前,以及每次提交之前 |
| `add-peripheral` | 往 `board_stm32h7.c` 加外设,或遇到设备超时、DMA 传输为零 |
| `post-cubemx-check` | 任何一次 CubeMX Generate Code 之后,或板子能编能链但毫无反应 |

它们是**可执行的检查清单**,不是解释 —— 每条检查都附了命令和期望值,机制的解释留在这个目录里,
skill 只链接过来。`.gitignore` 为它们开了例外(`.claude/*` + `!.claude/skills/`),所以它们
跟着 clone 走;`.claude/` 其余部分仍然只有工具状态。

## 版本控制

整个 `docs/` 在版本控制里。`.claude/` 被 `.gitignore` 忽略,所以那里只留工具状态
(`settings.local.json`),**任何文档都不放那里** —— 之前权威的规范文档就在 `.claude/rules/`
里,clone 一份就丢了。
