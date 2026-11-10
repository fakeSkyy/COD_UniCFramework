# dev_watchdog 接口说明

统一监督设备通信活性，使用一个最多 16 项的全局注册表。
公开头文件：[dev_watchdog.h](dev_watchdog.h)。它不替代硬件 IWDG，也不能检测监督任务自身死锁。

## 驱动侧

- `DEV_Watchdog_Init` 初始化调用者提供的节点，设置名称和毫秒超时，不自动注册。
- `timeout_ms == 0` 表示永不超时；节点和名称字符串都须在监督期间持续有效。
- `DEV_Watchdog_Kick` 记录成功通信的毫秒时间戳，可从中断调用，NULL 被忽略。
- `DEV_Watchdog_Expired` 即时判断超时；尚未 Kick 的非零超时节点视为失败。
- 只应在成功通信后 Kick；一次失败传输不应刷新活性。

## 应用侧

- `DEV_Watchdog_Register` 把节点加入监督，可覆盖名称；重复节点、无名节点或表满返回 false。
- 注册在启动期、监督任务运行前完成，不支持与 Step 并发或中断注册。
- `DEV_Watchdog_SetTimeout` 修改超时但不重置最后 Kick，0 可关闭该节点超时。
- `DEV_Watchdog_Step` 从单个周期任务调用，更新全部节点的锁存状态并返回失败数。
- `DEV_Watchdog_AnyFailed` 查询最近 Step 是否有失败。
- `DEV_Watchdog_FailedDevice` 返回注册顺序中第一个失败名称，无失败返回 NULL。
- `DEV_Watchdog_Find` 按名称查找节点，未找到返回 NULL；适合启动时查找并保存引用。
- `DEV_Watchdog_Count` 返回注册数；`DEV_Watchdog_ForEach` 按注册顺序回调每个节点及透传参数。
- `DEV_Watchdog_ClockErrors` 返回被判为不合理时间差的累计次数，用于排查时钟接线错误。
- `DEV_Watchdog_Reset` 清空全局表，供测试隔离使用，不应在设备运行中调用。

## 时间与并发约束

- 所有驱动 Kick 与 Step 必须使用同一毫秒时间源，不能混用不同起点的时钟。
- 每个节点的超时可不同，但所有节点共享一次 Step 的检查节奏。
- Step、结果查询和注册表修改须由应用协调；多个监督任务会覆盖同一全局快照。
- `fail_count` 记录进入失败状态的次数，持续失败不会每次 Step 都增加。
