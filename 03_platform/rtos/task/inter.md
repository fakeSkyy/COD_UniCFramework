# 任务与调度接口说明

提供静态任务创建、通知、周期调度、生命周期和诊断，调用方无需包含 RTOS 厂商类型。
公开头文件：[plat_task.h](plat_task.h)。

## 创建与调度

- `Task_s` 内嵌 TCB 存储，`PLAT_TASK_TCB_BYTES` 当前为 128；字段视为不透明。
- `PLAT_Task_Entry(void* arg)` 是任务入口类型，入口不得直接返回。
- `PLAT_Task_Create(task, entry, arg, name, stack, stack_bytes, priority)` 返回创建结果。
- stack_bytes 单位为字节，栈和 Task_s 由调用方提供并覆盖整个任务生命期；name 可为 NULL。
- priority 从 0 开始，0 最低，超过后端上限时被截断；通常在启动调度器前创建任务。
- `PLAT_Task_FaultInit()` 尽早启用可区分的 CPU 故障异常/除零陷阱，后端不支持时无操作。
- `PLAT_Task_StartScheduler()` 启动调度，成功不返回，失败返回 false；启动流程只调用一次。

## 通知与句柄

- `PLAT_Task_Handle(task)` 获取已创建任务的不透明句柄，未创建时 NULL。
- `PLAT_Task_Current()` 获取当前任务句柄，非任务上下文时 NULL。
- `PLAT_Task_Notify(handle)` 通知指定任务，允许 ISR 和 NULL；未等待的通知会保留。
- `PLAT_Task_Wait(timeout_ms)` 等待通知，成功 true，超时或不可阻塞时 false。
- timeout_ms 为毫秒，`PLAT_TASK_WAIT_FOREVER` 为无限等待；一次 Wait 消耗整个积压，多个通知合并为一次唤醒。

## 时间与诊断

- `PLAT_Task_TickNow()` 返回调度器 tick，用来初始化周期游标，不应当作固定时间单位。
- `PLAT_Task_DelayUntil(prev_tick, period_ms)` 按绝对周期等待；period_ms 为毫秒，游标每次更新。
- Deadline 仍在将来返回 true，错过周期返回 false；循环前必须以 TickNow 初始化游标。
- `PLAT_Task_Yield()` 主动让出当前时间片。
- `PLAT_Task_CanBlock()` 检查当前是否可阻塞，ISR 和调度器启动前为 false。
- `PLAT_Task_StackFree(task)` 返回从未使用过的栈字节数，即历史最小剩余量，未创建或耗尽时 0。

## 生命周期与并发

- `PLAT_Task_Suspend(task)` 挂起任务，NULL 指当前任务；挂起不嵌套，自挂起直到恢复才返回。
- `PLAT_Task_Resume(task)` 恢复任务，NULL 或 ISR 调用无操作；ISR 唤醒应用 Notify。
- `PLAT_Task_Destroy(task)` 永久删除任务，NULL 表示删除自己且不返回；调用方的栈和 TCB 不被释放。
- 删除后存储可按接口契约复用；生命周期变更须由任务所有者协调。
- 挂起或删除不会释放持有的锁、计数或设备资源，必须先让任务退出已知资源占用状态。
- StackFree 的测量覆盖范围取决于实际执行路径，不能代替最坏路径的栈预算。
