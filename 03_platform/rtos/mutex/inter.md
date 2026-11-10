# 互斥锁接口说明

提供普通/递归互斥锁，用于任务间共享资源保护；锁具有所有者和后端优先级继承语义。
公开头文件：[plat_mutex.h](plat_mutex.h)。

## 类型与初始化

- `Mutex_s` 内嵌后端存储及初始化/递归标志；字段应视为不透明。
- `PLAT_MUTEX_STORAGE_BYTES` 为后端存储预算，当前 96 字节，联合体保证 8 字节对齐。
- `PLAT_Mutex_Init(m)` 构建普通互斥锁，`PLAT_Mutex_InitRecursive(m)` 构建递归互斥锁。
- 均使用调用方存储，不分配堆内存，可在调度器启动前初始化。
- 成功 true；空指针、后端拒绝或不支持递归时 false，后续 Lock 不会成功。

## 加锁接口

- `PLAT_Mutex_Lock(m, timeout_ms)`：成功获得锁时 true，超时、无效对象或不可阻塞上下文时 false。
- timeout_ms 单位为毫秒；0 为立即尝试，`PLAT_MUTEX_WAIT_FOREVER` 为无限等待。
- `PLAT_Mutex_Unlock(m)`：仅释放当前任务成功获得的锁；NULL/未初始化对象无操作。
- 递归锁允许同任务多次获取，但 N 次成功 Lock 必须匹配 N 次 Unlock。
- 普通锁不能由同一任务重复获取，否则可能自锁。
- `PLAT_Mutex_LockRequired()` 返回当前是否可使用锁；ISR 和调度器启动前均为 false。

## 生命周期与并发

- ISR 不能用互斥锁；LockRequired 为 false 不能直接解释为“并发访问安全”。
- 启动前单线程阶段与中断上下文的处理策略应明确区分。
- 不得解锁其他任务持有的锁；平台不检查所有权，错误解锁行为未定义。
- 无公开 Destroy 接口，调用方存储须覆盖全部持锁和等待期，不得在使用中重新初始化。
- 不要挂起或删除持锁任务；尽量缩短临界区，并固定多把锁的获取顺序。
