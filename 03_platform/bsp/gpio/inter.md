# GPIO 接口说明

提供厂商无关的单引脚电平访问，具体端口、引脚和模式由后端上下文描述。
公开头文件：[plat_gpio.h](plat_gpio.h)。

## 类型与构建

- `GPIO_Instance_s` 保存 ops、ctx、可选 callback 与用户 id。
- `PLAT_GPIO_Callback` 的参数为 GPIO 实例；当前头文件没有公开的回调注册函数。
- `PLAT_GPIO_Init(inst, ops, ctx)` 在调用方存储上初始化；空参数返回 false，成功 true。
- `PLAT_GPIO_Create(ops, ctx)` 使用平台堆分配实例，失败返回 NULL。
- 两个构建函数仅对定义 `PLAT_ALLOW_CONSTRUCTION` 的 board 组合根开放。
- Init 只绑定接口并清空回调/id，不替代后端的引脚模式配置。

## 电平接口

- `PLAT_GPIO_Set(gpio)` 输出高电平。
- `PLAT_GPIO_Reset(gpio)` 输出低电平。
- `PLAT_GPIO_Toggle(gpio)` 翻转当前电平。
- `PLAT_GPIO_Write(gpio, level)`：level 为 0 时低电平，非零时高电平。
- `PLAT_GPIO_Read(gpio)` 返回 uint8_t，1 表示高电平，0 表示低电平。

## 生命周期与并发

- 电平接口没有实例空指针保护，调用前必须拿到有效且初始化成功的句柄。
- 实例、ops 和后端 ctx 必须覆盖整个使用期；平台没有公开 Destroy 接口。
- 固定引脚优先使用静态 Init；不要释放仍被调用方或中断引用的实例。
- 平台层不加锁，多调用者对同一引脚写入/翻转的顺序由调用方协调。
- EXTI 等事件的绑定需遵循具体后端契约，不能把 callback 字段当作已提供注册接口。
