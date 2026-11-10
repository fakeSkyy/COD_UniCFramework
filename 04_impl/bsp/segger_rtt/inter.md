# SEGGER RTT 配置接口说明

本模块提供项目自己的 RTT 编译配置，不定义运行时函数。
配置头文件：[SEGGER_RTT_Conf.h](SEGGER_RTT_Conf.h)。

## 配置项

| 宏 | 当前值与作用 |
| --- | --- |
| `SEGGER_RTT_MAX_INTERRUPT_PRIORITY` | 0x50，RTT 写缓冲区时使用的中断屏蔽阈值。 |

## 使用约束

- 将本目录加入 RTT 编译包含路径，由上游默认配置头包含本文件。
- 其余配置采用上游 SEGGER_RTT_ConfDefaults.h 的默认值，不在本目录重复定义。
- 当前 NVIC 使用 4 个优先级位，0x50 对应逻辑优先级 5。
- 阈值必须匹配 FreeRTOS 的 configMAX_SYSCALL_INTERRUPT_PRIORITY；rtos_hooks.c 会静态检查。
- 高于该屏蔽阈值的中断不得并发操作 RTT 缓冲区；当前优先级 0..4 不使用 RTT。
- 修改配置应在本文件完成；不要改动 05_vender 中的上游 RTT 文件。
