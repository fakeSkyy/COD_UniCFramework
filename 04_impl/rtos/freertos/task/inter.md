# FreeRTOS 任务接口说明

将任务管理、通知及调度绑定到 FreeRTOS，入口为 `IMPL_Task_GetOps()`。
头文件：[impl_task.h](../../../common/impl_task.h)；实现：[impl_task.c](impl_task.c)。

## 操作表

| IMPL_Task_Ops_s 成员 | 说明 |
| --- | --- |
| `create` | 使用调用者栈和 TCB 创建任务，成功返回 true，可在调度器启动前调用。 |
| `notify` / `notify_wait` | 发送通知及等待；一次等待消耗全部积压通知。 |
| `current` | 返回当前任务句柄；非任务上下文返回 NULL。 |
| `tick_now` / `delay_until` | 获取 tick 游标、按绝对周期等待；错过期限返回 false。 |
| `yield` / `blocking_forbidden` | 让出时间片、判断是否禁止阻塞。 |
| `stack_free` | 返回历史上从未使用过的栈空间，单位字节。 |
| `suspend` / `resume` / `destroy` | 挂起、恢复、永久删除任务。 |
| `start_scheduler` | 启动成功不返回；若返回则为 false。 |
| `fault_init` | 绑定 RTOS_FaultInit，启用可区分故障异常与除零陷阱。 |

## 参数与生命周期

- create 的 stack_bytes、tcb_bytes 均为字节；存储应正确对齐，TCB 至少容纳 StaticTask_t。
- 当前最小栈为 256 个 StackType_t；优先级 0 最低，超出范围时截断到 configMAX_PRIORITIES - 1。
- 任务入口不得返回；任务名可为 NULL，out_handle 可为 NULL。
- notify 允许 ISR 和 NULL，ISR 会按需请求调度；调用 ISR 须满足内核优先级限制。
- 等待超时及周期以毫秒传入；IMPL_TASK_WAIT_FOREVER 表示无限等待，游标须先用 tick_now 初始化。
- ISR、调度器未启动或暂停时禁止阻塞；delay_until 的游标是 tick，不能自行当作毫秒累计。
- 栈与 TCB 由调用者持有；destroy 不释放这些存储，删除前须协调任务持有的资源。
- suspend/destroy 的 NULL 表示当前任务；resume 的 NULL 无效。挂起不嵌套。
