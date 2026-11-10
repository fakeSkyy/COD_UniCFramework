# FreeRTOS 互斥锁接口说明

在调用者存储上创建普通或递归互斥锁，支持优先级继承。
头文件：[impl_mutex.h](../../../common/impl_mutex.h)；实现：[impl_mutex.c](impl_mutex.c)。

## 接口

`IMPL_Mutex_GetOps()` 返回只读 `IMPL_Mutex_Ops_s`，通过下列成员操作：

| ops 成员 | 说明 |
| --- | --- |
| `init(storage, bytes)` | 在给定存储中初始化普通锁，空间不足返回 false。 |
| `lock(storage, timeout_ms)` / `unlock(storage)` | 获取和释放普通锁；lock 成功返回 true。 |
| `lock_forbidden()` | 当前上下文禁止获取锁时返回 true。 |
| `init_recursive(storage, bytes)` | 初始化递归锁。 |
| `lock_recursive` / `unlock_recursive` | 递归获取与释放，调用次数必须配对。 |

## 约束

- storage 必须正确对齐且能容纳 StaticSemaphore_t；生命周期覆盖所有锁操作。
- timeout_ms 单位毫秒；0 为尝试获取，IMPL_MUTEX_WAIT_FOREVER 为无限等待。
- ISR、调度器启动前或暂停期间不能获取锁，返回 false，即使超时为 0。
- 只有持锁任务可以释放；普通锁和递归锁的操作不能混用。
- 本模块不分配存储、不提供销毁入口；调用方须确保不在使用时复用存储。
