# FreeRTOS 信号量接口说明

提供静态计数/二值信号量，用于任务或中断向任务发送信号。
头文件：[impl_sem.h](../../../common/impl_sem.h)；实现：[impl_sem.c](impl_sem.c)。

## 接口

`IMPL_Sem_GetOps()` 返回只读 `IMPL_Sem_Ops_s`：

| ops 成员 | 说明 |
| --- | --- |
| `init_counting(storage, bytes, max, initial)` | 创建计数信号量，要求 max >= 1 且 initial <= max。 |
| `init_binary(storage, bytes)` | 创建初始为空的二值信号量。 |
| `take(storage, timeout_ms)` | 消耗一个计数；成功 true，超时或非法上下文 false。 |
| `give(storage)` | 增加一个计数；达到上限时 false，允许 ISR 调用。 |
| `count(storage)` | 返回当前计数快照，支持任务及 ISR。 |

## 约束

- storage 必须正确对齐并能容纳 StaticSemaphore_t，使用期间保持有效。
- timeout_ms 单位毫秒，0 为轮询，IMPL_SEM_WAIT_FOREVER 为无限等待。
- ISR、调度器启动前或暂停期间 take 返回 false；give 可在启动前累积计数。
- ISR give 自动使用 FromISR 接口，并在必要时请求调度；中断优先级须满足 FreeRTOS 限制。
- 信号量没有锁所有权和优先级继承；本模块不提供销毁入口。
