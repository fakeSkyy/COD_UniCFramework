# FreeRTOS 内存接口说明

统一绑定 FreeRTOS heap_4，供平台层及实现层分配内存。
头文件：[impl_memory.h](../../../common/impl_memory.h)；实现：[impl_memory.c](impl_memory.c)。

## 接口

| 接口 | 说明 |
| --- | --- |
| `IMPL_Memory_GetOps()` | 返回只读 `IMPL_Memory_Ops_s`，alloc/free 绑定 pvPortMalloc/vPortFree。 |
| `IMPL_malloc(size)` | 分配 size 字节，返回内存指针；底层分配失败语义见下。 |
| `IMPL_free(ptr)` | 释放同一分配器产生的内存；NULL 无操作。 |

## 约束

- 与 PLAT_malloc/PLAT_free 使用同一堆；不得混用 libc 分配与释放函数。
- 支持任务间并发分配，不能在 ISR 中调用；对齐由 portBYTE_ALIGNMENT 保证。
- 内存由调用者释放；不要重复释放或使用已释放指针。
- 当前 configTOTAL_HEAP_SIZE 为 24576 字节，启用了分配失败 hook。
- 接口允许失败返回 NULL，但当前固件堆耗尽时会进入不返回的 vApplicationMallocFailedHook。
- 替换分配器时应统一修改本模块的 ops 绑定，保留线程安全及 free(NULL) 契约。
