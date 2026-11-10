# dev_bmi088 接口说明

读取 BMI088 加速度、角速度和温度，并提供陀螺零偏标定及 Flash 保存。
公开头文件：[dev_bmi088.h](dev_bmi088.h)、[dev_bmi088_store.h](dev_bmi088_store.h)。
[dev_bmi088_reg.h](dev_bmi088_reg.h) 为寄存器定义，通常无需应用直接访问。

## 初始化与采样

- `DEV_BMI088_Init` 复制配置，复位两颗传感器并读回配置；成功返回 `DEV_BMI088_OK`。
- 配置需分别提供加速度计和陀螺仪 SPI 实例及 DWT 时间源，两个 SPI 片选不可混用。
- `max_attempts == 0` 选择 3 次尝试；每次约阻塞 165 ms，宜在启动阶段执行。
- `temp_divider == 0` 选择每 100 次 Read 采温；设为 1 则每次采温。
- `DEV_BMI088_Read` 采集一个样本，false 表示本次不可用，不应把旧缓存当作新样本。
- 正常采样失败保留缓存；初始化失败的实例不可用于有效采样。

## 输出与标定

- `DEV_BMI088_GetGyro` 返回三轴角速度 rad/s；`DEV_BMI088_GetAccel` 返回三轴加速度 m/s²。
- `DEV_BMI088_GetTemperature` 返回最近温度 °C，温度不一定每周期更新。
- 三轴均为传感器本体 x/y/z 坐标，车体坐标变换由调用者完成。
- `DEV_BMI088_CalibrateGyro` 静止采样并验证波动，样本数限制为 100～30000。
- `DEV_BMI088_CalibrateGyroWithHook` 每次尝试读取后调用 `hook(arg, sample_ok)`，可维护温控；返回 false 中止标定，保留旧零偏及标定状态。NULL 回调等同原接口。
- 标定期间独占实例；回调不得重入读取、标定或修改零偏。成功样本中的角速度暂未扣零偏。
- 波动及均值检查只能拒绝明显运动，调用者仍须保证静止，缓慢匀速旋转不能与零偏区分。
- 标定约阻塞 samples 毫秒，失败保留旧零偏，不应放进实时控制周期。
- `DEV_BMI088_SetGyroBias` 设置三轴 rad/s 零偏，非有限轴保持原值。
- `DEV_BMI088_GetGyroBias` 复制三个零偏到调用者数组；`DEV_BMI088_IsCalibrated` 查询是否已建立零偏。
- `DEV_BMI088_GetSpiErrorCount` 查询 SPI 传输失败累计数。

## 零偏存储

- `DEV_BMI088_LoadBias` 从 Flash 区域相对偏移 `off` 读取、校验并应用零偏；失败保留现值。
- `DEV_BMI088_SaveBias` 保存已标定零偏，成功表示写入后读回一致。
- 记录占 `DEV_BMI088_STORE_SIZE` 即 32 字节，偏移须满足区域边界和底层写入对齐要求。
- SaveBias 会擦除所在整个扇区，须为其独占规划存储，不能只预留记录字节。
- 保存只能放在启动或明确维护状态，电机禁用时执行；擦写可能长时间阻塞及屏蔽中断。

## 生命周期与并发

- 实例存储由调用者提供；配置虽复制，SPI 和时间源对象仍须持续有效。
- 单实例只由一个上下文读取、标定和修改；两颗传感器依次采样，没有内部锁。
- 输出指针指向实例缓存，内联 getter 要求有效实例；`wd` 可由应用主动注册监督。
