# 信号量接口说明

提供无所有者的二值/计数信号量，用于事件通知和资源计数，支持 ISR 唤醒任务。
公开头文件：[plat_sem.h](plat_sem.h)。

## 类型与初始化

- `Sem_s` 内嵌不透明后端存储和 initialized 标志，存储按 8 字节对齐。
- `PLAT_SEM_STORAGE_BYTES` 为后端存储预算，当前 96 字节。
- `PLAT_Sem_InitCounting(s, max, initial)` 构建计数信号量，max 至少 1，initial 不超过 max。
- `PLAT_Sem_InitBinary(s)` 构建初始为空的二值信号量，第一次 Take 要等 Give。
- 两者返回 bool，不分配堆内存，允许在调度器启动前初始化。
- 初始化失败后对象不可用，Take 返回 false。

## 运行接口

- `PLAT_Sem_Take(s, timeout_ms)` 消耗一个计数，成功 true；超时、无效对象或不可阻塞时 false。
- timeout_ms 单位毫秒；0 为轮询，`PLAT_SEM_WAIT_FOREVER` 为无限等待。
- Take 不允许在 ISR 或调度器启动前使用，即使 timeout 为 0 也会失败。
- `PLAT_Sem_Give(s)` 增加一个计数，成功 true；对象无效或达到上限时 false。
- Give 可从 ISR 调用，必要时请求中断退出后切换到被唤醒任务。
- `PLAT_Sem_Count(s)` 返回当前可用计数；NULL/未初始化时为 0。

## 生命周期与并发

- Count 只是诊断快照，不能用它代替 Take 的原子判断；无阻塞获取请用 Take(s, 0)。
- 二值信号量已经待处理时 Give 返回 false，通常表示事件合并。
- 信号量不具有互斥锁的所有权，不能替代需要优先级继承的资源锁。
- 调用方存储必须覆盖全部使用期；没有公开 Destroy，不得在有等待者时重新初始化或复用。
- 单任务单事件通知可考虑任务通知接口，多个消费者或需要累计数量时使用本模块。
