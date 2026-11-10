# 高精度时基接口说明

提供原始计数、时间差、时间线与忙等待；底层可使用 DWT 或其他自由运行计数器。
公开头文件：[plat_dwt.h](plat_dwt.h)。

## 构建与生命周期

- `DWT_Instance_s` 缓存计数频率和换算系数，一般全系统共享一个时基。
- `PLAT_DWT_Init(inst, ops, ctx)` 初始化调用方存储；空参数或后端频率为 0 返回 false。
- `PLAT_DWT_Create(ops, ctx)` 分配实例，失败返回 NULL。
- 构建仅对定义 `PLAT_ALLOW_CONSTRUCTION` 的组合根开放；ops、ctx 和实例须长期有效。
- 没有公开 Destroy 接口；固定系统时基优先采用静态实例。

## 公开接口

- `PLAT_DWT_GetTick(dwt)` 返回 uint32_t 原始 tick，每 2^32 tick 回绕。
- `PLAT_DWT_GetTick64(dwt)` 返回扩展 uint64_t tick；软件扩展后端必须至少每个回绕周期调用一次。
- `PLAT_DWT_GetFreqHz(dwt)` 返回每秒 tick 数；回绕周期为 `2^32 / freq_hz` 秒。
- `PLAT_DWT_GetDeltaT(dwt, tick_last)` 返回 float 秒并更新游标。
- `PLAT_DWT_GetDeltaT64(dwt, tick_last)` 返回 double 秒，但仍使用 32 位游标，不能跨越完整回绕周期。
- 首次求时间差前，用 GetTick 初始化 `tick_last`。
- `PLAT_DWT_GetTimeline_us(dwt)` / `PLAT_DWT_GetTimeline_ms(dwt)` 返回 uint64_t 微秒/毫秒。
- `PLAT_DWT_GetTimeline_s(dwt)` 返回 float 秒；长时间运行后精度下降，精确计时优先微秒接口。
- 时间线调用也经过后端扩展路径，可满足回绕轮询要求。
- `PLAT_DWT_Delay_us(dwt, us)` / `PLAT_DWT_Delay_ms(dwt, ms)` 至少等待指定微秒/毫秒。

## 并发与调用约束

- 延时忙等且不让出 CPU；中断可能延长等待，长等待应使用 RTOS 调度服务。
- 热路径不检查实例或游标 NULL；调用前必须成功初始化。
- 不同任务分别维护时间差游标；共享游标及后端扩展状态的并发访问须遵循后端契约。
