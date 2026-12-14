# UniC 项目目标

UniC 面向机器人固件开发，当前目标为 STM32H723。移植时将硬件差异集中在厂商代码、后端和板级装配，尽量复用任务、设备驱动和算法。

## 模块边界

- [Board](../01_application/board/README.md) 绑定静态平台实例。[任务入口](../01_application/tasks/app_tasks.c) 读取一次资源表，向各模块传入所需实例。底盘从注入的物理总线申请逻辑 CAN 节点。
- [平台与后端](rules/ops-vtable.md) 通过函数表和不透明上下文协作。当前固件使用 STM32H7 后端，STM32F4 目录保留作参考。
- [RL 推理](build/rl-backend.md) 通过模型描述符连接通用管线与可选的 Cube.AI 适配器。默认固件没有 RL 任务，也不要求模型文件。
- [致命故障处理](build/fault-handling.md) 通过独立的 `Board_FaultStop()` 操作本地硬件。移植到新板时需要同时核对启动装配、故障停机和构建源文件。

目录、依赖方向和命名见 [分层规范](rules/structure.md)。各项实现和验证入口见 [框架亮点](HIGHLIGHTS.md)。
